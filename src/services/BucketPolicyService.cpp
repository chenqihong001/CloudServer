#include "services/BucketPolicyService.h"

#include "repositories/AuditLogRepository.h"
#include "repositories/CredentialRepository.h"
#include "repositories/TenantBindingRepository.h"

#include <algorithm>
#include <cctype>
#include <exception>
#include <json/json.h>
#include <sstream>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

bool containsIgnoreCase(std::string text, std::string token) {
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  std::transform(token.begin(), token.end(), token.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return text.find(token) != std::string::npos;
}

std::optional<Json::Value> parseJsonText(const std::string &text) {
  Json::CharReaderBuilder builder;
  JSONCPP_STRING errs;
  Json::Value root;
  std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
  if (!reader->parse(text.data(), text.data() + text.size(), &root, &errs)) {
    return std::nullopt;
  }
  return root;
}

void addIssue(BucketPolicyValidationResult *result, const std::string &path,
              const std::string &message) {
  if (!result) {
    return;
  }
  result->issues.push_back(BucketPolicyValidationIssue{path, message});
}

std::vector<std::string> asStringList(const Json::Value &value) {
  std::vector<std::string> out;
  if (value.isString()) {
    out.push_back(value.asString());
    return out;
  }
  if (value.isArray()) {
    for (const auto &item : value) {
      if (item.isString()) {
        out.push_back(item.asString());
      }
    }
  }
  return out;
}

bool isBucketResourceCompatible(const std::string &resourceArn,
                                const std::string &bucketName) {
  if (resourceArn == "*") {
    return true;
  }
  const std::string bucketArn = "arn:aws:s3:::" + bucketName;
  const std::string objectArnPrefix = bucketArn + "/";
  return resourceArn == bucketArn || resourceArn.rfind(objectArnPrefix, 0) == 0;
}

} // namespace

ServiceError
BucketPolicyService::buildRgwServiceError(const RgwCommandError &error) const {
  auto code = errorCodeFromInt(error.code);
  if (code != ErrorCode::kRgwCommandFailed &&
      code != ErrorCode::kRgwParseFailed) {
    code = ErrorCode::kRgwCommandFailed;
  }

  std::string message = error.message;
  if (!error.stderrText.empty()) {
    if (!message.empty()) {
      message += ": ";
    }
    message += error.stderrText;
  }
  return makeServiceError(code, message);
}

ServiceError
BucketPolicyService::buildBucketPolicyError(const RgwCommandError &error) const {
  const auto stderrText = error.stderrText;
  if (containsIgnoreCase(stderrText, "nosuchbucketpolicy") ||
      containsIgnoreCase(stderrText, "bucket policy not found") ||
      containsIgnoreCase(stderrText, "no bucket policy")) {
    return makeServiceError(ErrorCode::kBucketPolicyNotFound);
  }
  if (containsIgnoreCase(stderrText, "nosuchbucket") ||
      containsIgnoreCase(stderrText, "bucket not found")) {
    return makeServiceError(ErrorCode::kBucketNotFound);
  }
  return buildRgwServiceError(error);
}

drogon::Task<void> BucketPolicyService::recordAudit(
    int64_t userId, const std::string &action, const std::string &target,
    const std::string &result, const Json::Value &detail) {
  try {
    AuditLogRepository auditRepository(db_);
    co_await auditRepository.insert(userId, action, target, result, detail);
  } catch (const std::exception &e) {
    LOG_WARN << "write bucket policy audit failed: " << e.what();
  }
  co_return;
}

drogon::Task<std::optional<std::string>>
BucketPolicyService::loadReadyRgwUser(int64_t userId, ServiceError *error) {
  TenantBindingRepository bindingRepository(db_);
  CredentialRepository credentialRepository(db_);

  auto binding = co_await bindingRepository.findByUserId(userId);
  if (!binding.has_value()) {
    if (error) {
      *error = makeServiceError(ErrorCode::kCredentialNotFound);
    }
    co_return std::nullopt;
  }

  auto activeCredential =
      co_await credentialRepository.findActiveByBindingId(binding->id);
  if (!activeCredential.has_value()) {
    if (error) {
      *error = makeServiceError(ErrorCode::kCredentialNotFound);
    }
    co_return std::nullopt;
  }

  co_return binding->rgwUserCompound;
}

drogon::Task<std::optional<std::string>> BucketPolicyService::getPolicyForUser(
    int64_t userId, const std::string &bucketName, ServiceError *error) {
  try {
    auto rgwUser = co_await loadReadyRgwUser(userId, error);
    if (!rgwUser.has_value()) {
      co_return std::nullopt;
    }

    RgwCommandError rgwError;
    auto policyJson =
        co_await rgw_.getBucketPolicyAsync(bucketName, *rgwUser, &rgwError);
    if (!policyJson.has_value()) {
      if (error) {
        *error = buildBucketPolicyError(rgwError);
      }

      Json::Value detail;
      detail["rgw_user"] = *rgwUser;
      detail["bucket"] = bucketName;
      detail["reason"] = error ? error->message
                                : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordAudit(userId, "bucket_policy_get", bucketName, "failed",
                           detail);
      co_return std::nullopt;
    }

    Json::Value detail;
    detail["rgw_user"] = *rgwUser;
    detail["bucket"] = bucketName;
    co_await recordAudit(userId, "bucket_policy_get", bucketName, "success",
                         detail);
    co_return policyJson;
  } catch (const std::exception &e) {
    if (error) {
      *error = makeServiceError(ErrorCode::kDbError);
    }
    LOG_ERROR << "get bucket policy failed for user_id=" << userId
              << ", bucket=" << bucketName << ": " << e.what();
    co_return std::nullopt;
  }
}

drogon::Task<bool> BucketPolicyService::putPolicyForUser(
    int64_t userId, const std::string &bucketName, const std::string &policyJson,
    ServiceError *error) {
  try {
    auto validation = validatePolicyDocument(bucketName, policyJson);
    if (!validation.valid) {
      std::ostringstream message;
      if (!validation.issues.empty()) {
        message << validation.issues.front().path << ": "
                << validation.issues.front().message;
      } else {
        message << "invalid bucket policy";
      }
      if (error) {
        *error = makeServiceError(ErrorCode::kBadRequest,
                                  message.str());
      }
      co_return false;
    }

    auto rgwUser = co_await loadReadyRgwUser(userId, error);
    if (!rgwUser.has_value()) {
      co_return false;
    }

    RgwCommandError rgwError;
    bool ok = co_await rgw_.putBucketPolicyAsync(bucketName, *rgwUser, policyJson,
                                                 &rgwError);
    if (!ok) {
      if (error) {
        *error = buildBucketPolicyError(rgwError);
      }

      Json::Value detail;
      detail["rgw_user"] = *rgwUser;
      detail["bucket"] = bucketName;
      detail["reason"] = error ? error->message
                                : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordAudit(userId, "bucket_policy_put", bucketName, "failed",
                           detail);
      co_return false;
    }

    Json::Value detail;
    detail["rgw_user"] = *rgwUser;
    detail["bucket"] = bucketName;
    co_await recordAudit(userId, "bucket_policy_put", bucketName, "success",
                         detail);
    co_return true;
  } catch (const std::exception &e) {
    if (error) {
      *error = makeServiceError(ErrorCode::kDbError);
    }
    LOG_ERROR << "put bucket policy failed for user_id=" << userId
              << ", bucket=" << bucketName << ": " << e.what();
    co_return false;
  }
}

BucketPolicyValidationResult BucketPolicyService::validatePolicyDocument(
    const std::string &bucketName, const std::string &policyJson) const {
  BucketPolicyValidationResult result;
  auto parsed = parseJsonText(policyJson);
  if (!parsed.has_value() || !parsed->isObject()) {
    addIssue(&result, "root", "policy must be a valid JSON object");
    return result;
  }

  result.normalizedPolicy = *parsed;
  const auto &policy = *parsed;
  if (!policy.isMember("Version") || !policy["Version"].isString()) {
    addIssue(&result, "Version", "Version must be a string");
  } else if (policy["Version"].asString() != "2012-10-17") {
    addIssue(&result, "Version", "Version should be 2012-10-17");
  }

  if (!policy.isMember("Statement") || !policy["Statement"].isArray()) {
    addIssue(&result, "Statement", "Statement must be an array");
    result.valid = false;
    return result;
  }
  if (policy["Statement"].empty()) {
    addIssue(&result, "Statement", "Statement should not be empty");
  }

  for (Json::ArrayIndex i = 0; i < policy["Statement"].size(); ++i) {
    const auto &statement = policy["Statement"][i];
    const std::string base = "Statement[" + std::to_string(i) + "]";
    if (!statement.isObject()) {
      addIssue(&result, base, "statement must be an object");
      continue;
    }

    if (!statement.isMember("Effect") || !statement["Effect"].isString()) {
      addIssue(&result, base + ".Effect", "Effect must be string Allow or Deny");
    } else {
      const auto effect = statement["Effect"].asString();
      if (effect != "Allow" && effect != "Deny") {
        addIssue(&result, base + ".Effect", "Effect must be Allow or Deny");
      }
    }

    auto actions = asStringList(statement["Action"]);
    if (actions.empty()) {
      addIssue(&result, base + ".Action", "Action must be string or string array");
    } else {
      for (const auto &action : actions) {
        if (action.rfind("s3:", 0) != 0 && action != "*") {
          addIssue(&result, base + ".Action", "unsupported action: " + action);
        }
      }
    }

    auto resources = asStringList(statement["Resource"]);
    if (resources.empty()) {
      addIssue(&result, base + ".Resource",
               "Resource must be string or string array");
    } else {
      for (const auto &resourceArn : resources) {
        if (!isBucketResourceCompatible(resourceArn, bucketName)) {
          addIssue(&result, base + ".Resource",
                   "resource does not match bucket " + bucketName + ": " +
                       resourceArn);
        }
      }
    }

    if (!statement.isMember("Principal")) {
      addIssue(&result, base + ".Principal", "Principal is required");
    }
  }

  result.valid = result.issues.empty();
  return result;
}

std::vector<BucketPolicyTemplate>
BucketPolicyService::buildPolicyTemplates(const std::string &bucketName) const {
  std::vector<BucketPolicyTemplate> templates;
  const std::string bucketArn = "arn:aws:s3:::" + bucketName;
  const std::string objectArn = bucketArn + "/*";

  {
    Json::Value policy;
    policy["Version"] = "2012-10-17";
    Json::Value statement(Json::objectValue);
    statement["Sid"] = "PublicReadObjects";
    statement["Effect"] = "Allow";
    statement["Principal"] = "*";
    statement["Action"] = "s3:GetObject";
    statement["Resource"] = objectArn;
    policy["Statement"] = Json::Value(Json::arrayValue);
    policy["Statement"].append(statement);

    templates.push_back(BucketPolicyTemplate{
        .key = "public_read_objects",
        .title = "Public Read Objects",
        .description = "Allow anonymous read (GetObject) for all objects.",
        .policy = policy,
    });
  }

  {
    Json::Value policy;
    policy["Version"] = "2012-10-17";
    Json::Value statement(Json::objectValue);
    statement["Sid"] = "PrincipalReadWrite";
    statement["Effect"] = "Allow";
    statement["Principal"]["AWS"] =
        "arn:aws:iam::123456789012:user/replace-me";
    statement["Action"] = Json::Value(Json::arrayValue);
    statement["Action"].append("s3:ListBucket");
    statement["Action"].append("s3:GetObject");
    statement["Action"].append("s3:PutObject");
    statement["Action"].append("s3:DeleteObject");
    statement["Resource"] = Json::Value(Json::arrayValue);
    statement["Resource"].append(bucketArn);
    statement["Resource"].append(objectArn);
    policy["Statement"] = Json::Value(Json::arrayValue);
    policy["Statement"].append(statement);

    templates.push_back(BucketPolicyTemplate{
        .key = "principal_read_write",
        .title = "Principal Read Write",
        .description =
            "Allow a specific principal to list/read/write/delete objects.",
        .policy = policy,
    });
  }

  {
    Json::Value policy;
    policy["Version"] = "2012-10-17";
    Json::Value statement(Json::objectValue);
    statement["Sid"] = "DenyAll";
    statement["Effect"] = "Deny";
    statement["Principal"] = "*";
    statement["Action"] = "s3:*";
    statement["Resource"] = Json::Value(Json::arrayValue);
    statement["Resource"].append(bucketArn);
    statement["Resource"].append(objectArn);
    policy["Statement"] = Json::Value(Json::arrayValue);
    policy["Statement"].append(statement);

    templates.push_back(BucketPolicyTemplate{
        .key = "deny_all",
        .title = "Deny All",
        .description = "Deny all actions for this bucket and all objects.",
        .policy = policy,
    });
  }

  return templates;
}

} // namespace cloud

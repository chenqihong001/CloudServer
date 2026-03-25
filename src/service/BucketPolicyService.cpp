#include "service/BucketPolicyService.h"

#include "common/TimeUtils.h"

#include <drogon/utils/Utilities.h>
#include <json/reader.h>
#include <json/writer.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace cloud {

std::unordered_map<std::string, std::vector<PolicyVersionRecord>>
    BucketPolicyService::versionStore_;
std::mutex BucketPolicyService::versionStoreMutex_;

BucketPolicyService::BucketPolicyService(drogon::orm::DbClientPtr db)
    : policyCredentialRepository_(std::move(db)),
      secretCipher_(SecretCipher::fromEnv()),
      s3Endpoint_(readEnv("CLOUDOSS_S3_ENDPOINT", "127.0.0.1:7480")),
      s3Region_(readEnv("CLOUDOSS_S3_REGION", "us-east-1")),
      s3UseHttps_(readEnvBool("CLOUDOSS_S3_HTTPS", false)),
      s3UsePathStyle_(readEnvBool("CLOUDOSS_S3_PATH_STYLE", true)) {}

std::string BucketPolicyService::readEnv(const char *key, const std::string &defaultValue) {
  const char *v = std::getenv(key);
  if (v == nullptr || *v == '\0') {
    return defaultValue;
  }
  return v;
}

bool BucketPolicyService::readEnvBool(const char *key, bool defaultValue) {
  const char *v = std::getenv(key);
  if (v == nullptr || *v == '\0') {
    return defaultValue;
  }

  std::string s(v);
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });

  if (s == "1" || s == "true" || s == "yes" || s == "on") {
    return true;
  }
  if (s == "0" || s == "false" || s == "no" || s == "off") {
    return false;
  }
  return defaultValue;
}

std::string BucketPolicyService::generateVersionId() {
  return std::to_string(nowEpochSeconds()) + "-" + drogon::utils::getUuid();
}

bool BucketPolicyService::isValidPolicyJson(const std::string &policyJson) {
  Json::CharReaderBuilder builder;
  JSONCPP_STRING errs;
  Json::Value root;
  std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
  if (!reader->parse(policyJson.data(),
                     policyJson.data() + policyJson.size(),
                     &root,
                     &errs)) {
    return false;
  }

  if (!root.isObject()) {
    return false;
  }
  if (!root.isMember("Statement") || !root["Statement"].isArray() ||
      root["Statement"].empty()) {
    return false;
  }
  return true;
}

std::string BucketPolicyService::renderPolicyTemplate(const std::string &templateCode,
                                                      const Json::Value &params) {
  const std::string bucket = params.get("bucket", "*").asString();

  Json::Value root;
  root["Version"] = "2012-10-17";
  root["Statement"] = Json::arrayValue;

  auto makeStatement = [&](const std::string &sid,
                           const std::string &effect,
                           const Json::Value &action,
                           const Json::Value &resource) {
    Json::Value s;
    s["Sid"] = sid;
    s["Effect"] = effect;
    s["Principal"]["AWS"] = "*";
    s["Action"] = action;
    s["Resource"] = resource;
    return s;
  };

  Json::Value actionRO(Json::arrayValue);
  actionRO.append("s3:GetObject");

  Json::Value actionRW(Json::arrayValue);
  actionRW.append("s3:GetObject");
  actionRW.append("s3:PutObject");
  actionRW.append("s3:DeleteObject");

  Json::Value objectResource(Json::arrayValue);
  objectResource.append("arn:aws:s3:::" + bucket + "/*");

  if (templateCode == "public_read") {
    root["Statement"].append(makeStatement("PublicRead", "Allow", actionRO, objectResource));
  } else if (templateCode == "public_read_write") {
    root["Statement"].append(makeStatement("PublicReadWrite", "Allow", actionRW, objectResource));
  } else if (templateCode == "private_read_write") {
    root["Statement"].append(makeStatement("DenyAnonymous", "Deny", actionRW, objectResource));
  } else if (templateCode == "ip_whitelist_read") {
    Json::Value s = makeStatement("AllowIpRead", "Allow", actionRO, objectResource);
    s["Condition"]["IpAddress"]["aws:SourceIp"] =
        params.get("source_ips", Json::arrayValue);
    root["Statement"].append(std::move(s));
  } else {
    return "";
  }

  Json::StreamWriterBuilder writerBuilder;
  writerBuilder["indentation"] = "  ";
  return Json::writeString(writerBuilder, root);
}

drogon::Task<ApiResult<RgwS3Credential>>
BucketPolicyService::loadCredential(int64_t userId) {
  auto record = co_await policyCredentialRepository_.findByUserId(userId);
  if (!record.has_value()) {
    co_return ApiResult<RgwS3Credential>::failure(
        makeServiceError(ErrorCode::kProvisionFailed,
                         "policy credential not provisioned"));
  }

  if (record->status != "active") {
    co_return ApiResult<RgwS3Credential>::failure(
        makeServiceError(ErrorCode::kForbidden,
                         "policy credential disabled"));
  }

  auto secret = secretCipher_.decrypt(record->secretKeyCipher);
  if (!secret.has_value()) {
    co_return ApiResult<RgwS3Credential>::failure(
        makeServiceError(ErrorCode::kInternalError,
                         "policy credential decrypt failed"));
  }

  RgwS3Credential credential;
  credential.endpoint = s3Endpoint_;
  credential.region = s3Region_;
  credential.accessKey = record->accessKey;
  credential.secretKey = *secret;
  credential.useHttps = s3UseHttps_;
  credential.usePathStyle = s3UsePathStyle_;

  co_return ApiResult<RgwS3Credential>::success(std::move(credential));
}

drogon::Task<ApiResult<Json::Value>> BucketPolicyService::listTemplates() {
  Json::Value data;
  data["items"] = Json::arrayValue;

  auto pushTemplate = [&](const std::string &code,
                          const std::string &name,
                          const std::string &description) {
    Json::Value item;
    item["code"] = code;
    item["name"] = name;
    item["description"] = description;
    data["items"].append(item);
  };

  pushTemplate("private_read_write", "Private Read/Write", "Only owner can access objects.");
  pushTemplate("public_read", "Public Read", "Public read, private write.");
  pushTemplate("public_read_write", "Public Read/Write", "Public read and write.");
  pushTemplate("ip_whitelist_read",
               "IP Whitelist Read",
               "Read access allowed only for whitelisted source IP.");

  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
BucketPolicyService::previewTemplate(const std::string &templateCode,
                                     const Json::Value &params) {
  const auto policyJson = renderPolicyTemplate(templateCode, params);
  if (policyJson.empty()) {
    co_return ApiResult<Json::Value>::failure(
        makeServiceError(ErrorCode::kBadRequest, "unknown policy template"));
  }

  Json::Value data;
  data["policy"] = policyJson;
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<EmptyData>>
BucketPolicyService::validatePolicy(const std::string &policyJson) {
  if (!isValidPolicyJson(policyJson)) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kBadRequest, "invalid policy json"));
  }
  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<Json::Value>>
BucketPolicyService::getBucketPolicy(int64_t userId, const std::string &bucketName) {
  if (bucketName.empty()) {
    co_return ApiResult<Json::Value>::failure(
        makeServiceError(ErrorCode::kBadRequest, "bucket is required"));
  }

  auto credentialResp = co_await loadCredential(userId);
  if (!credentialResp.ok()) {
    co_return ApiResult<Json::Value>::failure(*credentialResp.error);
  }

  auto result = co_await rgwS3PolicyClient_.getBucketPolicy(*credentialResp.data, bucketName);
  if (!result.ok()) {
    co_return ApiResult<Json::Value>::failure(*result.error);
  }

  Json::Value data;
  data["bucket"] = bucketName;
  data["policy"] = *result.data;
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<EmptyData>>
BucketPolicyService::putBucketPolicy(int64_t userId,
                                     const std::string &bucketName,
                                     const std::string &policyJson) {
  if (bucketName.empty() || policyJson.empty()) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kBadRequest, "bucket/policy are required"));
  }
  if (!isValidPolicyJson(policyJson)) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kBadRequest, "invalid policy json"));
  }

  auto credentialResp = co_await loadCredential(userId);
  if (!credentialResp.ok()) {
    co_return ApiResult<EmptyData>::failure(*credentialResp.error);
  }

  auto headResp = co_await rgwS3PolicyClient_.headBucket(*credentialResp.data, bucketName);
  if (!headResp.ok()) {
    co_return ApiResult<EmptyData>::failure(*headResp.error);
  }
  if (!headResp.data.value_or(false)) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kBucketNotFound, "bucket not found"));
  }

  auto putResp =
      co_await rgwS3PolicyClient_.putBucketPolicy(*credentialResp.data, bucketName, policyJson);
  if (!putResp.ok()) {
    co_return ApiResult<EmptyData>::failure(*putResp.error);
  }

  PolicyVersionRecord record;
  record.versionId = generateVersionId();
  record.userId = userId;
  record.bucketName = bucketName;
  record.policyJson = policyJson;
  record.createdAt = nowDateTimeText();

  {
    std::lock_guard<std::mutex> lock(versionStoreMutex_);
    versionStore_[bucketName].push_back(std::move(record));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<EmptyData>>
BucketPolicyService::deleteBucketPolicy(int64_t userId, const std::string &bucketName) {
  if (bucketName.empty()) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kBadRequest, "bucket is required"));
  }

  auto credentialResp = co_await loadCredential(userId);
  if (!credentialResp.ok()) {
    co_return ApiResult<EmptyData>::failure(*credentialResp.error);
  }

  auto delResp =
      co_await rgwS3PolicyClient_.deleteBucketPolicy(*credentialResp.data, bucketName);
  if (!delResp.ok()) {
    co_return ApiResult<EmptyData>::failure(*delResp.error);
  }

  PolicyVersionRecord record;
  record.versionId = generateVersionId();
  record.userId = userId;
  record.bucketName = bucketName;
  record.policyJson = "__DELETED__";
  record.createdAt = nowDateTimeText();

  {
    std::lock_guard<std::mutex> lock(versionStoreMutex_);
    versionStore_[bucketName].push_back(std::move(record));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<Json::Value>>
BucketPolicyService::listPolicyVersions(const std::string &bucketName) {
  Json::Value data;
  data["items"] = Json::arrayValue;

  std::lock_guard<std::mutex> lock(versionStoreMutex_);
  auto it = versionStore_.find(bucketName);
  if (it == versionStore_.end()) {
    co_return ApiResult<Json::Value>::success(std::move(data));
  }

  for (const auto &version : it->second) {
    Json::Value item;
    item["version_id"] = version.versionId;
    item["user_id"] = static_cast<Json::Int64>(version.userId);
    item["bucket"] = version.bucketName;
    item["created_at"] = version.createdAt;
    item["deleted_marker"] = version.policyJson == "__DELETED__";
    data["items"].append(item);
  }

  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<EmptyData>>
BucketPolicyService::rollbackPolicy(int64_t userId,
                                    const std::string &bucketName,
                                    const std::string &versionId) {
  PolicyVersionRecord found;
  bool has = false;
  {
    std::lock_guard<std::mutex> lock(versionStoreMutex_);
    auto it = versionStore_.find(bucketName);
    if (it != versionStore_.end()) {
      for (const auto &v : it->second) {
        if (v.versionId == versionId) {
          found = v;
          has = true;
          break;
        }
      }
    }
  }

  if (!has) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kNotFound, "version not found"));
  }

  auto credentialResp = co_await loadCredential(userId);
  if (!credentialResp.ok()) {
    co_return ApiResult<EmptyData>::failure(*credentialResp.error);
  }

  if (found.policyJson == "__DELETED__") {
    auto delResp =
        co_await rgwS3PolicyClient_.deleteBucketPolicy(*credentialResp.data, bucketName);
    if (!delResp.ok()) {
      co_return ApiResult<EmptyData>::failure(*delResp.error);
    }
  } else {
    auto putResp = co_await rgwS3PolicyClient_.putBucketPolicy(*credentialResp.data,
                                                               bucketName,
                                                               found.policyJson);
    if (!putResp.ok()) {
      co_return ApiResult<EmptyData>::failure(*putResp.error);
    }
  }

  PolicyVersionRecord newVersion;
  newVersion.versionId = generateVersionId();
  newVersion.userId = userId;
  newVersion.bucketName = bucketName;
  newVersion.policyJson = found.policyJson;
  newVersion.createdAt = nowDateTimeText();
  {
    std::lock_guard<std::mutex> lock(versionStoreMutex_);
    versionStore_[bucketName].push_back(std::move(newVersion));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

} // namespace cloud

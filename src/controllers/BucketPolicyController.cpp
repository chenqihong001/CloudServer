#include "controllers/BucketPolicyController.h"

#include "common/ApiResponse.h"
#include "services/BucketPolicyService.h"

#include <drogon/drogon.h>
#include <json/json.h>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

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

std::string toCompactJson(const Json::Value &jsonValue) {
  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  return Json::writeString(builder, jsonValue);
}

} // namespace

drogon::Task<> BucketPolicyController::getPolicy(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    const auto userId = req->attributes()->get<int64_t>("user_id");
    const auto bucket = req->getParameter("bucket");
    if (bucket.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "bucket query required"));
      co_return;
    }

    BucketPolicyService policyService(drogon::app().getDbClient("default"),
                                      RgwAdminAdapter("radosgw-admin"));
    ServiceError error = makeServiceError(ErrorCode::kInternalError);
    auto policyJson = co_await policyService.getPolicyForUser(userId, bucket, &error);
    if (!policyJson.has_value()) {
      cb(makeErr(error));
      co_return;
    }

    Json::Value data;
    data["bucket"] = bucket;
    auto parsed = parseJsonText(*policyJson);
    if (parsed.has_value()) {
      data["policy"] = *parsed;
    } else {
      data["policy"] = *policyJson;
    }
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "get bucket policy failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

drogon::Task<> BucketPolicyController::putPolicy(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    const auto userId = req->attributes()->get<int64_t>("user_id");
    auto json = req->getJsonObject();
    if (!json || !json->isMember("bucket") || !json->isMember("policy")) {
      cb(makeErr(ErrorCode::kBadRequest, "bucket/policy required"));
      co_return;
    }

    const auto bucket = (*json)["bucket"].asString();
    if (bucket.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "bucket/policy required"));
      co_return;
    }

    std::string policyText;
    if ((*json)["policy"].isString()) {
      policyText = (*json)["policy"].asString();
    } else {
      policyText = toCompactJson((*json)["policy"]);
    }
    if (policyText.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "policy required"));
      co_return;
    }

    BucketPolicyService policyService(drogon::app().getDbClient("default"),
                                      RgwAdminAdapter("radosgw-admin"));
    ServiceError error = makeServiceError(ErrorCode::kInternalError);
    bool ok = co_await policyService.putPolicyForUser(userId, bucket, policyText, &error);
    if (!ok) {
      cb(makeErr(error));
      co_return;
    }

    Json::Value data;
    data["bucket"] = bucket;
    data["updated"] = true;
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "put bucket policy failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

drogon::Task<> BucketPolicyController::templates(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    const auto bucket = req->getParameter("bucket");
    if (bucket.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "bucket query required"));
      co_return;
    }

    BucketPolicyService policyService(drogon::app().getDbClient("default"),
                                      RgwAdminAdapter("radosgw-admin"));
    auto templates = policyService.buildPolicyTemplates(bucket);

    Json::Value data;
    data["bucket"] = bucket;
    Json::Value templateArray(Json::arrayValue);
    for (const auto &item : templates) {
      Json::Value node;
      node["key"] = item.key;
      node["title"] = item.title;
      node["description"] = item.description;
      node["policy"] = item.policy;
      templateArray.append(node);
    }
    data["templates"] = templateArray;
    data["count"] = static_cast<Json::Int64>(templates.size());
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "bucket policy templates failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

drogon::Task<> BucketPolicyController::validate(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    auto json = req->getJsonObject();
    if (!json || !json->isMember("bucket") || !json->isMember("policy")) {
      cb(makeErr(ErrorCode::kBadRequest, "bucket/policy required"));
      co_return;
    }

    const auto bucket = (*json)["bucket"].asString();
    if (bucket.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "bucket/policy required"));
      co_return;
    }

    std::string policyText;
    if ((*json)["policy"].isString()) {
      policyText = (*json)["policy"].asString();
    } else {
      policyText = toCompactJson((*json)["policy"]);
    }
    if (policyText.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "policy required"));
      co_return;
    }

    BucketPolicyService policyService(drogon::app().getDbClient("default"),
                                      RgwAdminAdapter("radosgw-admin"));
    auto result = policyService.validatePolicyDocument(bucket, policyText);

    Json::Value data;
    data["bucket"] = bucket;
    data["valid"] = result.valid;
    data["normalized_policy"] = result.normalizedPolicy;

    Json::Value issues(Json::arrayValue);
    for (const auto &issue : result.issues) {
      Json::Value item;
      item["path"] = issue.path;
      item["message"] = issue.message;
      issues.append(item);
    }
    data["issues"] = issues;
    data["issue_count"] = static_cast<Json::Int64>(result.issues.size());
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "bucket policy validate failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

} // namespace cloud

#include "controller/BucketPolicyController.h"

#include "common/AuthContextUtils.h"
#include "common/HttpResponseUtils.h"

namespace cloud {

namespace {

std::string readString(const Json::Value &json, const char *key) {
  if (!json.isMember(key) || !json[key].isString()) {
    return "";
  }
  return json[key].asString();
}

} // namespace

BucketPolicyController::BucketPolicyController() : bucketPolicyService_(drogon::app().getDbClient("default")) {}

drogon::Task<> BucketPolicyController::listTemplates(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  (void)req;
  auto result = co_await bucketPolicyService_.listTemplates();
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> BucketPolicyController::previewTemplate(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await bucketPolicyService_.previewTemplate(readString(*jsonPtr, "template_code"), (*jsonPtr)["params"]);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> BucketPolicyController::validatePolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await bucketPolicyService_.validatePolicy(readString(*jsonPtr, "policy"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> BucketPolicyController::getBucketPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  const auto bucket = req->getParameter("bucket");
  auto result = co_await bucketPolicyService_.getBucketPolicy(*userId, bucket);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> BucketPolicyController::putBucketPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  const auto bucket = readString(*jsonPtr, "bucket");
  std::string policy = readString(*jsonPtr, "policy");
  if (policy.empty() && (*jsonPtr).isMember("template_code")) {
    auto preview = co_await bucketPolicyService_.previewTemplate(readString(*jsonPtr, "template_code"), (*jsonPtr)["params"]);
    if (!preview.ok()) {
      callback(makeErrorResponse(*preview.error));
      co_return;
    }
    policy = (*preview.data)["policy"].asString();
  }

  auto result = co_await bucketPolicyService_.putBucketPolicy(*userId, bucket, policy);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> BucketPolicyController::deleteBucketPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  std::string bucket = req->getParameter("bucket");
  if (bucket.empty()) {
    auto jsonPtr = req->getJsonObject();
    if (jsonPtr != nullptr) {
      bucket = readString(*jsonPtr, "bucket");
    }
  }

  auto result = co_await bucketPolicyService_.deleteBucketPolicy(*userId, bucket);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> BucketPolicyController::listPolicyVersion(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  const auto bucket = req->getParameter("bucket");
  auto result = co_await bucketPolicyService_.listPolicyVersions(bucket);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> BucketPolicyController::rollbackPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await bucketPolicyService_.rollbackPolicy(*userId, readString(*jsonPtr, "bucket"), readString(*jsonPtr, "version_id"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }
  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

} // namespace cloud

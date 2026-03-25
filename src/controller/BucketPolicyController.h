#pragma once

#include "service/BucketPolicyService.h"

#include <drogon/HttpController.h>
#include <drogon/drogon.h>

#include <functional>

namespace cloud {

class BucketPolicyController : public drogon::HttpController<BucketPolicyController> {
public:
  BucketPolicyController();

  METHOD_LIST_BEGIN
  ADD_METHOD_TO(BucketPolicyController::listTemplates, "/api/v1/bucket-policy/templates", drogon::Get, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(BucketPolicyController::previewTemplate, "/api/v1/bucket-policy/preview", drogon::Post, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(BucketPolicyController::validatePolicy, "/api/v1/bucket-policy/validate", drogon::Post, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(BucketPolicyController::getBucketPolicy, "/api/v1/bucket-policy", drogon::Get, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(BucketPolicyController::putBucketPolicy, "/api/v1/bucket-policy", drogon::Put, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(BucketPolicyController::deleteBucketPolicy, "/api/v1/bucket-policy", drogon::Delete, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(BucketPolicyController::listPolicyVersion, "/api/v1/bucket-policy/versions", drogon::Get, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(BucketPolicyController::rollbackPolicy, "/api/v1/bucket-policy/rollback", drogon::Post, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  METHOD_LIST_END

  drogon::Task<> listTemplates(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> previewTemplate(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> validatePolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> getBucketPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> putBucketPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> deleteBucketPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> listPolicyVersion(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> rollbackPolicy(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);

private:
  BucketPolicyService bucketPolicyService_;
};

} // namespace cloud

#pragma once

#include <drogon/HttpController.h>

namespace cloud {

/**
 * @brief Bucket Policy 管理接口。
 */
class BucketPolicyController : public drogon::HttpController<BucketPolicyController> {
public:
  METHOD_LIST_BEGIN
  ADD_METHOD_TO(BucketPolicyController::getPolicy, "/api/v1/bucket-policy",
                drogon::Get, "cloud::JwtAuthFilter");
  ADD_METHOD_TO(BucketPolicyController::putPolicy, "/api/v1/bucket-policy",
                drogon::Put, "cloud::JwtAuthFilter");
  ADD_METHOD_TO(BucketPolicyController::templates,
                "/api/v1/bucket-policy/templates", drogon::Get,
                "cloud::JwtAuthFilter");
  ADD_METHOD_TO(BucketPolicyController::validate,
                "/api/v1/bucket-policy/validate", drogon::Post,
                "cloud::JwtAuthFilter");
  METHOD_LIST_END

  /**
   * @brief 读取指定桶的 Policy。
   *
   * 请求参数：
   * 1. `bucket`（必填）：桶名
   */
  drogon::Task<> getPolicy(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);

  /**
   * @brief 写入指定桶的 Policy。
   *
   * 请求体：
   * {
   *   "bucket": "demo-bucket",
   *   "policy": { ... } 或 "policy-json-string"
   * }
   */
  drogon::Task<> putPolicy(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);

  /**
   * @brief 获取内置 Bucket Policy 模板。
   *
   * 请求参数：
   * 1. `bucket`（必填）：桶名，用于填充模板中的 Resource ARN
   */
  drogon::Task<> templates(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);

  /**
   * @brief 校验 Bucket Policy 文档语义。
   *
   * 请求体：
   * {
   *   "bucket": "demo-bucket",
   *   "policy": { ... } 或 "policy-json-string"
   * }
   */
  drogon::Task<> validate(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);
};

} // namespace cloud

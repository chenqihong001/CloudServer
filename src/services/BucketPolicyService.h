#pragma once

#include "adapters/RgwAdminAdapter.h"
#include "common/ErrorCode.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <optional>
#include <string>
#include <vector>

namespace cloud {

struct BucketPolicyValidationIssue {
  std::string path;
  std::string message;
};

struct BucketPolicyValidationResult {
  bool valid = false;
  std::vector<BucketPolicyValidationIssue> issues;
  Json::Value normalizedPolicy;
};

struct BucketPolicyTemplate {
  std::string key;
  std::string title;
  std::string description;
  Json::Value policy;
};

/**
 * @brief Bucket Policy 读写业务服务。
 */
class BucketPolicyService {
public:
  BucketPolicyService(drogon::orm::DbClientPtr db, RgwAdminAdapter rgw)
      : db_(std::move(db)), rgw_(std::move(rgw)) {}

  /**
   * @brief 读取指定桶的 policy 文本。
   */
  drogon::Task<std::optional<std::string>> getPolicyForUser(
      int64_t userId, const std::string &bucketName, ServiceError *error);

  /**
   * @brief 写入指定桶的 policy 文本。
   */
  drogon::Task<bool> putPolicyForUser(int64_t userId,
                                      const std::string &bucketName,
                                      const std::string &policyJson,
                                      ServiceError *error);

  /**
   * @brief 对策略文档做基础语义校验。
   */
  BucketPolicyValidationResult validatePolicyDocument(
      const std::string &bucketName, const std::string &policyJson) const;

  /**
   * @brief 返回内置策略模板列表（按桶名填充资源 ARN）。
   */
  std::vector<BucketPolicyTemplate>
  buildPolicyTemplates(const std::string &bucketName) const;

private:
  ServiceError buildRgwServiceError(const RgwCommandError &error) const;
  ServiceError buildBucketPolicyError(const RgwCommandError &error) const;

  drogon::Task<void> recordAudit(int64_t userId, const std::string &action,
                                 const std::string &target,
                                 const std::string &result,
                                 const Json::Value &detail);

  drogon::Task<std::optional<std::string>> loadReadyRgwUser(
      int64_t userId, ServiceError *error);

  drogon::orm::DbClientPtr db_;
  RgwAdminAdapter rgw_;
};

} // namespace cloud

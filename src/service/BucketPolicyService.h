#pragma once

#include "common/ApiResult.h"
#include "common/RgwS3PolicyClient.h"
#include "common/SecretCipher.h"
#include "repository/PolicyCredentialRepository.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <cstdlib>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace cloud {

struct PolicyVersionRecord {
  std::string versionId;
  int64_t userId = 0;
  std::string bucketName;
  std::string policyJson;
  std::string createdAt;
};

class BucketPolicyService {
public:
  explicit BucketPolicyService(drogon::orm::DbClientPtr db);

  drogon::Task<ApiResult<Json::Value>> listTemplates();
  drogon::Task<ApiResult<Json::Value>> previewTemplate(const std::string &templateCode,
                                                       const Json::Value &params);
  drogon::Task<ApiResult<EmptyData>> validatePolicy(const std::string &policyJson);
  drogon::Task<ApiResult<Json::Value>> getBucketPolicy(int64_t userId,
                                                        const std::string &bucketName);
  drogon::Task<ApiResult<EmptyData>> putBucketPolicy(int64_t userId,
                                                      const std::string &bucketName,
                                                      const std::string &policyJson);
  drogon::Task<ApiResult<EmptyData>> deleteBucketPolicy(int64_t userId,
                                                         const std::string &bucketName);
  drogon::Task<ApiResult<Json::Value>> listPolicyVersions(const std::string &bucketName);
  drogon::Task<ApiResult<EmptyData>> rollbackPolicy(int64_t userId,
                                                     const std::string &bucketName,
                                                     const std::string &versionId);

private:
  static std::string renderPolicyTemplate(const std::string &templateCode,
                                          const Json::Value &params);
  static bool isValidPolicyJson(const std::string &policyJson);
  static std::string generateVersionId();
  static bool readEnvBool(const char *key, bool defaultValue);
  static std::string readEnv(const char *key, const std::string &defaultValue);
  drogon::Task<ApiResult<RgwS3Credential>> loadCredential(int64_t userId);

  static std::unordered_map<std::string, std::vector<PolicyVersionRecord>> versionStore_;
  static std::mutex versionStoreMutex_;

  RgwS3PolicyClient rgwS3PolicyClient_;
  PolicyCredentialRepository policyCredentialRepository_;
  SecretCipher secretCipher_;
  std::string s3Endpoint_;
  std::string s3Region_;
  bool s3UseHttps_{false};
  bool s3UsePathStyle_{true};
};

} // namespace cloud

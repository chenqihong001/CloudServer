#pragma once

#include "common/ApiResult.h"

#include <drogon/utils/coroutine.h>

#include <string>

namespace cloud {

struct RgwS3Credential {
  std::string endpoint;
  std::string region;
  std::string accessKey;
  std::string secretKey;
  bool useHttps = false;
  bool usePathStyle = true;
};

class RgwS3PolicyClient {
public:
  drogon::Task<ApiResult<std::string>> getBucketPolicy(const RgwS3Credential &credential, const std::string &bucketName);
  drogon::Task<ApiResult<EmptyData>> putBucketPolicy(const RgwS3Credential &credential, const std::string &bucketName, const std::string &policyJson);
  drogon::Task<ApiResult<EmptyData>> deleteBucketPolicy(const RgwS3Credential &credential, const std::string &bucketName);
  drogon::Task<ApiResult<bool>> headBucket(const RgwS3Credential &credential, const std::string &bucketName);
};

} // namespace cloud

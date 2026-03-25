#pragma once

#include "common/ApiResult.h"
#include "common/RgwAdminClient.h"
#include "repository/AccessKeyRepository.h"
#include "repository/RgwAccountRepository.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <string>
#include <utility>

namespace cloud {

class AccessKeyService {
public:
  explicit AccessKeyService(drogon::orm::DbClientPtr db)
      : accessKeyRepository_(db), rgwAccountRepository_(std::move(db)) {}

  drogon::Task<ApiResult<Json::Value>> listKeys(int64_t userId);
  drogon::Task<ApiResult<Json::Value>> createKey(int64_t userId,
                                                  const std::string &note);
  drogon::Task<ApiResult<EmptyData>> disableKey(int64_t userId,
                                                 const std::string &accessKey);
  drogon::Task<ApiResult<EmptyData>> deleteKey(int64_t userId,
                                                const std::string &accessKey);
  drogon::Task<ApiResult<Json::Value>> rotateKey(int64_t userId,
                                                  const std::string &oldAccessKey,
                                                  const std::string &note);

private:
  ApiResult<Json::Value> parseCreateKeyResult(const Json::Value &rgwResult) const;

  RgwAdminClient rgwAdminClient_;
  AccessKeyRepository accessKeyRepository_;
  RgwAccountRepository rgwAccountRepository_;
};

} // namespace cloud

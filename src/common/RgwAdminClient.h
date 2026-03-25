#pragma once

#include "common/ApiResult.h"

#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <string>

namespace cloud {

class RgwAdminClient {
public:
  drogon::Task<ApiResult<Json::Value>> createUser(const std::string &tenant, const std::string &uid, const std::string &displayName,
                                                  const std::string &email);

  drogon::Task<ApiResult<Json::Value>> getUserInfo(const std::string &rgwUserCompound);

  drogon::Task<ApiResult<Json::Value>> createKey(const std::string &rgwUserCompound);

  drogon::Task<ApiResult<EmptyData>> removeKey(const std::string &rgwUserCompound, const std::string &accessKey);

  drogon::Task<ApiResult<EmptyData>> modifyUserState(const std::string &rgwUserCompound, bool suspended);

  drogon::Task<ApiResult<EmptyData>> setUserQuota(const std::string &rgwUserCompound, int64_t maxBytes);

  drogon::Task<ApiResult<Json::Value>> getUsage(const std::string &rgwUserCompound, const std::string &startDate, const std::string &endDate);

  drogon::Task<ApiResult<Json::Value>> getUserStats(const std::string &rgwUserCompound);

private:
  ApiResult<Json::Value> runJson(const std::vector<std::string> &args) const;
  ApiResult<EmptyData> runNoContent(const std::vector<std::string> &args) const;
};

} // namespace cloud

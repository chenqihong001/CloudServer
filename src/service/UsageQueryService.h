#pragma once

#include "common/ApiResult.h"
#include "common/RgwAdminClient.h"
#include "repository/RgwAccountRepository.h"
#include "repository/UsageHourlyRepository.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <string>
#include <utility>

namespace cloud {

class UsageQueryService {
public:
  explicit UsageQueryService(drogon::orm::DbClientPtr db)
      : usageHourlyRepository_(db), rgwAccountRepository_(std::move(db)) {}

  drogon::Task<ApiResult<Json::Value>>
  getOverview(int64_t userId, const std::string &startHour, const std::string &endHour);
  drogon::Task<ApiResult<Json::Value>>
  getTimeline(int64_t userId,
              const std::string &startHour,
              const std::string &endHour,
              const std::string &bucketName);
  drogon::Task<ApiResult<Json::Value>>
  getBucketHourly(int64_t userId, const std::string &startHour, const std::string &endHour);
  drogon::Task<ApiResult<Json::Value>>
  getErrorBreakdown(int64_t userId, const std::string &startHour, const std::string &endHour);
  drogon::Task<ApiResult<Json::Value>>
  getCapacityOverview(int64_t userId);
  drogon::Task<ApiResult<Json::Value>>
  getTopBuckets(int64_t userId,
                const std::string &startHour,
                const std::string &endHour,
                int limit);
  drogon::Task<ApiResult<Json::Value>>
  exportUsageCsv(int64_t userId, const std::string &startHour, const std::string &endHour);

private:
  static int64_t readInt64Safe(const Json::Value &obj, const char *key);

  RgwAdminClient rgwAdminClient_;
  UsageHourlyRepository usageHourlyRepository_;
  RgwAccountRepository rgwAccountRepository_;
};

} // namespace cloud

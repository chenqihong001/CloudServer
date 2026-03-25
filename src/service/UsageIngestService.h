#pragma once

#include "common/ApiResult.h"
#include "common/RgwAdminClient.h"
#include "entity/UsageHourlyEntity.h"
#include "repository/RgwAccountRepository.h"
#include "repository/UsageHourlyRepository.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cloud {

class UsageIngestService {
public:
  explicit UsageIngestService(drogon::orm::DbClientPtr db)
      : rgwAccountRepository_(db), usageHourlyRepository_(std::move(db)) {}

  drogon::Task<ApiResult<Json::Value>> ingestUserUsage(int64_t userId,
                                                        const std::string &startDate,
                                                        const std::string &endDate);
  drogon::Task<ApiResult<EmptyData>> ingestAllProvisioned(const std::string &startDate,
                                                          const std::string &endDate);

private:
  static std::string normalizeHour(const std::string &dateTimeText);
  static int64_t readInt64Safe(const Json::Value &obj, const char *key);
  static void mergeUsageRow(std::unordered_map<std::string, UsageHourlyEntity> *rows,
                            const UsageHourlyEntity &delta);

  std::vector<UsageHourlyEntity> parseUsageRows(int64_t userId, const Json::Value &usageJson);

  RgwAdminClient rgwAdminClient_;
  RgwAccountRepository rgwAccountRepository_;
  UsageHourlyRepository usageHourlyRepository_;
};

} // namespace cloud


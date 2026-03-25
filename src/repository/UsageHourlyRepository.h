#pragma once

#include "entity/UsageHourlyEntity.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <string>
#include <utility>
#include <vector>

namespace cloud {

class UsageHourlyRepository {
public:
  explicit UsageHourlyRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<bool> batchMergeHourly(const std::vector<UsageHourlyEntity> &rows);

  drogon::Task<Json::Value> queryOverview(int64_t userId,
                                          const std::string &startHour,
                                          const std::string &endHour);
  drogon::Task<Json::Value> queryTimeline(int64_t userId,
                                          const std::string &startHour,
                                          const std::string &endHour,
                                          const std::string &bucketName);
  drogon::Task<Json::Value> queryBucketHourly(int64_t userId,
                                               const std::string &startHour,
                                               const std::string &endHour);
  drogon::Task<Json::Value> queryErrorBreakdown(int64_t userId,
                                                 const std::string &startHour,
                                                 const std::string &endHour);
  drogon::Task<Json::Value> queryTopBuckets(int64_t userId,
                                            const std::string &startHour,
                                            const std::string &endHour,
                                            int limit);

private:
  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

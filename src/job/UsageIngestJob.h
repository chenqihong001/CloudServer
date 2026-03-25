#pragma once

#include "common/ApiResult.h"
#include "repository/DistributedLockRepository.h"
#include "service/UsageIngestService.h"

#include <drogon/nosql/RedisClient.h>
#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <atomic>
#include <string>
#include <utility>

namespace cloud {

class UsageIngestJob {
public:
  UsageIngestJob(drogon::orm::DbClientPtr db, drogon::nosql::RedisClientPtr redis)
      : usageIngestService_(std::move(db)), lockRepository_(std::move(redis)) {}

  drogon::Task<ApiResult<EmptyData>> run(const std::string &startDate,
                                         const std::string &endDate);
  drogon::Task<bool> acquireLock();
  drogon::Task<> releaseLock();

private:
  static constexpr const char *kLockKey = "job:usage_ingest:lock";
  static constexpr int kLockTtlSeconds = 300;

  std::atomic<bool> localLocked_{false};
  std::string lockValue_;
  DistributedLockRepository lockRepository_;
  UsageIngestService usageIngestService_;
};

} // namespace cloud

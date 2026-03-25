#pragma once

#include "common/ApiResult.h"

#include <drogon/nosql/RedisClient.h>
#include <drogon/utils/coroutine.h>

#include <string>
#include <utility>

namespace cloud {

class DistributedLockRepository {
public:
  explicit DistributedLockRepository(drogon::nosql::RedisClientPtr redis)
      : redis_(std::move(redis)) {}

  bool available() const { return static_cast<bool>(redis_); }

  drogon::Task<ApiResult<bool>> tryAcquire(const std::string &key,
                                           const std::string &value,
                                           int ttlSeconds);
  drogon::Task<> releaseIfMatch(const std::string &key,
                                const std::string &value);

private:
  drogon::nosql::RedisClientPtr redis_;
};

} // namespace cloud


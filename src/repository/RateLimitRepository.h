#pragma once

#include "common/ApiResult.h"

#include <drogon/nosql/RedisClient.h>
#include <drogon/utils/coroutine.h>

#include <string>
#include <utility>

namespace cloud {

class RateLimitRepository {
public:
  explicit RateLimitRepository(drogon::nosql::RedisClientPtr redis)
      : redis_(std::move(redis)) {}

  drogon::Task<ApiResult<bool>> allow(const std::string &key,
                                      int limit,
                                      int windowSeconds);
  drogon::Task<ApiResult<int>> remaining(const std::string &key,
                                         int limit);

private:
  drogon::nosql::RedisClientPtr redis_;
};

} // namespace cloud


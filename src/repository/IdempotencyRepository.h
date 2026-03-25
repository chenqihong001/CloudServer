#pragma once

#include "common/ApiResult.h"

#include <drogon/nosql/RedisClient.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <utility>

namespace cloud {

class IdempotencyRepository {
public:
  explicit IdempotencyRepository(drogon::nosql::RedisClientPtr redis)
      : redis_(std::move(redis)) {}

  drogon::Task<ApiResult<bool>> tryAcquire(const std::string &idemKey,
                                           int ttlSeconds);
  drogon::Task<ApiResult<EmptyData>> saveResponse(const std::string &idemKey,
                                                  const std::string &responseJson,
                                                  int ttlSeconds);
  drogon::Task<std::optional<std::string>> getResponse(const std::string &idemKey);
  drogon::Task<> release(const std::string &idemKey);

private:
  static std::string lockKey(const std::string &idemKey);
  static std::string respKey(const std::string &idemKey);

  drogon::nosql::RedisClientPtr redis_;
};

} // namespace cloud


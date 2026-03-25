#include "repository/RateLimitRepository.h"

#include <drogon/nosql/RedisException.h>

#include <algorithm>

namespace cloud {

drogon::Task<ApiResult<bool>>
RateLimitRepository::allow(const std::string &key, int limit, int windowSeconds) {
  if (!redis_) {
    co_return ApiResult<bool>::failure(
        makeServiceError(ErrorCode::kRedisError, "redis client not configured"));
  }

  try {
    auto countResult =
        co_await redis_->execCommandCoro("INCR %s", key.c_str());
    const auto count = static_cast<int>(countResult.asInteger());

    if (count == 1) {
      (void)co_await redis_->execCommandCoro(
          "EXPIRE %s %d", key.c_str(), windowSeconds);
    }

    co_return ApiResult<bool>::success(count <= limit);
  } catch (const drogon::nosql::RedisException &ex) {
    co_return ApiResult<bool>::failure(
        makeServiceError(ErrorCode::kRedisError,
                         std::string("rate limit check failed: ") + ex.what()));
  } catch (...) {
    co_return ApiResult<bool>::failure(
        makeServiceError(ErrorCode::kRedisError, "rate limit check failed"));
  }
}

drogon::Task<ApiResult<int>>
RateLimitRepository::remaining(const std::string &key, int limit) {
  if (!redis_) {
    co_return ApiResult<int>::failure(
        makeServiceError(ErrorCode::kRedisError, "redis client not configured"));
  }

  try {
    auto value = co_await redis_->execCommandCoro("GET %s", key.c_str());
    if (value.isNil()) {
      co_return ApiResult<int>::success(limit);
    }

    const int used = std::max(0, static_cast<int>(std::stoll(value.asString())));
    co_return ApiResult<int>::success(std::max(0, limit - used));
  } catch (...) {
    co_return ApiResult<int>::failure(
        makeServiceError(ErrorCode::kRedisError, "rate limit remaining failed"));
  }
}

} // namespace cloud


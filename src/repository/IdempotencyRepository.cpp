#include "repository/IdempotencyRepository.h"

#include <drogon/nosql/RedisException.h>

namespace cloud {

std::string IdempotencyRepository::lockKey(const std::string &idemKey) {
  return "idem:lock:" + idemKey;
}

std::string IdempotencyRepository::respKey(const std::string &idemKey) {
  return "idem:resp:" + idemKey;
}

drogon::Task<ApiResult<bool>>
IdempotencyRepository::tryAcquire(const std::string &idemKey, int ttlSeconds) {
  if (!redis_) {
    co_return ApiResult<bool>::failure(
        makeServiceError(ErrorCode::kRedisError, "redis client not configured"));
  }

  try {
    auto result = co_await redis_->execCommandCoro("SET %s %s NX EX %d",
                                                   lockKey(idemKey).c_str(),
                                                   "1",
                                                   ttlSeconds);
    const auto status = result.asString();
    co_return ApiResult<bool>::success(status == "OK");
  } catch (const drogon::nosql::RedisException &ex) {
    co_return ApiResult<bool>::failure(
        makeServiceError(ErrorCode::kRedisError,
                         std::string("idempotency acquire failed: ") + ex.what()));
  } catch (...) {
    co_return ApiResult<bool>::failure(
        makeServiceError(ErrorCode::kRedisError, "idempotency acquire failed"));
  }
}

drogon::Task<ApiResult<EmptyData>>
IdempotencyRepository::saveResponse(const std::string &idemKey,
                                    const std::string &responseJson,
                                    int ttlSeconds) {
  if (!redis_) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kRedisError, "redis client not configured"));
  }

  try {
    (void)co_await redis_->execCommandCoro("SETEX %s %d %s",
                                           respKey(idemKey).c_str(),
                                           ttlSeconds,
                                           responseJson.c_str());
    co_return ApiResult<EmptyData>::success(EmptyData{});
  } catch (...) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kRedisError, "idempotency save response failed"));
  }
}

drogon::Task<std::optional<std::string>>
IdempotencyRepository::getResponse(const std::string &idemKey) {
  if (!redis_) {
    co_return std::nullopt;
  }

  try {
    auto result = co_await redis_->execCommandCoro("GET %s", respKey(idemKey).c_str());
    if (result.isNil()) {
      co_return std::nullopt;
    }
    co_return result.asString();
  } catch (...) {
    co_return std::nullopt;
  }
}

drogon::Task<> IdempotencyRepository::release(const std::string &idemKey) {
  if (!redis_) {
    co_return;
  }

  try {
    (void)co_await redis_->execCommandCoro("DEL %s", lockKey(idemKey).c_str());
  } catch (...) {
    // best effort
  }
  co_return;
}

} // namespace cloud


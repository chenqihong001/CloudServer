#include "repository/DistributedLockRepository.h"

#include <drogon/nosql/RedisException.h>

namespace cloud {

drogon::Task<ApiResult<bool>> DistributedLockRepository::tryAcquire(const std::string &key, const std::string &value, int ttlSeconds) {
  if (!redis_) {
    co_return ApiResult<bool>::failure(makeServiceError(ErrorCode::kRedisError, "redis client not configured"));
  }

  try {
    auto result = co_await redis_->execCommandCoro("SET %s %s NX EX %d", key.c_str(), value.c_str(), ttlSeconds);
    const auto status = result.asString();
    co_return ApiResult<bool>::success(status == "OK");
  } catch (const drogon::nosql::RedisException &ex) {
    co_return ApiResult<bool>::failure(makeServiceError(ErrorCode::kRedisError, std::string("acquire lock failed: ") + ex.what()));
  } catch (...) {
    co_return ApiResult<bool>::failure(makeServiceError(ErrorCode::kRedisError, "acquire lock failed"));
  }
}

drogon::Task<> DistributedLockRepository::releaseIfMatch(const std::string &key, const std::string &value) {
  if (!redis_) {
    co_return;
  }

  constexpr const char *kUnlockScript = "if redis.call('get', KEYS[1]) == ARGV[1] then "
                                        "return redis.call('del', KEYS[1]) "
                                        "else return 0 end";

  try {
    (void)co_await redis_->execCommandCoro("EVAL %s 1 %s %s", kUnlockScript, key.c_str(), value.c_str());
  } catch (...) {
    // Best effort unlock.
  }

  co_return;
}

} // namespace cloud

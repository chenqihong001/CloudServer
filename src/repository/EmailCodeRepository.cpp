#include "repository/EmailCodeRepository.h"

#include <drogon/nosql/RedisException.h>

namespace cloud {

std::string EmailCodeRepository::keyOfEmail(const std::string &email) { return "auth:email_code:" + email; }

drogon::Task<ApiResult<EmptyData>> EmailCodeRepository::saveCode(const std::string &email, const std::string &code, int ttlSeconds) {
  if (!redis_) {
    co_return ApiResult<EmptyData>::success(EmptyData{});
  }

  try {
    (void)co_await redis_->execCommandCoro("SETEX %s %d %s", keyOfEmail(email).c_str(), ttlSeconds, code.c_str());
    co_return ApiResult<EmptyData>::success(EmptyData{});
  } catch (const drogon::nosql::RedisException &ex) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kRedisError, std::string("save email code failed: ") + ex.what()));
  } catch (...) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kRedisError, "save email code failed"));
  }
}

drogon::Task<std::optional<std::string>> EmailCodeRepository::getCode(const std::string &email) {
  if (!redis_) {
    co_return std::nullopt;
  }

  try {
    auto result = co_await redis_->execCommandCoro("GET %s", keyOfEmail(email).c_str());
    if (result.isNil()) {
      co_return std::nullopt;
    }
    co_return result.asString();
  } catch (...) {
    co_return std::nullopt;
  }
}

drogon::Task<> EmailCodeRepository::deleteCode(const std::string &email) {
  if (!redis_) {
    co_return;
  }

  try {
    (void)co_await redis_->execCommandCoro("DEL %s", keyOfEmail(email).c_str());
  } catch (...) {
    // best effort
  }
  co_return;
}

} // namespace cloud

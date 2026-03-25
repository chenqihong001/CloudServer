#pragma once

#include "common/ApiResult.h"

#include <drogon/nosql/RedisClient.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <utility>

namespace cloud {

class EmailCodeRepository {
public:
  explicit EmailCodeRepository(drogon::nosql::RedisClientPtr redis) : redis_(std::move(redis)) {}

  drogon::Task<ApiResult<EmptyData>> saveCode(const std::string &email, const std::string &code, int ttlSeconds);
  drogon::Task<std::optional<std::string>> getCode(const std::string &email);
  drogon::Task<> deleteCode(const std::string &email);

private:
  static std::string keyOfEmail(const std::string &email);

  drogon::nosql::RedisClientPtr redis_;
};

} // namespace cloud

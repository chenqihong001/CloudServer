#pragma once

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <optional>
#include <string>

namespace cloud {

struct UserRecord {
  int64_t id = 0;
  std::string username;
  std::string passwordHash;
  std::string role;
  int status = 1;
};

class UserRepository {
public:
  explicit UserRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<std::optional<UserRecord>> findByUsername(const std::string &username);

private:
  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

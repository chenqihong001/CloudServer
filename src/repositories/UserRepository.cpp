#include "repositories/UserRepository.h"

namespace cloud {

drogon::Task<std::optional<UserRecord>>
UserRepository::findByUsername(const std::string &username) {
  auto result = co_await db_->execSqlCoro(
      "SELECT id, username, password_hash, role, status "
      "FROM users WHERE username = ? LIMIT 1",
      username);

  if (result.empty()) {
    co_return std::nullopt;
  }

  UserRecord record;
  record.id = result[0]["id"].as<int64_t>();
  record.username = result[0]["username"].as<std::string>();
  record.passwordHash = result[0]["password_hash"].as<std::string>();
  record.role = result[0]["role"].as<std::string>();
  record.status = result[0]["status"].as<int>();
  co_return record;
}

} // namespace cloud

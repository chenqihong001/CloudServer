#include "repository/UserRepository.h"

#include <drogon/orm/Exception.h>

namespace cloud {

namespace {

constexpr const char *kSelectColumns =
    "id, email, username, password_hash, role, status, email_verified";

} // namespace

std::optional<UserEntity> UserRepository::mapRow(const drogon::orm::Row &row) const {
  UserEntity user;
  user.id = row["id"].as<int64_t>();
  user.email = row["email"].as<std::string>();
  user.username = row["username"].as<std::string>();
  user.passwordHash = row["password_hash"].as<std::string>();
  user.role = row["role"].as<std::string>();
  user.status = row["status"].as<int>();
  user.emailVerified = row["email_verified"].as<int>() != 0;
  return user;
}

drogon::Task<UserEntity> UserRepository::create(const UserEntity &entity) {
  auto result = co_await db_->execSqlCoro(
      "INSERT INTO users(email, username, password_hash, role, status, email_verified) "
      "VALUES(?, ?, ?, ?, ?, ?)",
      entity.email,
      entity.username,
      entity.passwordHash,
      entity.role,
      entity.status,
      entity.emailVerified ? 1 : 0);

  auto insertedId = static_cast<int64_t>(result.insertId());
  auto created = co_await findById(insertedId);
  if (!created.has_value()) {
    throw drogon::orm::Failure("insert user succeeded but query by id failed");
  }
  co_return *created;
}

drogon::Task<std::optional<UserEntity>> UserRepository::findById(int64_t id) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM users WHERE id = ? LIMIT 1",
      id);

  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<std::optional<UserEntity>>
UserRepository::findByEmail(const std::string &email) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM users WHERE email = ? LIMIT 1",
      email);

  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<std::optional<UserEntity>>
UserRepository::findByUsername(const std::string &username) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM users WHERE username = ? LIMIT 1",
      username);

  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<std::optional<UserEntity>>
UserRepository::findByIdentity(const std::string &identity) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM users WHERE email = ? OR username = ? LIMIT 1",
      identity,
      identity);

  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<bool> UserRepository::updateProfile(int64_t id,
                                                  const std::string &username) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE users SET username = ? WHERE id = ?",
      username,
      id);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool>
UserRepository::updatePasswordHash(int64_t id, const std::string &passwordHash) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE users SET password_hash = ? WHERE id = ?",
      passwordHash,
      id);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool> UserRepository::updateStatus(int64_t id, int status) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE users SET status = ? WHERE id = ?",
      status,
      id);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool> UserRepository::markEmailVerified(int64_t id) {
  auto result =
      co_await db_->execSqlCoro("UPDATE users SET email_verified = 1 WHERE id = ?",
                                id);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool> UserRepository::updateLastLoginAt(
    int64_t id, const std::string &dateTimeText) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE users SET last_login_at = ? WHERE id = ?",
      dateTimeText,
      id);
  co_return result.affectedRows() > 0;
}

} // namespace cloud

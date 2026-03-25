#include "repository/AccessKeyRepository.h"

namespace cloud {

namespace {

constexpr const char *kSelectColumns =
    "id, user_id, access_key, status, note, created_at, last_used_at, deleted";

} // namespace

std::optional<AccessKeyEntity>
AccessKeyRepository::mapRow(const drogon::orm::Row &row) const {
  AccessKeyEntity entity;
  entity.id = row["id"].as<int64_t>();
  entity.userId = row["user_id"].as<int64_t>();
  entity.accessKey = row["access_key"].as<std::string>();
  entity.status = row["status"].as<std::string>();
  entity.note = row["note"].isNull() ? "" : row["note"].as<std::string>();
  entity.createdAt = row["created_at"].isNull() ? "" : row["created_at"].as<std::string>();
  entity.lastUsedAt = row["last_used_at"].isNull() ? "" : row["last_used_at"].as<std::string>();
  entity.deleted = row["deleted"].as<int>() != 0;
  return entity;
}

drogon::Task<bool> AccessKeyRepository::createKeyMeta(const AccessKeyEntity &entity) {
  auto result = co_await db_->execSqlCoro(
      "INSERT INTO access_keys(user_id, access_key, status, note, deleted) "
      "VALUES(?, ?, ?, ?, ?) "
      "ON DUPLICATE KEY UPDATE status = VALUES(status), note = VALUES(note), "
      "deleted = VALUES(deleted)",
      entity.userId,
      entity.accessKey,
      entity.status,
      entity.note,
      entity.deleted ? 1 : 0);
  co_return result.affectedRows() > 0;
}

drogon::Task<std::vector<AccessKeyEntity>> AccessKeyRepository::listByUser(int64_t userId) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM access_keys WHERE user_id = ? AND deleted = 0 ORDER BY id DESC",
      userId);

  std::vector<AccessKeyEntity> out;
  out.reserve(result.size());
  for (const auto &row : result) {
    auto mapped = mapRow(row);
    if (mapped.has_value()) {
      out.push_back(*mapped);
    }
  }
  co_return out;
}

drogon::Task<std::optional<AccessKeyEntity>>
AccessKeyRepository::findByAccessKey(const std::string &accessKey) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM access_keys WHERE access_key = ? LIMIT 1",
      accessKey);
  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<bool> AccessKeyRepository::updateStatus(const std::string &accessKey,
                                                     const std::string &status) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE access_keys SET status = ? WHERE access_key = ? AND deleted = 0",
      status,
      accessKey);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool> AccessKeyRepository::markDeleted(const std::string &accessKey) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE access_keys SET deleted = 1 WHERE access_key = ?",
      accessKey);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool>
AccessKeyRepository::updateLastUsedAt(const std::string &accessKey,
                                      const std::string &dateTimeText) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE access_keys SET last_used_at = ? WHERE access_key = ?",
      dateTimeText,
      accessKey);
  co_return result.affectedRows() > 0;
}

} // namespace cloud

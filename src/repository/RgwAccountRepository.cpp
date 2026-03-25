#include "repository/RgwAccountRepository.h"

namespace cloud {

namespace {

constexpr const char *kSelectColumns =
    "id, user_id, tenant, rgw_uid, rgw_user_compound, status, last_error, "
    "last_sync_at";

} // namespace

std::optional<RgwAccountEntity>
RgwAccountRepository::mapRow(const drogon::orm::Row &row) const {
  RgwAccountEntity entity;
  entity.id = row["id"].as<int64_t>();
  entity.userId = row["user_id"].as<int64_t>();
  entity.tenant = row["tenant"].as<std::string>();
  entity.rgwUid = row["rgw_uid"].as<std::string>();
  entity.rgwUserCompound = row["rgw_user_compound"].as<std::string>();
  entity.status = row["status"].as<std::string>();
  entity.lastError = row["last_error"].isNull() ? "" : row["last_error"].as<std::string>();
  entity.lastSyncAt = row["last_sync_at"].isNull() ? "" : row["last_sync_at"].as<std::string>();
  return entity;
}

drogon::Task<bool> RgwAccountRepository::createMapping(const RgwAccountEntity &entity) {
  const std::string lastSyncAt =
      entity.lastSyncAt.empty() ? "1970-01-01 00:00:00" : entity.lastSyncAt;

  auto result = co_await db_->execSqlCoro(
      "INSERT INTO rgw_accounts(user_id, tenant, rgw_uid, rgw_user_compound, status, "
      "last_error, last_sync_at) "
      "VALUES(?, ?, ?, ?, ?, ?, ?) "
      "ON DUPLICATE KEY UPDATE "
      "tenant = VALUES(tenant), rgw_uid = VALUES(rgw_uid), "
      "rgw_user_compound = VALUES(rgw_user_compound), status = VALUES(status), "
      "last_error = VALUES(last_error), last_sync_at = VALUES(last_sync_at)",
      entity.userId,
      entity.tenant,
      entity.rgwUid,
      entity.rgwUserCompound,
      entity.status,
      entity.lastError,
      lastSyncAt);
  co_return result.affectedRows() > 0;
}

drogon::Task<std::optional<RgwAccountEntity>>
RgwAccountRepository::findByUserId(int64_t userId) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM rgw_accounts WHERE user_id = ? LIMIT 1",
      userId);
  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<std::optional<RgwAccountEntity>>
RgwAccountRepository::findByTenant(const std::string &tenant) {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
          " FROM rgw_accounts WHERE tenant = ? LIMIT 1",
      tenant);
  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<bool>
RgwAccountRepository::updateProvisionStatus(int64_t userId,
                                            const std::string &status,
                                            const std::string &lastError) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE rgw_accounts SET status = ?, last_error = ? WHERE user_id = ?",
      status,
      lastError,
      userId);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool>
RgwAccountRepository::updateLastSyncAt(int64_t userId,
                                       const std::string &dateTimeText) {
  auto result = co_await db_->execSqlCoro(
      "UPDATE rgw_accounts SET last_sync_at = ? WHERE user_id = ?",
      dateTimeText,
      userId);
  co_return result.affectedRows() > 0;
}

drogon::Task<std::vector<RgwAccountEntity>> RgwAccountRepository::listProvisioned() {
  auto result = co_await db_->execSqlCoro(
      "SELECT " + std::string(kSelectColumns) +
      " FROM rgw_accounts WHERE status = 'active'");

  std::vector<RgwAccountEntity> out;
  out.reserve(result.size());
  for (const auto &row : result) {
    auto mapped = mapRow(row);
    if (mapped.has_value()) {
      out.push_back(*mapped);
    }
  }
  co_return out;
}

} // namespace cloud

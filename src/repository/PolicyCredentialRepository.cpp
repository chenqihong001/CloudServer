#include "repository/PolicyCredentialRepository.h"

namespace cloud {

namespace {

constexpr const char *kSelectColumns = "id, user_id, "
                                       "tenant, "
                                       "rgw_user_compound, "
                                       "access_key, "
                                       "secret_key_cipher, "
                                       "status, created_at, "
                                       "last_rotated_at";

} // namespace

std::optional<PolicyCredentialEntity> PolicyCredentialRepository::mapRow(const drogon::orm::Row &row) const {
  PolicyCredentialEntity entity;
  entity.id = row["id"].as<int64_t>();
  entity.userId = row["user_id"].as<int64_t>();
  entity.tenant = row["tenant"].as<std::string>();
  entity.rgwUserCompound = row["rgw_user_compound"].as<std::string>();
  entity.accessKey = row["access_key"].as<std::string>();
  entity.secretKeyCipher = row["secret_key_cipher"].as<std::string>();
  entity.status = row["status"].as<std::string>();
  entity.createdAt = row["created_at"].isNull() ? "" : row["created_at"].as<std::string>();
  entity.lastRotatedAt = row["last_rotated_at"].isNull() ? ""
                                                         : row["last_"
                                                               "rotated_at"]
                                                               .as<std::string>();
  return entity;
}

drogon::Task<bool> PolicyCredentialRepository::upsertCredential(const PolicyCredentialEntity &entity) {
  const std::string lastRotatedAt = entity.lastRotatedAt.empty() ? "1970-01-01 "
                                                                   "00:00:00"
                                                                 : entity.lastRotatedAt;

  auto result = co_await db_->execSqlCoro("INSERT INTO "
                                          "rgw_policy_"
                                          "credentials(user_"
                                          "id, tenant, "
                                          "rgw_user_compound,"
                                          " "
                                          "access_key, "
                                          "secret_key_cipher,"
                                          " status, "
                                          "last_rotated_at) "
                                          "VALUES(?, ?, ?, "
                                          "?, ?, ?, ?) "
                                          "ON DUPLICATE KEY "
                                          "UPDATE "
                                          "tenant = "
                                          "VALUES(tenant), "
                                          "rgw_user_compound "
                                          "= "
                                          "VALUES(rgw_user_"
                                          "compound), "
                                          "access_key = "
                                          "VALUES(access_key)"
                                          ", "
                                          "secret_key_cipher "
                                          "= "
                                          "VALUES(secret_key_"
                                          "cipher), "
                                          "status = "
                                          "VALUES(status), "
                                          "last_rotated_at = "
                                          "VALUES(last_"
                                          "rotated_at)",
                                          entity.userId, entity.tenant, entity.rgwUserCompound, entity.accessKey, entity.secretKeyCipher,
                                          entity.status, lastRotatedAt);
  co_return result.affectedRows() > 0;
}

drogon::Task<std::optional<PolicyCredentialEntity>> PolicyCredentialRepository::findByUserId(int64_t userId) {
  auto result = co_await db_->execSqlCoro("SELECT " + std::string(kSelectColumns) +
                                              " FROM "
                                              "rgw_policy_"
                                              "credentials "
                                              "WHERE user_id "
                                              "= ? LIMIT 1",
                                          userId);
  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<bool> PolicyCredentialRepository::updateStatus(int64_t userId, const std::string &status) {
  auto result = co_await db_->execSqlCoro("UPDATE "
                                          "rgw_policy_"
                                          "credentials "
                                          "SET status = "
                                          "? WHERE "
                                          "user_id = ?",
                                          status, userId);
  co_return result.affectedRows() > 0;
}

} // namespace cloud

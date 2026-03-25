#include "repository/SessionRepository.h"

namespace cloud {

std::optional<SessionEntity> SessionRepository::mapRow(const drogon::orm::Row &row) const {
  SessionEntity entity;
  entity.userId = row["user_id"].as<int64_t>();
  entity.jti = row["jti"].as<std::string>();
  entity.refreshTokenHash = row["refresh_token_hash"].as<std::string>();
  entity.expireAtEpochSec = row["expire_at_epoch"].as<int64_t>();
  return entity;
}

drogon::Task<bool> SessionRepository::saveRefreshToken(const SessionEntity &entity) {
  auto result = co_await db_->execSqlCoro("INSERT INTO user_sessions(user_id, jti, refresh_token_hash, expire_at_epoch, revoked) "
                                          "VALUES(?, ?, ?, ?, 0) "
                                          "ON DUPLICATE KEY UPDATE refresh_token_hash = VALUES(refresh_token_hash), "
                                          "expire_at_epoch = VALUES(expire_at_epoch), revoked = 0",
                                          entity.userId, entity.jti, entity.refreshTokenHash, entity.expireAtEpochSec);
  co_return result.affectedRows() > 0;
}

drogon::Task<std::optional<SessionEntity>> SessionRepository::findByJti(const std::string &jti) {
  auto result = co_await db_->execSqlCoro("SELECT user_id, jti, refresh_token_hash, expire_at_epoch "
                                          "FROM user_sessions WHERE jti = ? AND revoked = 0 LIMIT 1",
                                          jti);
  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

drogon::Task<bool> SessionRepository::revokeByJti(const std::string &jti) {
  auto result = co_await db_->execSqlCoro("UPDATE user_sessions SET revoked = 1 WHERE jti = ? AND revoked = 0", jti);
  co_return result.affectedRows() > 0;
}

drogon::Task<bool> SessionRepository::revokeAllByUser(int64_t userId) {
  auto result = co_await db_->execSqlCoro("UPDATE user_sessions SET revoked = 1 WHERE user_id = ? AND revoked = 0", userId);
  co_return result.affectedRows() > 0;
}

drogon::Task<int64_t> SessionRepository::deleteExpired(int64_t nowEpochSec) {
  auto result = co_await db_->execSqlCoro("DELETE FROM user_sessions WHERE expire_at_epoch < ?", nowEpochSec);
  co_return static_cast<int64_t>(result.affectedRows());
}

} // namespace cloud

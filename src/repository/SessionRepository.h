#pragma once

#include "entity/SessionEntity.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <utility>

namespace cloud {

class SessionRepository {
public:
  explicit SessionRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<bool> saveRefreshToken(const SessionEntity &entity);
  drogon::Task<std::optional<SessionEntity>> findByJti(const std::string &jti);
  drogon::Task<bool> revokeByJti(const std::string &jti);
  drogon::Task<bool> revokeAllByUser(int64_t userId);
  drogon::Task<int64_t> deleteExpired(int64_t nowEpochSec);

private:
  std::optional<SessionEntity> mapRow(const drogon::orm::Row &row) const;

  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

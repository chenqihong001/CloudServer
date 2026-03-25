#pragma once

#include "entity/AuditLogEntity.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <optional>
#include <string>
#include <utility>

namespace cloud {

class AuditLogRepository {
public:
  explicit AuditLogRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<bool> insert(const AuditLogEntity &entity);
  drogon::Task<Json::Value> query(int64_t userId, int page, int pageSize);
  drogon::Task<std::optional<AuditLogEntity>> findById(int64_t id);

private:
  std::optional<AuditLogEntity> mapRow(const drogon::orm::Row &row) const;

  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

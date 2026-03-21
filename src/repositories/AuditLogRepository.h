#pragma once

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <cstdint>
#include <string>

namespace cloud {

class AuditLogRepository {
public:
  explicit AuditLogRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<void> insert(int64_t userId, const std::string &action,
                            const std::string &target, const std::string &result,
                            const Json::Value &detail);

private:
  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

#include "repositories/AuditLogRepository.h"

#include <json/writer.h>

namespace cloud {

drogon::Task<void> AuditLogRepository::insert(int64_t userId, const std::string &action,
                                              const std::string &target,
                                              const std::string &result,
                                              const Json::Value &detail) {
  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  const auto detailJson = Json::writeString(builder, detail);

  co_await db_->execSqlCoro(
      "INSERT INTO audit_logs(user_id, action, target, result, detail) "
      "VALUES(?, ?, ?, ?, ?)",
      userId, action, target, result, detailJson);
  co_return;
}

} // namespace cloud

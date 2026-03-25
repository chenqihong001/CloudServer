#include "repository/AuditLogRepository.h"

#include <json/reader.h>

namespace cloud {

std::optional<AuditLogEntity>
AuditLogRepository::mapRow(const drogon::orm::Row &row) const {
  AuditLogEntity entity;
  entity.id = row["id"].as<int64_t>();
  entity.userId = row["user_id"].as<int64_t>();
  entity.action = row["action"].as<std::string>();
  entity.target = row["target"].isNull() ? "" : row["target"].as<std::string>();
  entity.result = row["result"].as<std::string>();
  entity.requestId =
      row["request_id"].isNull() ? "" : row["request_id"].as<std::string>();
  entity.ip = row["ip"].isNull() ? "" : row["ip"].as<std::string>();
  entity.createdAt =
      row["created_at"].isNull() ? "" : row["created_at"].as<std::string>();

  const auto detailText =
      row["detail_json"].isNull() ? "{}" : row["detail_json"].as<std::string>();
  Json::CharReaderBuilder builder;
  JSONCPP_STRING errs;
  Json::Value detail;
  std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
  if (!reader->parse(detailText.data(), detailText.data() + detailText.size(),
                     &detail, &errs)) {
    detail = Json::objectValue;
  }
  entity.detail = std::move(detail);
  return entity;
}

drogon::Task<bool> AuditLogRepository::insert(const AuditLogEntity &entity) {
  Json::StreamWriterBuilder writerBuilder;
  const auto detailText = Json::writeString(writerBuilder, entity.detail);

  auto result = co_await db_->execSqlCoro(
      "INSERT INTO audit_logs(user_id, action, target, result, request_id, ip, "
      "detail_json) "
      "VALUES(?, ?, ?, ?, ?, ?, ?)",
      entity.userId, entity.action, entity.target, entity.result,
      entity.requestId, entity.ip, detailText);
  co_return result.affectedRows() > 0;
}

drogon::Task<Json::Value> AuditLogRepository::query(int64_t userId, int page,
                                                    int pageSize) {
  const int offset = (page - 1) * pageSize;
  auto result = co_await db_->execSqlCoro(
      "SELECT id, user_id, action, target, result, request_id, ip, "
      "detail_json, created_at "
      "FROM audit_logs WHERE user_id = ? ORDER BY id DESC LIMIT ? OFFSET ?",
      userId, pageSize, offset);

  Json::Value arr(Json::arrayValue);
  for (const auto &row : result) {
    auto mapped = mapRow(row);
    if (!mapped.has_value()) {
      continue;
    }

    Json::Value item;
    item["id"] = static_cast<Json::Int64>(mapped->id);
    item["action"] = mapped->action;
    item["target"] = mapped->target;
    item["result"] = mapped->result;
    item["request_id"] = mapped->requestId;
    item["ip"] = mapped->ip;
    item["detail"] = mapped->detail;
    item["created_at"] = mapped->createdAt;
    arr.append(item);
  }
  co_return arr;
}

drogon::Task<std::optional<AuditLogEntity>>
AuditLogRepository::findById(int64_t id) {
  auto result =
      co_await db_->execSqlCoro("SELECT id, user_id, action, target, result, "
                                "request_id, ip, detail_json, created_at "
                                "FROM audit_logs WHERE id = ? LIMIT 1",
                                id);
  if (result.empty()) {
    co_return std::nullopt;
  }
  co_return mapRow(result[0]);
}

} // namespace cloud

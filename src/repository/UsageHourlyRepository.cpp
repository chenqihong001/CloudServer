#include "repository/UsageHourlyRepository.h"

namespace cloud {

drogon::Task<bool>
UsageHourlyRepository::batchMergeHourly(const std::vector<UsageHourlyEntity> &rows) {
  for (const auto &row : rows) {
    co_await db_->execSqlCoro(
        "INSERT INTO usage_hourly(user_id, bucket_name, hour, requests, success_requests, "
        "failed_requests, upload_bytes, download_bytes) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?) "
        "ON DUPLICATE KEY UPDATE "
        "requests = requests + VALUES(requests), "
        "success_requests = success_requests + VALUES(success_requests), "
        "failed_requests = failed_requests + VALUES(failed_requests), "
        "upload_bytes = upload_bytes + VALUES(upload_bytes), "
        "download_bytes = download_bytes + VALUES(download_bytes)",
        row.userId,
        row.bucketName,
        row.hour,
        row.requests,
        row.successRequests,
        row.failedRequests,
        row.uploadBytes,
        row.downloadBytes);
  }
  co_return true;
}

drogon::Task<Json::Value>
UsageHourlyRepository::queryOverview(int64_t userId,
                                    const std::string &startHour,
                                    const std::string &endHour) {
  auto result = co_await db_->execSqlCoro(
      "SELECT IFNULL(SUM(requests),0) AS requests, "
      "IFNULL(SUM(success_requests),0) AS success_requests, "
      "IFNULL(SUM(failed_requests),0) AS failed_requests, "
      "IFNULL(SUM(upload_bytes),0) AS upload_bytes, "
      "IFNULL(SUM(download_bytes),0) AS download_bytes "
      "FROM usage_hourly WHERE user_id = ? AND hour >= ? AND hour <= ?",
      userId,
      startHour,
      endHour);

  Json::Value out;
  if (!result.empty()) {
    const auto &row = result[0];
    out["requests"] = static_cast<Json::Int64>(row["requests"].as<int64_t>());
    out["success_requests"] =
        static_cast<Json::Int64>(row["success_requests"].as<int64_t>());
    out["failed_requests"] =
        static_cast<Json::Int64>(row["failed_requests"].as<int64_t>());
    out["upload_bytes"] =
        static_cast<Json::Int64>(row["upload_bytes"].as<int64_t>());
    out["download_bytes"] =
        static_cast<Json::Int64>(row["download_bytes"].as<int64_t>());
  }
  co_return out;
}

drogon::Task<Json::Value>
UsageHourlyRepository::queryTimeline(int64_t userId,
                                    const std::string &startHour,
                                    const std::string &endHour,
                                    const std::string &bucketName) {
  std::string sql =
      "SELECT hour, IFNULL(SUM(requests),0) AS requests, "
      "IFNULL(SUM(success_requests),0) AS success_requests, "
      "IFNULL(SUM(failed_requests),0) AS failed_requests, "
      "IFNULL(SUM(upload_bytes),0) AS upload_bytes, "
      "IFNULL(SUM(download_bytes),0) AS download_bytes "
      "FROM usage_hourly WHERE user_id = ? AND hour >= ? AND hour <= ?";

  Json::Value arr(Json::arrayValue);
  if (bucketName.empty()) {
    sql += " GROUP BY hour ORDER BY hour ASC";
    auto result = co_await db_->execSqlCoro(sql, userId, startHour, endHour);
    for (const auto &row : result) {
      Json::Value item;
      item["hour"] = row["hour"].as<std::string>();
      item["requests"] = static_cast<Json::Int64>(row["requests"].as<int64_t>());
      item["success_requests"] =
          static_cast<Json::Int64>(row["success_requests"].as<int64_t>());
      item["failed_requests"] =
          static_cast<Json::Int64>(row["failed_requests"].as<int64_t>());
      item["upload_bytes"] =
          static_cast<Json::Int64>(row["upload_bytes"].as<int64_t>());
      item["download_bytes"] =
          static_cast<Json::Int64>(row["download_bytes"].as<int64_t>());
      arr.append(item);
    }
  } else {
    sql += " AND bucket_name = ? GROUP BY hour ORDER BY hour ASC";
    auto result = co_await db_->execSqlCoro(sql, userId, startHour, endHour, bucketName);
    for (const auto &row : result) {
      Json::Value item;
      item["hour"] = row["hour"].as<std::string>();
      item["requests"] = static_cast<Json::Int64>(row["requests"].as<int64_t>());
      item["success_requests"] =
          static_cast<Json::Int64>(row["success_requests"].as<int64_t>());
      item["failed_requests"] =
          static_cast<Json::Int64>(row["failed_requests"].as<int64_t>());
      item["upload_bytes"] =
          static_cast<Json::Int64>(row["upload_bytes"].as<int64_t>());
      item["download_bytes"] =
          static_cast<Json::Int64>(row["download_bytes"].as<int64_t>());
      arr.append(item);
    }
  }
  co_return arr;
}

drogon::Task<Json::Value>
UsageHourlyRepository::queryBucketHourly(int64_t userId,
                                         const std::string &startHour,
                                         const std::string &endHour) {
  auto result = co_await db_->execSqlCoro(
      "SELECT bucket_name, hour, requests, success_requests, failed_requests, "
      "upload_bytes, download_bytes "
      "FROM usage_hourly WHERE user_id = ? AND hour >= ? AND hour <= ? "
      "ORDER BY bucket_name ASC, hour ASC",
      userId,
      startHour,
      endHour);

  Json::Value arr(Json::arrayValue);
  for (const auto &row : result) {
    Json::Value item;
    item["bucket"] = row["bucket_name"].as<std::string>();
    item["hour"] = row["hour"].as<std::string>();
    item["requests"] = static_cast<Json::Int64>(row["requests"].as<int64_t>());
    item["success_requests"] =
        static_cast<Json::Int64>(row["success_requests"].as<int64_t>());
    item["failed_requests"] =
        static_cast<Json::Int64>(row["failed_requests"].as<int64_t>());
    item["upload_bytes"] =
        static_cast<Json::Int64>(row["upload_bytes"].as<int64_t>());
    item["download_bytes"] =
        static_cast<Json::Int64>(row["download_bytes"].as<int64_t>());
    arr.append(item);
  }
  co_return arr;
}

drogon::Task<Json::Value>
UsageHourlyRepository::queryErrorBreakdown(int64_t userId,
                                           const std::string &startHour,
                                           const std::string &endHour) {
  auto result = co_await db_->execSqlCoro(
      "SELECT bucket_name, IFNULL(SUM(failed_requests),0) AS failed_requests "
      "FROM usage_hourly WHERE user_id = ? AND hour >= ? AND hour <= ? "
      "GROUP BY bucket_name ORDER BY failed_requests DESC",
      userId,
      startHour,
      endHour);

  Json::Value arr(Json::arrayValue);
  for (const auto &row : result) {
    Json::Value item;
    item["bucket"] = row["bucket_name"].as<std::string>();
    item["failed_requests"] =
        static_cast<Json::Int64>(row["failed_requests"].as<int64_t>());
    arr.append(item);
  }
  co_return arr;
}

drogon::Task<Json::Value>
UsageHourlyRepository::queryTopBuckets(int64_t userId,
                                       const std::string &startHour,
                                       const std::string &endHour,
                                       int limit) {
  auto result = co_await db_->execSqlCoro(
      "SELECT bucket_name, IFNULL(SUM(requests),0) AS requests, "
      "IFNULL(SUM(upload_bytes),0) AS upload_bytes, "
      "IFNULL(SUM(download_bytes),0) AS download_bytes "
      "FROM usage_hourly WHERE user_id = ? AND hour >= ? AND hour <= ? "
      "GROUP BY bucket_name ORDER BY requests DESC LIMIT ?",
      userId,
      startHour,
      endHour,
      limit);

  Json::Value arr(Json::arrayValue);
  for (const auto &row : result) {
    Json::Value item;
    item["bucket"] = row["bucket_name"].as<std::string>();
    item["requests"] = static_cast<Json::Int64>(row["requests"].as<int64_t>());
    item["upload_bytes"] =
        static_cast<Json::Int64>(row["upload_bytes"].as<int64_t>());
    item["download_bytes"] =
        static_cast<Json::Int64>(row["download_bytes"].as<int64_t>());
    arr.append(item);
  }
  co_return arr;
}

} // namespace cloud

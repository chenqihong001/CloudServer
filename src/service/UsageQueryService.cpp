#include "service/UsageQueryService.h"

#include <sstream>

namespace cloud {

int64_t UsageQueryService::readInt64Safe(const Json::Value &obj, const char *key) {
  if (!obj.isMember(key)) {
    return 0;
  }

  if (obj[key].isInt64()) {
    return obj[key].asInt64();
  }
  if (obj[key].isUInt64()) {
    return static_cast<int64_t>(obj[key].asUInt64());
  }
  if (obj[key].isInt()) {
    return obj[key].asInt();
  }
  if (obj[key].isUInt()) {
    return obj[key].asUInt();
  }
  if (obj[key].isString()) {
    try {
      return std::stoll(obj[key].asString());
    } catch (...) {
      return 0;
    }
  }
  return 0;
}

drogon::Task<ApiResult<Json::Value>>
UsageQueryService::getOverview(int64_t userId,
                               const std::string &startHour,
                               const std::string &endHour) {
  auto overview = co_await usageHourlyRepository_.queryOverview(userId, startHour, endHour);

  Json::Value data;
  data["overview"] = overview;

  auto mapping = co_await rgwAccountRepository_.findByUserId(userId);
  if (mapping.has_value() && mapping->status == "active") {
    auto statsResp = co_await rgwAdminClient_.getUserStats(mapping->rgwUserCompound);
    if (statsResp.ok()) {
      data["usage_stats"] = *statsResp.data;
    }
  }

  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
UsageQueryService::getTimeline(int64_t userId,
                               const std::string &startHour,
                               const std::string &endHour,
                               const std::string &bucketName) {
  auto timeline =
      co_await usageHourlyRepository_.queryTimeline(userId, startHour, endHour, bucketName);

  Json::Value data;
  data["items"] = timeline;
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
UsageQueryService::getBucketHourly(int64_t userId,
                                   const std::string &startHour,
                                   const std::string &endHour) {
  auto details = co_await usageHourlyRepository_.queryBucketHourly(userId, startHour, endHour);
  Json::Value data;
  data["items"] = details;
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
UsageQueryService::getErrorBreakdown(int64_t userId,
                                     const std::string &startHour,
                                     const std::string &endHour) {
  auto details = co_await usageHourlyRepository_.queryErrorBreakdown(userId, startHour, endHour);
  Json::Value data;
  data["items"] = details;
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
UsageQueryService::getCapacityOverview(int64_t userId) {
  auto mapping = co_await rgwAccountRepository_.findByUserId(userId);
  if (!mapping.has_value() || mapping->status != "active") {
    co_return ApiResult<Json::Value>::failure(
        makeServiceError(ErrorCode::kProvisionFailed, "rgw account not provisioned"));
  }

  auto statsResp = co_await rgwAdminClient_.getUserStats(mapping->rgwUserCompound);
  if (!statsResp.ok()) {
    co_return ApiResult<Json::Value>::failure(
        statsResp.error.value_or(makeServiceError(ErrorCode::kRgwCommandFailed,
                                                  "query user stats failed")));
  }

  const auto &root = *statsResp.data;
  Json::Value data;
  data["raw"] = root;

  if (root.isMember("stats") && root["stats"].isObject()) {
    const auto &stats = root["stats"];
    data["used_bytes"] = static_cast<Json::Int64>(readInt64Safe(stats, "size_actual"));
    data["used_bytes_rounded"] =
        static_cast<Json::Int64>(readInt64Safe(stats, "size_actual_rounded"));
    data["objects"] = static_cast<Json::Int64>(readInt64Safe(stats, "num_objects"));
  } else {
    data["used_bytes"] = static_cast<Json::Int64>(0);
    data["used_bytes_rounded"] = static_cast<Json::Int64>(0);
    data["objects"] = static_cast<Json::Int64>(0);
  }

  if (root.isMember("user_quota") && root["user_quota"].isObject()) {
    const auto &quota = root["user_quota"];
    data["quota_enabled"] = quota.get("enabled", false).asBool();
    data["quota_max_size"] = static_cast<Json::Int64>(readInt64Safe(quota, "max_size_kb")) *
                             static_cast<Json::Int64>(1024);
    data["quota_max_objects"] =
        static_cast<Json::Int64>(readInt64Safe(quota, "max_objects"));
  } else {
    data["quota_enabled"] = false;
    data["quota_max_size"] = static_cast<Json::Int64>(0);
    data["quota_max_objects"] = static_cast<Json::Int64>(0);
  }

  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
UsageQueryService::getTopBuckets(int64_t userId,
                                 const std::string &startHour,
                                 const std::string &endHour,
                                 int limit) {
  auto top = co_await usageHourlyRepository_.queryTopBuckets(userId, startHour, endHour, limit);
  Json::Value data;
  data["items"] = top;
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
UsageQueryService::exportUsageCsv(int64_t userId,
                                  const std::string &startHour,
                                  const std::string &endHour) {
  auto detail = co_await usageHourlyRepository_.queryBucketHourly(userId, startHour, endHour);

  std::ostringstream csv;
  csv << "bucket,hour,requests,success_requests,failed_requests,upload_bytes,download_bytes\n";
  for (const auto &item : detail) {
    csv << item.get("bucket", "").asString() << ','
        << item.get("hour", "").asString() << ','
        << item.get("requests", 0).asInt64() << ','
        << item.get("success_requests", 0).asInt64() << ','
        << item.get("failed_requests", 0).asInt64() << ','
        << item.get("upload_bytes", 0).asInt64() << ','
        << item.get("download_bytes", 0).asInt64() << '\n';
  }

  Json::Value data;
  data["content_type"] = "text/csv";
  data["filename"] = "usage-export.csv";
  data["csv"] = csv.str();
  co_return ApiResult<Json::Value>::success(std::move(data));
}

} // namespace cloud


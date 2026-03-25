#include "service/UsageIngestService.h"

#include <algorithm>

namespace cloud {

std::string UsageIngestService::normalizeHour(const std::string &dateTimeText) {
  if (dateTimeText.size() < 13) {
    return "";
  }

  std::string out = dateTimeText.substr(0, 13);
  // Support both "2026-03-22 12:00:00" and "2026-03-22T12:00:00"
  if (out.size() >= 11 && out[10] == 'T') {
    out[10] = ' ';
  }
  out += ":00:00";
  return out;
}

int64_t UsageIngestService::readInt64Safe(const Json::Value &obj, const char *key) {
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

void UsageIngestService::mergeUsageRow(
    std::unordered_map<std::string, UsageHourlyEntity> *rows,
    const UsageHourlyEntity &delta) {
  if (rows == nullptr) {
    return;
  }
  const auto key = delta.bucketName + "|" + delta.hour;
  auto it = rows->find(key);
  if (it == rows->end()) {
    rows->emplace(key, delta);
    return;
  }

  it->second.requests += delta.requests;
  it->second.successRequests += delta.successRequests;
  it->second.failedRequests += delta.failedRequests;
  it->second.uploadBytes += delta.uploadBytes;
  it->second.downloadBytes += delta.downloadBytes;
}

std::vector<UsageHourlyEntity>
UsageIngestService::parseUsageRows(int64_t userId, const Json::Value &usageJson) {
  std::unordered_map<std::string, UsageHourlyEntity> merged;

  if (!usageJson.isObject() || !usageJson.isMember("entries") ||
      !usageJson["entries"].isArray()) {
    return {};
  }

  for (const auto &entry : usageJson["entries"]) {
    const std::string entryTime = entry.get("time", "").asString();
    if (!entry.isMember("buckets") || !entry["buckets"].isArray()) {
      continue;
    }

    for (const auto &bucketNode : entry["buckets"]) {
      const std::string bucketName = bucketNode.get("bucket", "").asString();
      if (bucketName.empty()) {
        continue;
      }

      const std::string hour =
          normalizeHour(bucketNode.get("time", entryTime).asString());
      if (hour.empty()) {
        continue;
      }

      if (!bucketNode.isMember("categories") || !bucketNode["categories"].isArray()) {
        continue;
      }

      for (const auto &cat : bucketNode["categories"]) {
        const int64_t ops = readInt64Safe(cat, "ops");
        int64_t successOps = readInt64Safe(cat, "successful_ops");
        if (successOps == 0 && ops > 0) {
          // Some versions don't expose successful_ops explicitly.
          successOps = ops;
        }

        UsageHourlyEntity row;
        row.userId = userId;
        row.bucketName = bucketName;
        row.hour = hour;
        row.requests = std::max<int64_t>(ops, 0);
        row.successRequests = std::max<int64_t>(successOps, 0);
        row.failedRequests =
            std::max<int64_t>(row.requests - row.successRequests, 0);
        // RGW usage usually reports bytes_received/upload and bytes_sent/download.
        row.uploadBytes = std::max<int64_t>(readInt64Safe(cat, "bytes_received"), 0);
        row.downloadBytes = std::max<int64_t>(readInt64Safe(cat, "bytes_sent"), 0);

        mergeUsageRow(&merged, row);
      }
    }
  }

  std::vector<UsageHourlyEntity> out;
  out.reserve(merged.size());
  for (auto &pair : merged) {
    out.push_back(std::move(pair.second));
  }
  return out;
}

drogon::Task<ApiResult<Json::Value>>
UsageIngestService::ingestUserUsage(int64_t userId,
                                    const std::string &startDate,
                                    const std::string &endDate) {
  auto mapping = co_await rgwAccountRepository_.findByUserId(userId);
  if (!mapping.has_value() || mapping->status != "active") {
    co_return ApiResult<Json::Value>::failure(
        makeServiceError(ErrorCode::kProvisionFailed, "rgw account not provisioned"));
  }

  auto usageResp =
      co_await rgwAdminClient_.getUsage(mapping->rgwUserCompound, startDate, endDate);
  if (!usageResp.ok()) {
    co_return ApiResult<Json::Value>::failure(
        usageResp.error.value_or(makeServiceError(ErrorCode::kRgwCommandFailed,
                                                  "get usage failed")));
  }

  auto rows = parseUsageRows(userId, *usageResp.data);
  (void)co_await usageHourlyRepository_.batchMergeHourly(rows);
  (void)co_await rgwAccountRepository_.updateLastSyncAt(userId, endDate + " 00:00:00");

  Json::Value data;
  data["ingested_rows"] = static_cast<Json::Int64>(rows.size());
  data["user_id"] = static_cast<Json::Int64>(userId);
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<EmptyData>>
UsageIngestService::ingestAllProvisioned(const std::string &startDate,
                                         const std::string &endDate) {
  auto mappings = co_await rgwAccountRepository_.listProvisioned();
  for (const auto &mapping : mappings) {
    auto usageResp =
        co_await rgwAdminClient_.getUsage(mapping.rgwUserCompound, startDate, endDate);
    if (!usageResp.ok()) {
      continue;
    }

    auto rows = parseUsageRows(mapping.userId, *usageResp.data);
    (void)co_await usageHourlyRepository_.batchMergeHourly(rows);
    (void)co_await rgwAccountRepository_.updateLastSyncAt(mapping.userId,
                                                          endDate + " 00:00:00");
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

} // namespace cloud


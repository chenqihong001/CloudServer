#pragma once

#include "common/ErrorCode.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <vector>

namespace cloud {

struct UsageOverview {
  std::string rgwUser;
  int64_t totalBytes = 0;
  int64_t ops = 0;
  int64_t bytesIn = 0;
  int64_t bytesOut = 0;
  std::string lastStatDate;
};

struct UsageOverviewResult {
  std::optional<UsageOverview> data;
  std::optional<ServiceError> error;

  bool ok() const { return data.has_value(); }
};

struct UsageTrendPoint {
  std::string statDate;
  int64_t totalBytes = 0;
  int64_t ops = 0;
  int64_t bytesIn = 0;
  int64_t bytesOut = 0;
};

struct UsageTrend {
  std::string rgwUser;
  int days = 7;
  std::string granularity = "day";
  std::string rangeStart;
  std::string rangeEnd;
  std::vector<UsageTrendPoint> points;
};

struct UsageTrendResult {
  std::optional<UsageTrend> data;
  std::optional<ServiceError> error;

  bool ok() const { return data.has_value(); }
};

class UsageService {
public:
  explicit UsageService(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  /**
   * @brief 查询当前用户 usage 总览。
   */
  drogon::Task<UsageOverviewResult> getOverviewForUser(int64_t userId);

  /**
   * @brief 查询当前用户近 N 天 usage 趋势（按天）。
   */
  drogon::Task<UsageTrendResult> getTrendForUser(int64_t userId, int days,
                                                 const std::string &granularity);

private:
  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

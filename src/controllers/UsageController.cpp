#include "controllers/UsageController.h"

#include "common/ApiResponse.h"
#include "services/UsageService.h"
#include "services/UsageSyncService.h"

#include <drogon/drogon.h>
#include <ctime>
#include <iomanip>
#include <cctype>
#include <regex>
#include <sstream>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

std::string currentDateString() {
  std::time_t now = std::time(nullptr);
  std::tm localTime{};
  localtime_r(&now, &localTime);

  std::ostringstream out;
  out << std::put_time(&localTime, "%Y-%m-%d");
  return out.str();
}

bool isValidStatDate(const std::string &value) {
  static const std::regex pattern(R"(^\d{4}-\d{2}-\d{2}$)");
  return std::regex_match(value, pattern);
}

int parseTrendDays(const std::string &value, bool *ok) {
  if (ok) {
    *ok = true;
  }
  if (value.empty()) {
    return 7;
  }

  try {
    int parsed = std::stoi(value);
    if (parsed < 1 || parsed > 90) {
      if (ok) {
        *ok = false;
      }
      return 7;
    }
    return parsed;
  } catch (...) {
    if (ok) {
      *ok = false;
    }
    return 7;
  }
}

std::string toLowerCopy(std::string value) {
  for (auto &ch : value) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return value;
}

std::string parseGranularity(const std::string &value, bool *ok) {
  if (ok) {
    *ok = true;
  }

  if (value.empty()) {
    return "day";
  }

  const auto normalized = toLowerCopy(value);
  if (normalized == "day" || normalized == "week" || normalized == "month") {
    return normalized;
  }

  if (ok) {
    *ok = false;
  }
  return "day";
}

} // namespace

drogon::Task<> UsageController::overview(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    LOG_INFO << "enter usage overview controller";
    const auto userId = req->attributes()->get<int64_t>("user_id");
    UsageService usageService(drogon::app().getDbClient("default"));
    auto overviewResult = co_await usageService.getOverviewForUser(userId);
    if (!overviewResult.ok()) {
      cb(makeErr(overviewResult.error.value_or(
          makeServiceError(ErrorCode::kInternalError))));
      co_return;
    }

    // 即使暂时没有 usage_daily 数据，也返回 0 值结构，便于前端直接渲染。
    Json::Value data;
    data["rgw_user"] = overviewResult.data->rgwUser;
    data["total_bytes"] = Json::Int64(overviewResult.data->totalBytes);
    data["ops"] = Json::Int64(overviewResult.data->ops);
    data["bytes_in"] = Json::Int64(overviewResult.data->bytesIn);
    data["bytes_out"] = Json::Int64(overviewResult.data->bytesOut);
    data["last_stat_date"] = overviewResult.data->lastStatDate;
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "usage overview failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

drogon::Task<> UsageController::trend(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    const auto userId = req->attributes()->get<int64_t>("user_id");

    bool daysValid = true;
    const int days = parseTrendDays(req->getParameter("days"), &daysValid);
    if (!daysValid) {
      cb(makeErr(ErrorCode::kBadRequest,
                 "days must be an integer between 1 and 90"));
      co_return;
    }

    bool granularityValid = true;
    const auto granularity =
        parseGranularity(req->getParameter("granularity"), &granularityValid);
    if (!granularityValid) {
      cb(makeErr(ErrorCode::kBadRequest,
                 "granularity must be one of day, week, month"));
      co_return;
    }

    UsageService usageService(drogon::app().getDbClient("default"));
    auto trendResult =
        co_await usageService.getTrendForUser(userId, days, granularity);
    if (!trendResult.ok()) {
      cb(makeErr(
          trendResult.error.value_or(makeServiceError(ErrorCode::kInternalError))));
      co_return;
    }

    Json::Value data;
    data["rgw_user"] = trendResult.data->rgwUser;
    data["days"] = trendResult.data->days;
    data["granularity"] = trendResult.data->granularity;
    data["range_start"] = trendResult.data->rangeStart;
    data["range_end"] = trendResult.data->rangeEnd;

    Json::Value points(Json::arrayValue);
    for (const auto &point : trendResult.data->points) {
      Json::Value item;
      item["stat_date"] = point.statDate;
      item["total_bytes"] = Json::Int64(point.totalBytes);
      item["ops"] = Json::Int64(point.ops);
      item["bytes_in"] = Json::Int64(point.bytesIn);
      item["bytes_out"] = Json::Int64(point.bytesOut);
      points.append(item);
    }
    data["points"] = points;
    data["count"] = static_cast<Json::Int64>(trendResult.data->points.size());
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "usage trend failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

drogon::Task<> UsageController::sync(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    const auto userId = req->attributes()->get<int64_t>("user_id");

    std::string statDate = currentDateString();
    auto json = req->getJsonObject();
    if (json && json->isMember("stat_date")) {
      statDate = (*json)["stat_date"].asString();
    }

    if (!isValidStatDate(statDate)) {
      cb(makeErr(ErrorCode::kBadRequest, "stat_date must be YYYY-MM-DD"));
      co_return;
    }

    UsageSyncService usageSyncService(drogon::app().getDbClient("default"),
                                      RgwAdminAdapter("radosgw-admin"));
    ServiceError error = makeServiceError(ErrorCode::kInternalError);
    auto syncResult =
        co_await usageSyncService.syncDailyUsageForUser(userId, statDate, &error);
    if (!syncResult.has_value()) {
      cb(makeErr(error));
      co_return;
    }

    Json::Value data;
    data["rgw_user"] = syncResult->rgwUser;
    data["stat_date"] = syncResult->statDate;
    data["total_bytes"] = static_cast<Json::Int64>(syncResult->totalBytes);
    data["ops"] = static_cast<Json::Int64>(syncResult->ops);
    data["bytes_in"] = static_cast<Json::Int64>(syncResult->bytesIn);
    data["bytes_out"] = static_cast<Json::Int64>(syncResult->bytesOut);
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "usage sync failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

} // namespace cloud

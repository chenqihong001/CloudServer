#include "services/UsageService.h"

#include "repositories/CredentialRepository.h"
#include "repositories/TenantBindingRepository.h"

#include <cctype>
#include <ctime>
#include <exception>
#include <iomanip>
#include <sstream>
#include <unordered_map>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

std::string formatDate(const std::tm &tmValue) {
  std::ostringstream out;
  out << std::put_time(&tmValue, "%Y-%m-%d");
  return out.str();
}

std::string toLowerCopy(std::string value) {
  for (auto &ch : value) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return value;
}

bool parseDate(const std::string &value, std::tm *out) {
  if (!out) {
    return false;
  }

  std::tm parsed{};
  std::istringstream in(value);
  in >> std::get_time(&parsed, "%Y-%m-%d");
  if (in.fail()) {
    return false;
  }

  parsed.tm_hour = 12;
  parsed.tm_min = 0;
  parsed.tm_sec = 0;
  parsed.tm_isdst = -1;
  if (std::mktime(&parsed) == -1) {
    return false;
  }

  *out = parsed;
  return true;
}

std::string currentDateString() {
  const std::time_t now = std::time(nullptr);
  std::tm localTime{};
  localtime_r(&now, &localTime);
  return formatDate(localTime);
}

std::string dateDaysAgoString(int daysAgo) {
  std::time_t now = std::time(nullptr);
  now -= static_cast<std::time_t>(daysAgo) * 24 * 60 * 60;
  std::tm localTime{};
  localtime_r(&now, &localTime);
  return formatDate(localTime);
}

std::string nextDateString(const std::string &current) {
  std::tm parsed{};
  if (!parseDate(current, &parsed)) {
    return current;
  }

  std::time_t timestamp = std::mktime(&parsed);
  timestamp += 24 * 60 * 60;

  std::tm next{};
  localtime_r(&timestamp, &next);
  return formatDate(next);
}

std::string addDaysString(const std::string &current, int deltaDays) {
  std::tm parsed{};
  if (!parseDate(current, &parsed)) {
    return current;
  }

  std::time_t timestamp = std::mktime(&parsed);
  timestamp += static_cast<std::time_t>(deltaDays) * 24 * 60 * 60;

  std::tm next{};
  localtime_r(&timestamp, &next);
  return formatDate(next);
}

std::string weekStartDateString(const std::string &date) {
  std::tm parsed{};
  if (!parseDate(date, &parsed)) {
    return date;
  }

  std::time_t timestamp = std::mktime(&parsed);
  // tm_wday: Sunday=0, Monday=1, ..., Saturday=6
  const int offsetDays = (parsed.tm_wday + 6) % 7;
  timestamp -= static_cast<std::time_t>(offsetDays) * 24 * 60 * 60;

  std::tm monday{};
  localtime_r(&timestamp, &monday);
  return formatDate(monday);
}

std::string monthStartDateString(const std::string &date) {
  std::tm parsed{};
  if (!parseDate(date, &parsed)) {
    return date;
  }

  parsed.tm_mday = 1;
  parsed.tm_hour = 12;
  parsed.tm_min = 0;
  parsed.tm_sec = 0;
  parsed.tm_isdst = -1;
  std::mktime(&parsed);
  return formatDate(parsed);
}

std::string nextMonthStartDateString(const std::string &monthStartDate) {
  std::tm parsed{};
  if (!parseDate(monthStartDate, &parsed)) {
    return monthStartDate;
  }

  parsed.tm_mday = 1;
  parsed.tm_mon += 1;
  parsed.tm_hour = 12;
  parsed.tm_min = 0;
  parsed.tm_sec = 0;
  parsed.tm_isdst = -1;
  std::mktime(&parsed);
  return formatDate(parsed);
}

} // namespace

drogon::Task<UsageOverviewResult> UsageService::getOverviewForUser(int64_t userId) {
  UsageOverviewResult result;

  try {
    LOG_INFO << "loading usage overview for user_id=" << userId;
    TenantBindingRepository bindingRepository(db_);
    auto binding = co_await bindingRepository.findByUserId(userId);
    if (!binding.has_value()) {
      LOG_INFO << "no usage binding found for user_id=" << userId;
      result.error = makeServiceError(ErrorCode::kCredentialNotFound);
      co_return result;
    }

    // 没有有效 AK/SK 时，控制台还不能把它视为已完成对象存储开通。
    CredentialRepository credentialRepository(db_);
    auto activeCredential =
        co_await credentialRepository.findActiveByBindingId(binding->id);
    if (!activeCredential.has_value()) {
      LOG_INFO << "no active credential found for usage overview, binding_id="
               << binding->id;
      result.error = makeServiceError(ErrorCode::kCredentialNotFound);
      co_return result;
    }

    LOG_INFO << "usage binding loaded for user_id=" << userId
             << ", rgw_user=" << binding->rgwUserCompound;
    auto rows = co_await db_->execSqlCoro(
        "SELECT "
        "COALESCE(SUM(total_bytes), 0) AS total_bytes, "
        "COALESCE(SUM(ops), 0) AS ops, "
        "COALESCE(SUM(bytes_in), 0) AS bytes_in, "
        "COALESCE(SUM(bytes_out), 0) AS bytes_out, "
        "COALESCE(DATE_FORMAT(MAX(stat_date), '%Y-%m-%d'), '') AS last_stat_date "
        "FROM usage_daily WHERE rgw_user_compound = ?",
        binding->rgwUserCompound);

    // 汇总接口即使暂时没有 usage 数据，也返回 0 值对象，方便前端直接展示。
    UsageOverview overview;
    overview.rgwUser = binding->rgwUserCompound;
    if (!rows.empty()) {
      overview.totalBytes = rows[0]["total_bytes"].as<int64_t>();
      overview.ops = rows[0]["ops"].as<int64_t>();
      overview.bytesIn = rows[0]["bytes_in"].as<int64_t>();
      overview.bytesOut = rows[0]["bytes_out"].as<int64_t>();
      overview.lastStatDate = rows[0]["last_stat_date"].as<std::string>();
    }

    result.data = overview;
    co_return result;
  } catch (const std::exception &e) {
    LOG_ERROR << "load usage overview failed for user_id=" << userId
              << ": " << e.what();
    result.error = makeServiceError(ErrorCode::kDbError);
    co_return result;
  }
}

drogon::Task<UsageTrendResult>
UsageService::getTrendForUser(int64_t userId, int days,
                              const std::string &granularity) {
  UsageTrendResult result;

  if (days < 1 || days > 90) {
    result.error = makeServiceError(ErrorCode::kBadRequest,
                                    "days must be an integer between 1 and 90");
    co_return result;
  }

  const auto granularityNorm = toLowerCopy(granularity.empty() ? "day" : granularity);
  if (granularityNorm != "day" && granularityNorm != "week" &&
      granularityNorm != "month") {
    result.error = makeServiceError(
        ErrorCode::kBadRequest, "granularity must be one of day, week, month");
    co_return result;
  }

  try {
    TenantBindingRepository bindingRepository(db_);
    CredentialRepository credentialRepository(db_);

    auto binding = co_await bindingRepository.findByUserId(userId);
    if (!binding.has_value()) {
      result.error = makeServiceError(ErrorCode::kCredentialNotFound);
      co_return result;
    }

    auto activeCredential =
        co_await credentialRepository.findActiveByBindingId(binding->id);
    if (!activeCredential.has_value()) {
      result.error = makeServiceError(ErrorCode::kCredentialNotFound);
      co_return result;
    }

    UsageTrend trend;
    trend.rgwUser = binding->rgwUserCompound;
    trend.days = days;
    trend.granularity = granularityNorm;
    trend.rangeEnd = currentDateString();
    trend.rangeStart = dateDaysAgoString(days - 1);

    auto rows = co_await db_->execSqlCoro(
        "SELECT DATE_FORMAT(stat_date, '%Y-%m-%d') AS stat_date, total_bytes, "
        "ops, bytes_in, bytes_out "
        "FROM usage_daily "
        "WHERE rgw_user_compound = ? AND stat_date BETWEEN ? AND ? "
        "ORDER BY stat_date ASC",
        binding->rgwUserCompound, trend.rangeStart, trend.rangeEnd);

    std::unordered_map<std::string, UsageTrendPoint> pointByDate;
    pointByDate.reserve(rows.size());
    for (const auto &row : rows) {
      UsageTrendPoint point;
      point.statDate = row["stat_date"].as<std::string>();
      point.totalBytes = row["total_bytes"].as<int64_t>();
      point.ops = row["ops"].as<int64_t>();
      point.bytesIn = row["bytes_in"].as<int64_t>();
      point.bytesOut = row["bytes_out"].as<int64_t>();
      pointByDate[point.statDate] = std::move(point);
    }

    std::vector<UsageTrendPoint> dayPoints;
    dayPoints.reserve(static_cast<size_t>(days));

    // Day 粒度先按完整时间窗补齐。Week/Month 在此基础上做二次聚合。
    for (std::string day = trend.rangeStart;; day = nextDateString(day)) {
      auto it = pointByDate.find(day);
      if (it != pointByDate.end()) {
        dayPoints.push_back(it->second);
      } else {
        UsageTrendPoint point;
        point.statDate = day;
        dayPoints.push_back(std::move(point));
      }

      if (day == trend.rangeEnd) {
        break;
      }
    }

    if (granularityNorm == "day") {
      trend.points = std::move(dayPoints);
      result.data = std::move(trend);
      co_return result;
    }

    std::unordered_map<std::string, UsageTrendPoint> aggregated;
    aggregated.reserve(dayPoints.size());
    for (const auto &point : dayPoints) {
      const auto bucketKey = granularityNorm == "week"
                                 ? weekStartDateString(point.statDate)
                                 : monthStartDateString(point.statDate);

      auto &bucket = aggregated[bucketKey];
      if (bucket.statDate.empty()) {
        bucket.statDate = bucketKey;
      }
      bucket.ops += point.ops;
      bucket.bytesIn += point.bytesIn;
      bucket.bytesOut += point.bytesOut;
      // 容量是快照值，按桶内最后一天覆盖，代表该周期末容量。
      bucket.totalBytes = point.totalBytes;
    }

    const auto bucketStart = granularityNorm == "week"
                                 ? weekStartDateString(trend.rangeStart)
                                 : monthStartDateString(trend.rangeStart);
    const auto bucketEnd = granularityNorm == "week"
                               ? weekStartDateString(trend.rangeEnd)
                               : monthStartDateString(trend.rangeEnd);

    std::string bucket = bucketStart;
    for (int guard = 0; guard < 400 && !bucket.empty() && bucket <= bucketEnd;
         ++guard) {
      auto it = aggregated.find(bucket);
      if (it != aggregated.end()) {
        trend.points.push_back(it->second);
      } else {
        UsageTrendPoint emptyPoint;
        emptyPoint.statDate = bucket;
        trend.points.push_back(std::move(emptyPoint));
      }

      if (bucket == bucketEnd) {
        break;
      }

      const auto nextBucket = granularityNorm == "week"
                                  ? addDaysString(bucket, 7)
                                  : nextMonthStartDateString(bucket);
      if (nextBucket <= bucket) {
        break;
      }
      bucket = nextBucket;
    }

    result.data = std::move(trend);
    co_return result;
  } catch (const std::exception &e) {
    LOG_ERROR << "load usage trend failed for user_id=" << userId
              << ", days=" << days << ": " << e.what();
    result.error = makeServiceError(ErrorCode::kDbError);
    co_return result;
  }
}

} // namespace cloud

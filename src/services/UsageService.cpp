#include "services/UsageService.h"

#include "repositories/CredentialRepository.h"
#include "repositories/TenantBindingRepository.h"

#include <ctime>
#include <exception>
#include <iomanip>
#include <sstream>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

std::string formatDate(const std::tm &tmValue) {
  std::ostringstream out;
  out << std::put_time(&tmValue, "%Y-%m-%d");
  return out.str();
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

drogon::Task<UsageTrendResult> UsageService::getTrendForUser(int64_t userId,
                                                             int days) {
  UsageTrendResult result;

  if (days < 1 || days > 90) {
    result.error = makeServiceError(ErrorCode::kBadRequest,
                                    "days must be an integer between 1 and 90");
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
    trend.rangeEnd = currentDateString();
    trend.rangeStart = dateDaysAgoString(days - 1);

    auto rows = co_await db_->execSqlCoro(
        "SELECT DATE_FORMAT(stat_date, '%Y-%m-%d') AS stat_date, total_bytes, "
        "ops, bytes_in, bytes_out "
        "FROM usage_daily "
        "WHERE rgw_user_compound = ? AND stat_date BETWEEN ? AND ? "
        "ORDER BY stat_date ASC",
        binding->rgwUserCompound, trend.rangeStart, trend.rangeEnd);

    for (const auto &row : rows) {
      UsageTrendPoint point;
      point.statDate = row["stat_date"].as<std::string>();
      point.totalBytes = row["total_bytes"].as<int64_t>();
      point.ops = row["ops"].as<int64_t>();
      point.bytesIn = row["bytes_in"].as<int64_t>();
      point.bytesOut = row["bytes_out"].as<int64_t>();
      trend.points.push_back(std::move(point));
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

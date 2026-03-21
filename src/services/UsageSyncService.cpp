#include "services/UsageSyncService.h"

#include "repositories/AuditLogRepository.h"
#include "repositories/CredentialRepository.h"
#include "repositories/TenantBindingRepository.h"
#include "repositories/UsageDailyRepository.h"

#include <exception>
#include <unordered_set>
#include <trantor/utils/Logger.h>

namespace cloud {

ServiceError
UsageSyncService::buildRgwServiceError(const RgwCommandError &error) const {
  auto code = errorCodeFromInt(error.code);
  if (code != ErrorCode::kRgwCommandFailed &&
      code != ErrorCode::kRgwParseFailed) {
    code = ErrorCode::kRgwCommandFailed;
  }

  std::string message = error.message;
  if (!error.stderrText.empty()) {
    if (!message.empty()) {
      message += ": ";
    }
    message += error.stderrText;
  }
  return makeServiceError(code, message);
}

drogon::Task<void> UsageSyncService::recordSyncAudit(
    int64_t userId, const std::string &target, const std::string &result,
    const Json::Value &detail) {
  try {
    AuditLogRepository auditRepo(db_);
    co_await auditRepo.insert(userId, "usage_sync", target, result, detail);
  } catch (const std::exception &e) {
    LOG_WARN << "write usage sync audit failed: " << e.what();
  }
  co_return;
}

drogon::Task<std::optional<UsageSyncResult>>
UsageSyncService::syncDailyUsageForUser(int64_t userId,
                                        const std::string &statDate,
                                        ServiceError *error) {
  try {
    TenantBindingRepository bindingRepository(db_);
    CredentialRepository credentialRepository(db_);

    auto binding = co_await bindingRepository.findByUserId(userId);
    if (!binding.has_value()) {
      if (error) {
        *error = makeServiceError(ErrorCode::kCredentialNotFound);
      }
      co_return std::nullopt;
    }

    auto activeCredential =
        co_await credentialRepository.findActiveByBindingId(binding->id);
    if (!activeCredential.has_value()) {
      if (error) {
        *error = makeServiceError(ErrorCode::kCredentialNotFound);
      }
      co_return std::nullopt;
    }

    RgwCommandError rgwError;
    auto userStats =
        co_await rgw_.getUserStatsAsync(binding->rgwUserCompound, &rgwError);
    if (!userStats.has_value()) {
      if (error) {
        *error = buildRgwServiceError(rgwError);
      }

      Json::Value detail;
      detail["stat_date"] = statDate;
      detail["phase"] = "user_stats";
      detail["reason"] =
          error ? error->message : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordSyncAudit(userId, binding->rgwUserCompound, "failed", detail);
      co_return std::nullopt;
    }

    auto usageSummary = co_await rgw_.getUsageSummaryAsync(
        binding->rgwUserCompound, statDate, statDate, &rgwError);
    if (!usageSummary.has_value()) {
      if (error) {
        *error = buildRgwServiceError(rgwError);
      }

      Json::Value detail;
      detail["stat_date"] = statDate;
      detail["phase"] = "usage_show";
      detail["reason"] =
          error ? error->message : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordSyncAudit(userId, binding->rgwUserCompound, "failed", detail);
      co_return std::nullopt;
    }

    UsageDailyRepository usageRepository(db_);
    // 容量和流量来自两条不同 RGW 命令：user stats 负责容量快照，usage show
    // 负责指定日期的请求数和流量汇总。
    co_await usageRepository.upsertDailyUsage(
        binding->rgwUserCompound, statDate, usageSummary->bytesIn,
        usageSummary->bytesOut, usageSummary->ops, userStats->totalBytes);

    UsageSyncResult result;
    result.rgwUser = binding->rgwUserCompound;
    result.statDate = statDate;
    result.totalBytes = userStats->totalBytes;
    result.ops = usageSummary->ops;
    result.bytesIn = usageSummary->bytesIn;
    result.bytesOut = usageSummary->bytesOut;

    Json::Value detail;
    detail["stat_date"] = statDate;
    detail["total_bytes"] = static_cast<Json::Int64>(result.totalBytes);
    detail["ops"] = static_cast<Json::Int64>(result.ops);
    detail["bytes_in"] = static_cast<Json::Int64>(result.bytesIn);
    detail["bytes_out"] = static_cast<Json::Int64>(result.bytesOut);
    co_await recordSyncAudit(userId, binding->rgwUserCompound, "success", detail);
    co_return result;
  } catch (const std::exception &e) {
    if (error) {
      *error = makeServiceError(ErrorCode::kDbError);
    }
    LOG_ERROR << "sync usage failed for user_id=" << userId << ": " << e.what();
    co_return std::nullopt;
  }
}

drogon::Task<UsageBatchSyncResult>
UsageSyncService::syncDailyUsageForAllReadyUsers(const std::string &statDate) {
  UsageBatchSyncResult summary;
  summary.statDate = statDate;

  try {
    auto rows = co_await db_->execSqlCoro(
        "SELECT b.user_id "
        "FROM rgw_tenant_bindings b "
        "JOIN rgw_credentials c ON c.binding_id = b.id "
        "WHERE b.status = 1 AND c.is_active = 1 "
        "ORDER BY b.user_id ASC");

    std::unordered_set<int64_t> userIds;
    userIds.reserve(rows.size());
    for (const auto &row : rows) {
      userIds.insert(row["user_id"].as<int64_t>());
    }

    summary.totalUsers = static_cast<int>(userIds.size());
    for (const auto userId : userIds) {
      ServiceError error = makeServiceError(ErrorCode::kInternalError);
      auto item = co_await syncDailyUsageForUser(userId, statDate, &error);
      if (item.has_value()) {
        ++summary.successUsers;
      } else {
        ++summary.failedUsers;
        LOG_WARN << "auto usage sync failed for user_id=" << userId
                 << ", date=" << statDate << ", reason=" << error.message;
      }
    }
  } catch (const std::exception &e) {
    LOG_ERROR << "auto usage sync batch failed for date=" << statDate
              << ": " << e.what();
    summary.failedUsers = summary.totalUsers;
  }

  co_return summary;
}

} // namespace cloud

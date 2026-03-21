#pragma once

#include "adapters/RgwAdminAdapter.h"
#include "common/ErrorCode.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>

namespace cloud {

struct UsageSyncResult {
  std::string rgwUser;
  std::string statDate;
  int64_t totalBytes = 0;
  int64_t ops = 0;
  int64_t bytesIn = 0;
  int64_t bytesOut = 0;
};

/**
 * @brief 从 RGW 拉取 usage/user stats，并落库到 `usage_daily`。
 */
class UsageSyncService {
public:
  UsageSyncService(drogon::orm::DbClientPtr db, RgwAdminAdapter rgw)
      : db_(std::move(db)), rgw_(std::move(rgw)) {}

  /**
   * @brief 同步指定用户某一天的 usage 汇总。
   * @param userId 平台用户 ID
   * @param statDate 统计日期，格式 YYYY-MM-DD
   */
  drogon::Task<std::optional<UsageSyncResult>> syncDailyUsageForUser(
      int64_t userId, const std::string &statDate, ServiceError *error);

private:
  ServiceError buildRgwServiceError(const RgwCommandError &error) const;
  drogon::Task<void> recordSyncAudit(int64_t userId, const std::string &target,
                                     const std::string &result,
                                     const Json::Value &detail);

  drogon::orm::DbClientPtr db_;
  RgwAdminAdapter rgw_;
};

} // namespace cloud

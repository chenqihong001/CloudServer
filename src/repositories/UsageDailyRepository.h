#pragma once

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <string>

namespace cloud {

/**
 * @brief `usage_daily` 表访问层。
 *
 * MVP 目前先维护“按用户、按天”的汇总数据，便于首页概览和后续图表直接读取。
 */
class UsageDailyRepository {
public:
  explicit UsageDailyRepository(drogon::orm::DbClientPtr db)
      : db_(std::move(db)) {}

  /**
   * @brief 按用户和日期写入 usage 汇总；若当天已存在则更新。
   */
  drogon::Task<void> upsertDailyUsage(const std::string &rgwUserCompound,
                                      const std::string &statDate,
                                      int64_t bytesIn, int64_t bytesOut,
                                      int64_t ops, int64_t totalBytes);

private:
  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

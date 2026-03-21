#include "repositories/UsageDailyRepository.h"

namespace cloud {

drogon::Task<void> UsageDailyRepository::upsertDailyUsage(
    const std::string &rgwUserCompound, const std::string &statDate,
    int64_t bytesIn, int64_t bytesOut, int64_t ops, int64_t totalBytes) {
  co_await db_->execSqlCoro(
      "INSERT INTO usage_daily(rgw_user_compound, stat_date, bytes_in, "
      "bytes_out, ops, total_bytes) "
      "VALUES(?, ?, ?, ?, ?, ?) "
      "ON DUPLICATE KEY UPDATE bytes_in = VALUES(bytes_in), "
      "bytes_out = VALUES(bytes_out), ops = VALUES(ops), "
      "total_bytes = VALUES(total_bytes)",
      rgwUserCompound, statDate, bytesIn, bytesOut, ops, totalBytes);
  co_return;
}

} // namespace cloud

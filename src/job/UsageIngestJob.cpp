#include "job/UsageIngestJob.h"

#include <drogon/utils/Utilities.h>

namespace cloud {

// 任务执行流程
// 1.尝试获取锁（分布式锁优先）
// 2.如果获取失败，返回409 Conflict错误
// 3.执行使用量数据摄取
// 4.释放锁
// 5.返回执行结果

drogon::Task<bool> UsageIngestJob::acquireLock() {
  if (lockRepository_.available()) {
    lockValue_ = drogon::utils::getUuid();
    auto result = co_await lockRepository_.tryAcquire(kLockKey, lockValue_, kLockTtlSeconds);
    if (result.ok()) {
      co_return result.data.value_or(false);
    }
  }

  bool expected = false;
  co_return localLocked_.compare_exchange_strong(expected, true);
}

drogon::Task<> UsageIngestJob::releaseLock() {
  if (lockRepository_.available() && !lockValue_.empty()) {
    co_await lockRepository_.releaseIfMatch(kLockKey, lockValue_);
    lockValue_.clear();
  } else {
    localLocked_.store(false);
  }
  co_return;
}

drogon::Task<ApiResult<EmptyData>> UsageIngestJob::run(const std::string &startDate, const std::string &endDate) {
  if (!(co_await acquireLock())) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kConflict, "usage ingest job already running"));
  }

  auto result = co_await usageIngestService_.ingestAllProvisioned(startDate, endDate);
  co_await releaseLock();
  if (!result.ok()) {
    co_return result;
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

} // namespace cloud

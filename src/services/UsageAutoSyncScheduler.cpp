#include "services/UsageAutoSyncScheduler.h"

#include "adapters/RgwAdminAdapter.h"
#include "common/AppConfig.h"
#include "services/UsageSyncService.h"

#include <atomic>
#include <ctime>
#include <drogon/drogon.h>
#include <drogon/utils/coroutine.h>
#include <iomanip>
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

} // namespace

void registerUsageAutoSyncScheduler() {
  if (!isUsageAutoSyncEnabled()) {
    LOG_INFO << "usage auto sync scheduler disabled";
    return;
  }

  static std::atomic_bool running{false};
  const int intervalSec = getUsageAutoSyncIntervalSec();
  auto runOneRound = []() {
    bool expected = false;
    if (!running.compare_exchange_strong(expected, true)) {
      LOG_WARN << "usage auto sync skipped: previous round still running";
      return;
    }

    drogon::async_run([]() -> drogon::Task<> {
      auto resetRunning = []() { running.store(false); };
      const auto statDate = currentDateString();
      try {
        UsageSyncService service(drogon::app().getDbClient("default"),
                                 RgwAdminAdapter("radosgw-admin"));
        auto summary = co_await service.syncDailyUsageForAllReadyUsers(statDate);
        LOG_INFO << "usage auto sync finished, date=" << summary.statDate
                 << ", total=" << summary.totalUsers
                 << ", success=" << summary.successUsers
                 << ", failed=" << summary.failedUsers;
      } catch (const std::exception &e) {
        LOG_ERROR << "usage auto sync round crashed: " << e.what();
      } catch (...) {
        LOG_ERROR << "usage auto sync round crashed with unknown error";
      }
      resetRunning();
      co_return;
    });
  };

  // 启动后先跑一次，减少“启动后需要等一个周期才有数据”的等待时间。
  drogon::app().getLoop()->runAfter(3.0, runOneRound);
  drogon::app().getLoop()->runEvery(static_cast<double>(intervalSec), runOneRound);
  LOG_INFO << "usage auto sync scheduler started, interval_sec=" << intervalSec;
}

} // namespace cloud

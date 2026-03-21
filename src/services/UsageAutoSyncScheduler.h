#pragma once

namespace cloud {

/**
 * @brief 注册 usage 自动采集定时任务。
 *
 * 任务会周期性调用 `UsageSyncService::syncDailyUsageForAllReadyUsers`，
 * 用于把 RGW usage 持续落库到 `usage_daily`。
 */
void registerUsageAutoSyncScheduler();

} // namespace cloud

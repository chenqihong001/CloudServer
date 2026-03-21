#include "services/HealthService.h"

#include <exception>
#include <trantor/utils/Logger.h>

namespace cloud {

drogon::Task<HealthCheckResult> HealthService::check() {
  HealthCheckResult result;
  HealthStatus status;

  try {
    // 数据库是后端核心依赖，先做连通性探活。
    co_await db_->execSqlCoro("SELECT 1");
    status.dbReady = true;
  } catch (const std::exception &e) {
    status.dbReady = false;
    LOG_ERROR << "health check(db) failed: " << e.what();
  }

  try {
    if (redis_) {
      const auto pong = co_await redis_->execCommandCoro("PING");
      status.redisReady = (!pong.isNil() && pong.asString() == "PONG");
    } else {
      status.redisReady = false;
      LOG_WARN << "health check(redis) skipped: redis client not configured";
    }
  } catch (const std::exception &e) {
    status.redisReady = false;
    LOG_ERROR << "health check(redis) failed: " << e.what();
  }

  try {
    RgwCommandError rgwError;
    status.rgwReady = co_await rgw_.healthCheckAsync(&rgwError);
    if (!status.rgwReady) {
      LOG_ERROR << "health check(rgw) failed: " << rgwError.message
                << ", detail=" << rgwError.stderrText;
    }
  } catch (const std::exception &e) {
    status.rgwReady = false;
    LOG_ERROR << "health check(rgw) failed with exception: " << e.what();
  }

  result.data = status;
  co_return result;
}

} // namespace cloud

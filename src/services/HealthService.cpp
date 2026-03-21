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

  if (!status.rgwReady) {
    status.rgwDataPlaneReady = false;
  } else {
    try {
      auto rows = co_await db_->execSqlCoro(
          "SELECT b.rgw_user_compound "
          "FROM rgw_tenant_bindings b "
          "JOIN rgw_credentials c ON c.binding_id = b.id "
          "WHERE b.status = 1 AND c.is_active = 1 "
          "ORDER BY b.id DESC LIMIT 1");

      if (rows.empty()) {
        // 尚无已开通用户时，不强制判定数据面异常，避免健康检查长期红色。
        status.rgwDataPlaneReady = true;
      } else {
        RgwCommandError rgwError;
        const auto sampleRgwUser = rows[0]["rgw_user_compound"].as<std::string>();
        auto buckets = co_await rgw_.listBucketsAsync(sampleRgwUser, &rgwError);
        status.rgwDataPlaneReady = buckets.has_value();
        if (!status.rgwDataPlaneReady) {
          LOG_ERROR << "health check(rgw data plane) failed: " << rgwError.message
                    << ", detail=" << rgwError.stderrText;
        }
      }
    } catch (const std::exception &e) {
      status.rgwDataPlaneReady = false;
      LOG_ERROR << "health check(rgw data plane) exception: " << e.what();
    }
  }

  result.data = status;
  co_return result;
}

} // namespace cloud

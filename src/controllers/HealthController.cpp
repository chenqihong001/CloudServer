#include "controllers/HealthController.h"

#include "common/ApiResponse.h"
#include "services/HealthService.h"

#include <drogon/drogon.h>
#include <trantor/utils/Date.h>
#include <trantor/utils/Logger.h>

namespace cloud {

drogon::Task<> HealthController::status(
    drogon::HttpRequestPtr,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    HealthService healthService(drogon::app().getDbClient("default"),
                                drogon::app().getRedisClient("default"),
                                RgwAdminAdapter("radosgw-admin"));
    auto healthResult = co_await healthService.check();
    if (!healthResult.ok()) {
      cb(makeErr(
          healthResult.error.value_or(makeServiceError(ErrorCode::kInternalError))));
      co_return;
    }

    const bool allReady = healthResult.data->allReady();
    Json::Value data;
    data["service"] = "cloudoss";
    data["status"] = allReady ? "ok" : "degraded";
    data["components"]["db"] = healthResult.data->dbReady;
    data["components"]["redis"] = healthResult.data->redisReady;
    data["components"]["rgw"] = healthResult.data->rgwReady;
    data["components"]["rgw_data_plane"] = healthResult.data->rgwDataPlaneReady;
    data["checked_at"] = trantor::Date::now().toFormattedStringLocal(false);
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "health controller failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

} // namespace cloud

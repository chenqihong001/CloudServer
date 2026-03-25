#pragma once

#include "service/UsageQueryService.h"

#include <drogon/HttpController.h>
#include <drogon/drogon.h>

#include <functional>

namespace cloud {

class StatsController : public drogon::HttpController<StatsController> {
public:
  StatsController();

  METHOD_LIST_BEGIN
  ADD_METHOD_TO(StatsController::getOverview, "/api/v1/stats/overview", drogon::Get, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(StatsController::getTimeline, "/api/v1/stats/timeline", drogon::Get, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(StatsController::getBucketHourly, "/api/v1/stats/bucket-hourly", drogon::Get, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(StatsController::getErrorBreakdown, "/api/v1/stats/errors", drogon::Get, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(StatsController::getCapacityOverview, "/api/v1/stats/capacity", drogon::Get, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(StatsController::getTopBuckets, "/api/v1/stats/top-buckets", drogon::Get, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(StatsController::exportUsageCsv, "/api/v1/stats/export", drogon::Get, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  METHOD_LIST_END

  drogon::Task<> getOverview(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> getTimeline(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> getBucketHourly(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> getErrorBreakdown(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> getCapacityOverview(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> getTopBuckets(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> exportUsageCsv(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);

private:
  static std::string getStartHour(const drogon::HttpRequestPtr &req);
  static std::string getEndHour(const drogon::HttpRequestPtr &req);

  UsageQueryService usageQueryService_;
};

} // namespace cloud

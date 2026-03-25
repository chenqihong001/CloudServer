#include "controller/StatsController.h"

#include "common/AuthContextUtils.h"
#include "common/HttpResponseUtils.h"

namespace cloud {

StatsController::StatsController() : usageQueryService_(drogon::app().getDbClient("default")) {}

std::string StatsController::getStartHour(const drogon::HttpRequestPtr &req) {
  const auto value = req->getParameter("start_hour");
  return value.empty() ? "1970-01-01 00:00:00" : value;
}

std::string StatsController::getEndHour(const drogon::HttpRequestPtr &req) {
  const auto value = req->getParameter("end_hour");
  return value.empty() ? "2999-12-31 23:00:00" : value;
}

drogon::Task<> StatsController::getOverview(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto result = co_await usageQueryService_.getOverview(*userId, getStartHour(req), getEndHour(req));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> StatsController::getTimeline(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto result = co_await usageQueryService_.getTimeline(*userId, getStartHour(req), getEndHour(req), req->getParameter("bucket"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> StatsController::getBucketHourly(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto result = co_await usageQueryService_.getBucketHourly(*userId, getStartHour(req), getEndHour(req));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> StatsController::getErrorBreakdown(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto result = co_await usageQueryService_.getErrorBreakdown(*userId, getStartHour(req), getEndHour(req));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> StatsController::getCapacityOverview(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto result = co_await usageQueryService_.getCapacityOverview(*userId);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> StatsController::getTopBuckets(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  int limit = 10;
  const auto limitRaw = req->getParameter("limit");
  if (!limitRaw.empty()) {
    try {
      limit = std::stoi(limitRaw);
    } catch (...) {
      limit = 10;
    }
  }

  auto result = co_await usageQueryService_.getTopBuckets(*userId, getStartHour(req), getEndHour(req), limit);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> StatsController::exportUsageCsv(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto result = co_await usageQueryService_.exportUsageCsv(*userId, getStartHour(req), getEndHour(req));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

} // namespace cloud

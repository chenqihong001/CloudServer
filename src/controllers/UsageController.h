#pragma once

#include <drogon/HttpController.h>

namespace cloud {

/**
 * @brief 使用量相关接口。
 */
class UsageController : public drogon::HttpController<UsageController> {
public:
  METHOD_LIST_BEGIN
  ADD_METHOD_TO(UsageController::overview, "/api/v1/usage/overview", drogon::Get,
                "cloud::JwtAuthFilter");
  ADD_METHOD_TO(UsageController::trend, "/api/v1/usage/trend", drogon::Get,
                "cloud::JwtAuthFilter");
  ADD_METHOD_TO(UsageController::sync, "/api/v1/usage/sync", drogon::Post,
                "cloud::JwtAuthFilter");
  METHOD_LIST_END

  /**
   * @brief 获取当前用户的容量/请求/流量总览。
   */
  drogon::Task<> overview(drogon::HttpRequestPtr req,
                          std::function<void(const drogon::HttpResponsePtr &)> cb);

  /**
   * @brief 获取近 N 天按日统计趋势（用于图表）。
   *
   * 请求参数：
   * 1. `days`（可选）：默认 7，范围 1-90
   * 2. `granularity`（可选）：`day` / `week` / `month`，默认 `day`
   */
  drogon::Task<> trend(drogon::HttpRequestPtr req,
                       std::function<void(const drogon::HttpResponsePtr &)> cb);

  /**
   * @brief 从 RGW 同步指定日期的统计数据到 `usage_daily`。
   *
   * 请求体可选：
   * {
   *   "stat_date": "2026-03-21"
   * }
   */
  drogon::Task<> sync(drogon::HttpRequestPtr req,
                      std::function<void(const drogon::HttpResponsePtr &)> cb);
};

} // namespace cloud

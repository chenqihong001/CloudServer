#pragma once

#include <drogon/HttpController.h>

namespace cloud {

/**
 * @brief 服务健康检查接口。
 */
class HealthController : public drogon::HttpController<HealthController> {
public:
  METHOD_LIST_BEGIN
  ADD_METHOD_TO(HealthController::status, "/api/v1/health", drogon::Get);
  METHOD_LIST_END

  /**
   * @brief 返回当前服务探活结果。
   *
   * 当前检查：
   * 1. MySQL 连通性
   * 2. Redis 连通性
   * 3. RGW 管理命令可用性
   * 4. RGW 数据面读取探活（基于样本 tenant-user 列桶）
   */
  drogon::Task<> status(drogon::HttpRequestPtr req,
                        std::function<void(const drogon::HttpResponsePtr &)> cb);
};

} // namespace cloud

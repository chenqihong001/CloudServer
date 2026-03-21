#pragma once

#include "adapters/RgwAdminAdapter.h"
#include "common/ErrorCode.h"

#include <drogon/nosql/RedisClient.h>
#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <optional>

namespace cloud {

/**
 * @brief 依赖组件健康状态。
 */
struct HealthStatus {
  bool dbReady = false;
  bool redisReady = false;
  bool rgwReady = false;
  bool rgwDataPlaneReady = false;

  /**
   * @brief 判断当前三个组件是否全部健康。
   */
  bool allReady() const {
    return dbReady && redisReady && rgwReady && rgwDataPlaneReady;
  }
};

/**
 * @brief 健康检查返回模型。
 */
struct HealthCheckResult {
  std::optional<HealthStatus> data;
  std::optional<ServiceError> error;

  bool ok() const { return data.has_value(); }
};

/**
 * @brief 服务依赖健康检查业务。
 */
class HealthService {
public:
  HealthService(drogon::orm::DbClientPtr db, drogon::nosql::RedisClientPtr redis,
                RgwAdminAdapter rgw)
      : db_(std::move(db)), redis_(std::move(redis)), rgw_(std::move(rgw)) {}

  /**
   * @brief 执行数据库、Redis、RGW 三组件探活。
   */
  drogon::Task<HealthCheckResult> check();

private:
  drogon::orm::DbClientPtr db_;
  drogon::nosql::RedisClientPtr redis_;
  RgwAdminAdapter rgw_;
};

} // namespace cloud

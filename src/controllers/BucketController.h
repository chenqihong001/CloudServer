#pragma once

#include <drogon/HttpController.h>

namespace cloud {

/**
 * @brief 桶和对象展示接口。
 */
class BucketController : public drogon::HttpController<BucketController> {
public:
  METHOD_LIST_BEGIN
  ADD_METHOD_TO(BucketController::listBuckets, "/api/v1/buckets", drogon::Get,
                "cloud::JwtAuthFilter");
  ADD_METHOD_TO(BucketController::listObjects, "/api/v1/objects", drogon::Get,
                "cloud::JwtAuthFilter");
  METHOD_LIST_END

  /**
   * @brief 列出当前登录用户对应 tenant 下的桶列表。
   */
  drogon::Task<> listBuckets(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);

  /**
   * @brief 列出指定桶中的对象列表。
   *
   * 请求参数：
   * 1. `bucket`（必填）：桶名
   * 2. `max_keys`（可选）：最大返回条数，默认 100，范围 1-1000
   * 3. `marker`（可选）：分页游标
   */
  drogon::Task<> listObjects(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);
};

} // namespace cloud

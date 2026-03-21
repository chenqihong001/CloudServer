#pragma once

#include "adapters/RgwAdminAdapter.h"
#include "common/ErrorCode.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cloud {

struct BucketSummary {
  std::string name;
  std::string tenant;
};

struct ObjectSummary {
  std::string key;
  int64_t size = 0;
  std::string mtime;
  std::string etag;
};

struct BucketListResult {
  std::vector<BucketSummary> buckets;
};

struct ObjectListResult {
  std::string bucket;
  std::vector<ObjectSummary> objects;
  bool truncated = false;
  std::string nextMarker;
};

/**
 * @brief 桶和对象展示相关业务服务。
 */
class BucketService {
public:
  BucketService(drogon::orm::DbClientPtr db, RgwAdminAdapter rgw)
      : db_(std::move(db)), rgw_(std::move(rgw)) {}

  /**
   * @brief 列出当前登录用户可见的桶列表。
   */
  drogon::Task<std::optional<BucketListResult>> listBucketsForUser(
      int64_t userId, ServiceError *error);

  /**
   * @brief 列出某个桶中的对象列表。
   * @param bucketName 桶名
   * @param maxEntries 最大返回条数
   * @param marker 分页游标
   */
  drogon::Task<std::optional<ObjectListResult>> listObjectsForUser(
      int64_t userId, const std::string &bucketName, int maxEntries,
      const std::string &marker, ServiceError *error);

private:
  ServiceError buildRgwServiceError(const RgwCommandError &error) const;
  drogon::Task<void> recordAudit(int64_t userId, const std::string &action,
                                 const std::string &target,
                                 const std::string &result,
                                 const Json::Value &detail);

  drogon::Task<std::optional<std::string>> loadReadyRgwUser(
      int64_t userId, ServiceError *error);

  drogon::orm::DbClientPtr db_;
  RgwAdminAdapter rgw_;
};

} // namespace cloud

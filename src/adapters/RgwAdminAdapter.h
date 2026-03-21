#pragma once
#include <drogon/utils/coroutine.h>
#include <json/json.h>
#include <json/value.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <trantor/utils/ConcurrentTaskQueue.h>

namespace cloud {

struct RgwKeyPair {
  std::string accessKey;
  std::string secretKey;
};

struct RgwUserStats {
  int64_t totalBytes = 0;
  int64_t totalObjects = 0;
};

struct RgwUsageSummary {
  int64_t ops = 0;
  int64_t successfulOps = 0;
  int64_t bytesIn = 0;
  int64_t bytesOut = 0;
};

struct RgwBucketInfo {
  std::string name;
  std::string tenant;
};

struct RgwObjectInfo {
  std::string key;
  int64_t size = 0;
  std::string mtime;
  std::string etag;
};

struct RgwObjectListPage {
  std::vector<RgwObjectInfo> objects;
  bool truncated = false;
  std::string nextMarker;
};

struct RgwCommandError {
  int code = 0;
  std::string message;
  std::string stderrText;
};

struct CmdResult {
  int exitCode = -1;
  std::string stdoutText;
  std::string stderrText;
};

class RgwAdminAdapter {
public:
  explicit RgwAdminAdapter(std::string bin = "radosgw-admin");

  /**
   * @brief 探测 RGW 管理命令是否可用。
   *
   * 该接口用于 `health` 组件探活，不依赖具体业务用户。
   */
  drogon::Task<bool> healthCheckAsync(RgwCommandError *err) const;

  /**
   * @brief 创建 RGW tenant-user，并由 RGW 自动生成一组 S3 AK/SK。
   */
  drogon::Task<std::optional<RgwKeyPair>> createUserWithGeneratedKeyAsync(
      const std::string &tenant, const std::string &uid,
      const std::string &displayName, RgwCommandError *err) const;

  /**
   * @brief 检查某个 RGW tenant-user 是否已经存在。
   */
  drogon::Task<bool> userExistsAsync(const std::string &tenant,
                                     const std::string &uid,
                                     RgwCommandError *err) const;

  /**
   * @brief 为已经存在的 RGW 用户新增一组 S3 AK/SK。
   */
  drogon::Task<std::optional<RgwKeyPair>> createS3KeyAsync(
      const std::string &tenant, const std::string &uid,
      RgwCommandError *err) const;

  /**
   * @brief 删除指定 AK 的 S3 key。
   * @param tenant RGW tenant
   * @param uid RGW uid
   * @param accessKey 需要删除的 AK
   */
  drogon::Task<bool> removeS3KeyAsync(const std::string &tenant,
                                      const std::string &uid,
                                      const std::string &accessKey,
                                      RgwCommandError *err) const;

  /**
   * @brief 读取 RGW 用户当前聚合后的容量统计。
   * @param rgwUserCompound 完整 RGW 用户名，格式为 <tenant>$<uid>
   */
  drogon::Task<std::optional<RgwUserStats>> getUserStatsAsync(
      const std::string &rgwUserCompound, RgwCommandError *err) const;

  /**
   * @brief 读取指定日期范围内的 RGW usage 汇总。
   * @param rgwUserCompound 完整 RGW 用户名，格式为 <tenant>$<uid>
   * @param startDate 起始日期，格式 YYYY-MM-DD
   * @param endDate 结束日期，格式 YYYY-MM-DD
   */
  drogon::Task<std::optional<RgwUsageSummary>> getUsageSummaryAsync(
      const std::string &rgwUserCompound, const std::string &startDate,
      const std::string &endDate, RgwCommandError *err) const;

  /**
   * @brief 列出当前 RGW 用户名下的存储桶。
   * @param rgwUserCompound 完整 RGW 用户名，格式为 <tenant>$<uid>
   */
  drogon::Task<std::optional<std::vector<RgwBucketInfo>>> listBucketsAsync(
      const std::string &rgwUserCompound, RgwCommandError *err) const;

  /**
   * @brief 列出某个桶中的对象列表。
   * @param bucketName 桶名
   * @param rgwUserCompound 完整 RGW 用户名，格式为 <tenant>$<uid>
   * @param maxEntries 最大返回条数
   * @param marker 分页游标
   */
  drogon::Task<std::optional<RgwObjectListPage>> listBucketObjectsAsync(
      const std::string &bucketName, const std::string &rgwUserCompound,
      int maxEntries, const std::string &marker, RgwCommandError *err) const;

  /**
   * @brief 读取桶策略（Bucket Policy）JSON 文本。
   * @param bucketName 桶名
   * @param rgwUserCompound 完整 RGW 用户名，格式为 <tenant>$<uid>
   */
  drogon::Task<std::optional<std::string>> getBucketPolicyAsync(
      const std::string &bucketName, const std::string &rgwUserCompound,
      RgwCommandError *err) const;

  /**
   * @brief 写入桶策略（Bucket Policy）JSON 文本。
   * @param bucketName 桶名
   * @param rgwUserCompound 完整 RGW 用户名，格式为 <tenant>$<uid>
   * @param policyJson 完整策略 JSON 字符串
   */
  drogon::Task<bool> putBucketPolicyAsync(const std::string &bucketName,
                                          const std::string &rgwUserCompound,
                                          const std::string &policyJson,
                                          RgwCommandError *err) const;

private:
  CmdResult execBlocking(const std::string &args) const;
  drogon::Task<CmdResult> execAsync(std::string args) const;
  static std::optional<Json::Value> parseJson(const std::string &s);
  static std::optional<RgwKeyPair> parseKeyPair(const Json::Value &json);
  static RgwUserStats parseUserStats(const Json::Value &json);
  static RgwUsageSummary parseUsageSummary(const Json::Value &json);
  static std::vector<RgwBucketInfo> parseBucketList(const Json::Value &json);
  static RgwObjectListPage parseObjectList(const Json::Value &json);
  static std::string shellQuote(const std::string &s);
  std::shared_ptr<trantor::ConcurrentTaskQueue> pool_;
  std::string bin_;
};

} // namespace cloud

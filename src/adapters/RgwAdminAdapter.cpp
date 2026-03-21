#include "RgwAdminAdapter.h"

#include "common/ErrorCode.h"
#include "common/RgwTaskPool.h"
#include "common/TaskQueueAwaiter.h"

#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sys/wait.h>
#include <unistd.h>

namespace cloud {

namespace {

int64_t readInt64Field(const Json::Value &json, const char *key,
                       int64_t fallback = 0) {
  if (!json.isObject() || !json.isMember(key)) {
    return fallback;
  }

  const auto &value = json[key];
  if (value.isInt64() || value.isUInt64() || value.isInt() || value.isUInt()) {
    return value.asInt64();
  }

  if (value.isString()) {
    try {
      return std::stoll(value.asString());
    } catch (...) {
      return fallback;
    }
  }

  return fallback;
}

std::string readStringField(const Json::Value &json, const char *key,
                            const std::string &fallback = {}) {
  if (!json.isObject() || !json.isMember(key)) {
    return fallback;
  }

  const auto &value = json[key];
  if (value.isString()) {
    return value.asString();
  }

  if (value.isInt64() || value.isUInt64() || value.isInt() || value.isUInt()) {
    return std::to_string(value.asInt64());
  }

  return fallback;
}

RgwBucketInfo parseBucketNameToken(const std::string &token) {
  RgwBucketInfo info;
  const auto slashPos = token.find('/');
  if (slashPos != std::string::npos) {
    info.tenant = token.substr(0, slashPos);
    info.name = token.substr(slashPos + 1);
    return info;
  }

  info.name = token;
  return info;
}

RgwObjectInfo parseObjectItem(const Json::Value &item) {
  RgwObjectInfo info;
  if (item.isString()) {
    info.key = item.asString();
    return info;
  }

  if (!item.isObject()) {
    return info;
  }

  info.key = readStringField(item, "name", readStringField(item, "key"));
  info.size = readInt64Field(item, "size", 0);
  info.mtime =
      readStringField(item, "mtime", readStringField(item, "last_modified"));
  info.etag = readStringField(item, "etag");
  return info;
}

std::string trimCopy(const std::string &value) {
  size_t start = 0;
  while (start < value.size() &&
         std::isspace(static_cast<unsigned char>(value[start]))) {
    ++start;
  }
  size_t end = value.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(value[end - 1]))) {
    --end;
  }
  return value.substr(start, end - start);
}

std::optional<std::string> writeTempPolicyFile(const std::string &policyJson) {
  std::string pathTemplate = "/tmp/cloudoss-policy-XXXXXX.json";
  std::vector<char> pathBuffer(pathTemplate.begin(), pathTemplate.end());
  pathBuffer.push_back('\0');

  int fd = mkstemps(pathBuffer.data(), 5);
  if (fd < 0) {
    return std::nullopt;
  }

  close(fd);
  std::ofstream out(pathBuffer.data(), std::ios::out | std::ios::trunc);
  if (!out.is_open()) {
    std::filesystem::remove(pathBuffer.data());
    return std::nullopt;
  }

  out << policyJson;
  out.close();
  return std::string(pathBuffer.data());
}

} // namespace

RgwAdminAdapter::RgwAdminAdapter(std::string bin)
    : pool_(RgwTaskPool::instance()), bin_(std::move(bin)) {}

drogon::Task<bool> RgwAdminAdapter::healthCheckAsync(RgwCommandError *err) const {
  auto result = co_await execAsync("user list --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw health check command failed";
      err->stderrText = result.stderrText;
    }
    co_return false;
  }

  auto json = parseJson(result.stdoutText);
  if (!json.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw health check result failed";
      err->stderrText = result.stdoutText;
    }
    co_return false;
  }

  if (err) {
    *err = {};
  }
  co_return true;
}

std::string RgwAdminAdapter::shellQuote(const std::string &s) {
  std::string out = "'";
  for (char c : s) {
    if (c == '\'') {
      out += "'\\''";
    } else {
      out.push_back(c);
    }
  }
  out += "'";
  return out;
}

CmdResult RgwAdminAdapter::execBlocking(const std::string &args) const {
  CmdResult out;
  const std::string cmd = bin_ + " " + args + " 2>&1";
  FILE *fp = popen(cmd.c_str(), "r");
  if (!fp) {
    out.exitCode = 127;
    out.stderrText = "popen failed";
    return out;
  }

  std::array<char, 4096> buf{};
  while (fgets(buf.data(), static_cast<int>(buf.size()), fp) != nullptr) {
    out.stdoutText.append(buf.data());
  }

  const int status = pclose(fp);
  if (WIFEXITED(status)) {
    out.exitCode = WEXITSTATUS(status);
  } else {
    out.exitCode = 128;
  }

  if (out.exitCode != 0) {
    out.stderrText = out.stdoutText;
  }
  return out;
}

drogon::Task<CmdResult> RgwAdminAdapter::execAsync(std::string args) const {
  auto result = co_await runOnTaskQueueCoro<CmdResult>(
      pool_,
      [this, args = std::move(args)]() mutable { return execBlocking(args); });
  co_return result;
}

std::optional<Json::Value> RgwAdminAdapter::parseJson(const std::string &s) {
  Json::CharReaderBuilder builder;
  JSONCPP_STRING errs;
  Json::Value root;
  std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
  if (!reader->parse(s.data(), s.data() + s.size(), &root, &errs)) {
    return std::nullopt;
  }
  return root;
}

std::optional<RgwKeyPair> RgwAdminAdapter::parseKeyPair(const Json::Value &json) {
  if (json.isMember("access_key") && json.isMember("secret_key")) {
    return RgwKeyPair{
        json["access_key"].asString(),
        json["secret_key"].asString(),
    };
  }

  if (json.isMember("keys") && json["keys"].isArray() && !json["keys"].empty()) {
    const auto &first = json["keys"][0];
    if (first.isMember("access_key") && first.isMember("secret_key")) {
      return RgwKeyPair{
          first["access_key"].asString(),
          first["secret_key"].asString(),
      };
    }
  }

  return std::nullopt;
}

RgwUserStats RgwAdminAdapter::parseUserStats(const Json::Value &json) {
  const auto &stats = json.isMember("stats") && json["stats"].isObject()
                          ? json["stats"]
                          : json;

  RgwUserStats result;
  // 不同 Ceph 版本字段可能略有差异，这里尽量兼容常见输出。
  result.totalBytes =
      readInt64Field(stats, "total_bytes",
                     readInt64Field(stats, "size_actual",
                                    readInt64Field(stats, "size", 0)));
  result.totalObjects = readInt64Field(stats, "total_entries", 0);
  return result;
}

RgwUsageSummary RgwAdminAdapter::parseUsageSummary(const Json::Value &json) {
  RgwUsageSummary result;
  if (!json.isObject() || !json.isMember("summary") ||
      !json["summary"].isArray()) {
    return result;
  }

  // usage show 可能按 bucket/category 维度分组，这里统一累加成控制台首页可用的总览值。
  for (const auto &summaryItem : json["summary"]) {
    if (!summaryItem.isObject() || !summaryItem.isMember("categories") ||
        !summaryItem["categories"].isArray()) {
      continue;
    }

    for (const auto &category : summaryItem["categories"]) {
      result.ops += readInt64Field(category, "ops", 0);
      result.successfulOps += readInt64Field(category, "successful_ops", 0);
      result.bytesIn += readInt64Field(category, "bytes_received", 0);
      result.bytesOut += readInt64Field(category, "bytes_sent", 0);
    }
  }

  return result;
}

std::vector<RgwBucketInfo> RgwAdminAdapter::parseBucketList(
    const Json::Value &json) {
  std::vector<RgwBucketInfo> buckets;
  const Json::Value *items = nullptr;

  if (json.isArray()) {
    items = &json;
  } else if (json.isObject() && json.isMember("buckets") &&
             json["buckets"].isArray()) {
    items = &json["buckets"];
  }

  if (!items) {
    return buckets;
  }

  for (const auto &item : *items) {
    if (item.isString()) {
      auto info = parseBucketNameToken(item.asString());
      if (!info.name.empty()) {
        buckets.push_back(std::move(info));
      }
      continue;
    }

    if (!item.isObject()) {
      continue;
    }

    RgwBucketInfo info;
    info.name = readStringField(item, "bucket", readStringField(item, "name"));
    info.tenant = readStringField(item, "tenant");
    if (info.name.empty()) {
      continue;
    }
    if (info.tenant.empty()) {
      auto parsed = parseBucketNameToken(info.name);
      info.name = parsed.name;
      info.tenant = parsed.tenant;
    }
    buckets.push_back(std::move(info));
  }

  return buckets;
}

RgwObjectListPage RgwAdminAdapter::parseObjectList(const Json::Value &json) {
  RgwObjectListPage result;
  const Json::Value *items = nullptr;

  if (json.isArray()) {
    items = &json;
  } else if (json.isObject() && json.isMember("entries") &&
             json["entries"].isArray()) {
    items = &json["entries"];
  }

  if (json.isObject()) {
    if (json.isMember("truncated")) {
      result.truncated = json["truncated"].asBool();
    } else if (json.isMember("is_truncated")) {
      result.truncated = json["is_truncated"].asBool();
    }

    result.nextMarker = readStringField(
        json, "next_marker", readStringField(json, "marker"));
  }

  if (!items) {
    return result;
  }

  for (const auto &item : *items) {
    auto objectInfo = parseObjectItem(item);
    if (!objectInfo.key.empty()) {
      result.objects.push_back(std::move(objectInfo));
    }
  }

  return result;
}

drogon::Task<bool> RgwAdminAdapter::userExistsAsync(const std::string &tenant,
                                                    const std::string &uid,
                                                    RgwCommandError *err) const {
  auto result = co_await execAsync("user info --tenant " + shellQuote(tenant) + " --uid " +
                                   shellQuote(uid) + " --format json");
  if (result.exitCode == 0) {
    co_return true;
  }

  if (result.stdoutText.find("no user info saved") != std::string::npos) {
    if (err) {
      *err = {};
    }
    co_return false;
  }

  if (err) {
    err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
    err->message = "rgw user info failed";
    err->stderrText = result.stderrText;
  }
  co_return false;
}

drogon::Task<std::optional<RgwKeyPair>>
RgwAdminAdapter::createUserWithGeneratedKeyAsync(const std::string &tenant,
                                                 const std::string &uid,
                                                 const std::string &displayName,
                                                 RgwCommandError *err) const {
  auto result = co_await execAsync("user create --tenant " + shellQuote(tenant) +
                                   " --uid " + shellQuote(uid) +
                                   " --display-name " + shellQuote(displayName) +
                                   " --generate-key=true --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw user create failed";
      err->stderrText = result.stderrText;
    }
    co_return std::nullopt;
  }

  auto json = parseJson(result.stdoutText);
  auto keyPair = json ? parseKeyPair(*json) : std::nullopt;
  if (!keyPair.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw user create result failed";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  co_return keyPair;
}

drogon::Task<std::optional<RgwKeyPair>>
RgwAdminAdapter::createS3KeyAsync(const std::string &tenant, const std::string &uid,
                                  RgwCommandError *err) const {
  auto result = co_await execAsync("key create --tenant " + shellQuote(tenant) + " --uid " +
                                   shellQuote(uid) +
                                   " --key-type s3 --gen-access-key --gen-secret --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw key create failed";
      err->stderrText = result.stderrText;
    }
    co_return std::nullopt;
  }

  auto json = parseJson(result.stdoutText);
  auto keyPair = json ? parseKeyPair(*json) : std::nullopt;
  if (!keyPair.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw key create result failed";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  co_return keyPair;
}

drogon::Task<bool> RgwAdminAdapter::removeS3KeyAsync(
    const std::string &tenant, const std::string &uid,
    const std::string &accessKey, RgwCommandError *err) const {
  auto result = co_await execAsync(
      "key rm --tenant " + shellQuote(tenant) + " --uid " + shellQuote(uid) +
      " --access-key " + shellQuote(accessKey) + " --key-type s3 --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw key remove failed";
      err->stderrText = result.stderrText;
    }
    co_return false;
  }

  if (err) {
    *err = {};
  }
  co_return true;
}

drogon::Task<std::optional<RgwUserStats>>
RgwAdminAdapter::getUserStatsAsync(const std::string &rgwUserCompound,
                                   RgwCommandError *err) const {
  auto result = co_await execAsync("user stats --uid " +
                                   shellQuote(rgwUserCompound) +
                                   " --sync-stats --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw user stats failed";
      err->stderrText = result.stderrText;
    }
    co_return std::nullopt;
  }

  auto json = parseJson(result.stdoutText);
  if (!json.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw user stats result failed";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  co_return parseUserStats(*json);
}

drogon::Task<std::optional<RgwUsageSummary>>
RgwAdminAdapter::getUsageSummaryAsync(const std::string &rgwUserCompound,
                                      const std::string &startDate,
                                      const std::string &endDate,
                                      RgwCommandError *err) const {
  auto result = co_await execAsync(
      "usage show --uid " + shellQuote(rgwUserCompound) + " --start-date " +
      shellQuote(startDate) + " --end-date " + shellQuote(endDate) +
      " --show-log-entries=false --show-log-sum=true --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw usage show failed";
      err->stderrText = result.stderrText;
    }
    co_return std::nullopt;
  }

  auto json = parseJson(result.stdoutText);
  if (!json.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw usage show result failed";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  co_return parseUsageSummary(*json);
}

drogon::Task<std::optional<std::vector<RgwBucketInfo>>>
RgwAdminAdapter::listBucketsAsync(const std::string &rgwUserCompound,
                                  RgwCommandError *err) const {
  auto result = co_await execAsync("bucket list --uid " +
                                   shellQuote(rgwUserCompound) +
                                   " --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw bucket list failed";
      err->stderrText = result.stderrText;
    }
    co_return std::nullopt;
  }

  auto json = parseJson(result.stdoutText);
  if (!json.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw bucket list result failed";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  co_return parseBucketList(*json);
}

drogon::Task<std::optional<RgwObjectListPage>>
RgwAdminAdapter::listBucketObjectsAsync(const std::string &bucketName,
                                        const std::string &rgwUserCompound,
                                        int maxEntries,
                                        const std::string &marker,
                                        RgwCommandError *err) const {
  std::string args = "bucket list --bucket " + shellQuote(bucketName) +
                     " --uid " + shellQuote(rgwUserCompound) +
                     " --max-entries " + std::to_string(maxEntries) +
                     " --format json";
  if (!marker.empty()) {
    args += " --marker " + shellQuote(marker);
  }

  auto result = co_await execAsync(std::move(args));
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw bucket object list failed";
      err->stderrText = result.stderrText;
    }
    co_return std::nullopt;
  }

  auto json = parseJson(result.stdoutText);
  if (!json.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw bucket object list result failed";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  co_return parseObjectList(*json);
}

drogon::Task<std::optional<std::string>>
RgwAdminAdapter::getBucketPolicyAsync(const std::string &bucketName,
                                      const std::string &rgwUserCompound,
                                      RgwCommandError *err) const {
  auto result = co_await execAsync("bucket policy --bucket " +
                                   shellQuote(bucketName) + " --uid " +
                                   shellQuote(rgwUserCompound) +
                                   " --format json");
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw bucket policy get failed";
      err->stderrText = result.stderrText;
    }
    co_return std::nullopt;
  }

  auto trimmed = trimCopy(result.stdoutText);
  if (trimmed.empty()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "empty bucket policy output";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  auto json = parseJson(trimmed);
  if (!json.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwParseFailed);
      err->message = "parse rgw bucket policy get result failed";
      err->stderrText = result.stdoutText;
    }
    co_return std::nullopt;
  }

  // 兼容两类输出：
  // 1) 直接输出 policy JSON 对象
  // 2) 包裹在 {"policy":"..."} 的字符串字段里
  if (json->isObject() && json->isMember("policy") && (*json)["policy"].isString()) {
    auto policyJson = trimCopy((*json)["policy"].asString());
    if (!policyJson.empty()) {
      co_return policyJson;
    }
  }

  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  co_return Json::writeString(builder, *json);
}

drogon::Task<bool> RgwAdminAdapter::putBucketPolicyAsync(
    const std::string &bucketName, const std::string &rgwUserCompound,
    const std::string &policyJson, RgwCommandError *err) const {
  auto tempFile = writeTempPolicyFile(policyJson);
  if (!tempFile.has_value()) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kInternalError);
      err->message = "write temp bucket policy file failed";
      err->stderrText = "";
    }
    co_return false;
  }

  auto result = co_await execAsync("bucket policy --bucket " +
                                   shellQuote(bucketName) + " --uid " +
                                   shellQuote(rgwUserCompound) + " --infile " +
                                   shellQuote(*tempFile) + " --format json");
  std::filesystem::remove(*tempFile);
  if (result.exitCode != 0) {
    if (err) {
      err->code = toErrorValue(ErrorCode::kRgwCommandFailed);
      err->message = "rgw bucket policy put failed";
      err->stderrText = result.stderrText;
    }
    co_return false;
  }

  co_return true;
}

} // namespace cloud

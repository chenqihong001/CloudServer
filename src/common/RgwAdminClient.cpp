#include "common/RgwAdminClient.h"

#include "common/CommandExecutor.h"

namespace cloud {

ApiResult<Json::Value> RgwAdminClient::runJson(const std::vector<std::string> &args) const {
  Json::Value root;
  std::string parseError;
  auto result = CommandExecutor::executeJson(args, &root, &parseError);
  if (result.exitCode == 0) {
    return ApiResult<Json::Value>::success(std::move(root));
  }

  if (result.exitCode == -2) {
    return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kRgwParseFailed, "parse rgw output failed: " + parseError));
  }

  return ApiResult<Json::Value>::failure(
      makeServiceError(ErrorCode::kRgwCommandFailed, "rgw command failed: " + CommandExecutor::redactSecrets(result.output)));
}

ApiResult<EmptyData> RgwAdminClient::runNoContent(const std::vector<std::string> &args) const {
  auto result = CommandExecutor::executeText(args);
  if (result.exitCode == 0) {
    return ApiResult<EmptyData>::success(EmptyData{});
  }
  return ApiResult<EmptyData>::failure(
      makeServiceError(ErrorCode::kRgwCommandFailed, "rgw command failed: " + CommandExecutor::redactSecrets(result.output)));
}

drogon::Task<ApiResult<Json::Value>> RgwAdminClient::createUser(const std::string &tenant, const std::string &uid, const std::string &displayName,
                                                                const std::string &email) {
  auto result = runJson(
      {"radosgw-admin", "user", "create", "--tenant", tenant, "--uid", uid, "--display-name", displayName, "--email", email, "--format", "json"});
  co_return result;
}

drogon::Task<ApiResult<Json::Value>> RgwAdminClient::getUserInfo(const std::string &rgwUserCompound) {
  auto result = runJson({"radosgw-admin", "user", "info", "--uid", rgwUserCompound, "--format", "json"});
  co_return result;
}

drogon::Task<ApiResult<Json::Value>> RgwAdminClient::createKey(const std::string &rgwUserCompound) {
  auto result = runJson({"radosgw-admin", "key", "create", "--uid", rgwUserCompound, "--format", "json"});
  co_return result;
}

drogon::Task<ApiResult<EmptyData>> RgwAdminClient::removeKey(const std::string &rgwUserCompound, const std::string &accessKey) {
  auto result = runNoContent({"radosgw-admin", "key", "rm", "--uid", rgwUserCompound, "--access-key", accessKey});
  co_return result;
}

drogon::Task<ApiResult<EmptyData>> RgwAdminClient::modifyUserState(const std::string &rgwUserCompound, bool suspended) {
  auto result = runNoContent({"radosgw-admin", "user", "modify", "--uid", rgwUserCompound, "--suspended", suspended ? "1" : "0"});
  co_return result;
}

drogon::Task<ApiResult<EmptyData>> RgwAdminClient::setUserQuota(const std::string &rgwUserCompound, int64_t maxBytes) {
  auto result = runNoContent({"radosgw-admin", "quota", "set", "--uid", rgwUserCompound, "--quota-scope", "user", "--max-size",
                              std::to_string(maxBytes), "--enabled", "true"});
  co_return result;
}

drogon::Task<ApiResult<Json::Value>> RgwAdminClient::getUsage(const std::string &rgwUserCompound, const std::string &startDate,
                                                              const std::string &endDate) {
  auto result = runJson({"radosgw-admin", "usage", "show", "--uid", rgwUserCompound, "--start-date", startDate, "--end-date", endDate,
                         "--show-log-entries=true", "--format", "json"});
  co_return result;
}

drogon::Task<ApiResult<Json::Value>> RgwAdminClient::getUserStats(const std::string &rgwUserCompound) {
  auto result = runJson({"radosgw-admin", "user", "stats", "--uid", rgwUserCompound, "--sync-stats", "--format", "json"});
  co_return result;
}

} // namespace cloud

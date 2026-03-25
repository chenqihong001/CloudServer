#include "service/AccessKeyService.h"

#include "common/TimeUtils.h"

namespace cloud {

namespace {

std::string jsonStringOrEmpty(const Json::Value &obj, const char *key) {
  if (!obj.isMember(key) || !obj[key].isString()) {
    return "";
  }
  return obj[key].asString();
}

} // namespace

ApiResult<Json::Value>
AccessKeyService::parseCreateKeyResult(const Json::Value &rgwResult) const {
  std::string accessKey;
  std::string secretKey;

  if (rgwResult.isMember("keys") && rgwResult["keys"].isArray() &&
      !rgwResult["keys"].empty()) {
    const auto &first = rgwResult["keys"][0];
    accessKey = jsonStringOrEmpty(first, "access_key");
    secretKey = jsonStringOrEmpty(first, "secret_key");
  }

  if (accessKey.empty() && rgwResult.isObject()) {
    accessKey = jsonStringOrEmpty(rgwResult, "access_key");
    secretKey = jsonStringOrEmpty(rgwResult, "secret_key");
  }

  if (accessKey.empty() || secretKey.empty()) {
    return ApiResult<Json::Value>::failure(makeServiceError(
        ErrorCode::kRgwParseFailed,
        "create key succeeded but response has no access_key/secret_key"));
  }

  Json::Value out;
  out["access_key"] = accessKey;
  out["secret_key"] = secretKey;
  return ApiResult<Json::Value>::success(std::move(out));
}

drogon::Task<ApiResult<Json::Value>> AccessKeyService::listKeys(int64_t userId) {
  auto list = co_await accessKeyRepository_.listByUser(userId);

  Json::Value data;
  data["items"] = Json::arrayValue;
  for (const auto &key : list) {
    Json::Value item;
    item["id"] = static_cast<Json::Int64>(key.id);
    item["access_key"] = key.accessKey;
    item["status"] = key.status;
    item["note"] = key.note;
    item["created_at"] = key.createdAt;
    item["last_used_at"] = key.lastUsedAt;
    data["items"].append(item);
  }
  data["total"] = static_cast<Json::Int64>(list.size());

  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<Json::Value>>
AccessKeyService::createKey(int64_t userId, const std::string &note) {
  auto mapping = co_await rgwAccountRepository_.findByUserId(userId);
  if (!mapping.has_value() || mapping->status != "active") {
    co_return ApiResult<Json::Value>::failure(
        makeServiceError(ErrorCode::kProvisionFailed,
                         "rgw account not provisioned"));
  }

  auto rgwResp = co_await rgwAdminClient_.createKey(mapping->rgwUserCompound);
  if (!rgwResp.ok()) {
    co_return ApiResult<Json::Value>::failure(
        rgwResp.error.value_or(makeServiceError(ErrorCode::kRgwCommandFailed,
                                                "create key failed")));
  }

  auto parseResp = parseCreateKeyResult(*rgwResp.data);
  if (!parseResp.ok()) {
    co_return parseResp;
  }

  AccessKeyEntity keyEntity;
  keyEntity.userId = userId;
  keyEntity.accessKey = (*parseResp.data)["access_key"].asString();
  keyEntity.status = "active";
  keyEntity.note = note;
  keyEntity.deleted = false;
  (void)co_await accessKeyRepository_.createKeyMeta(keyEntity);

  Json::Value data = *parseResp.data;
  data["note"] = note;
  data["created_at"] = nowDateTimeText();
  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<EmptyData>>
AccessKeyService::disableKey(int64_t userId, const std::string &accessKey) {
  if (accessKey.empty()) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kBadRequest, "access_key is required"));
  }

  auto found = co_await accessKeyRepository_.findByAccessKey(accessKey);
  if (!found.has_value() || found->deleted || found->userId != userId) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kNotFound, "access key not found"));
  }

  bool ok = co_await accessKeyRepository_.updateStatus(accessKey, "disabled");
  if (!ok) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kDbError, "update key status failed"));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<EmptyData>>
AccessKeyService::deleteKey(int64_t userId, const std::string &accessKey) {
  if (accessKey.empty()) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kBadRequest, "access_key is required"));
  }

  auto found = co_await accessKeyRepository_.findByAccessKey(accessKey);
  if (!found.has_value() || found->deleted || found->userId != userId) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kNotFound, "access key not found"));
  }

  auto mapping = co_await rgwAccountRepository_.findByUserId(userId);
  if (mapping.has_value() && mapping->status == "active") {
    auto removeResp =
        co_await rgwAdminClient_.removeKey(mapping->rgwUserCompound, accessKey);
    if (!removeResp.ok()) {
      co_return ApiResult<EmptyData>::failure(
          removeResp.error.value_or(makeServiceError(ErrorCode::kRgwCommandFailed,
                                                     "remove key failed")));
    }
  }

  bool ok = co_await accessKeyRepository_.markDeleted(accessKey);
  if (!ok) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kDbError, "delete key meta failed"));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<Json::Value>>
AccessKeyService::rotateKey(int64_t userId,
                            const std::string &oldAccessKey,
                            const std::string &note) {
  auto deleteResp = co_await deleteKey(userId, oldAccessKey);
  if (!deleteResp.ok()) {
    co_return ApiResult<Json::Value>::failure(*deleteResp.error);
  }

  auto createResp = co_await createKey(userId, note);
  if (!createResp.ok()) {
    co_return createResp;
  }

  Json::Value data = *createResp.data;
  data["rotated_from"] = oldAccessKey;
  co_return ApiResult<Json::Value>::success(std::move(data));
}

} // namespace cloud


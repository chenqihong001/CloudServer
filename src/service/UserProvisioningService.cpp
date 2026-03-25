#include "service/UserProvisioningService.h"

#include "common/TimeUtils.h"

#include <algorithm>
#include <cctype>

namespace cloud {

bool UserProvisioningService::extractFirstKeyPair(const Json::Value &json,
                                                  std::string *accessKey,
                                                  std::string *secretKey) {
  if (accessKey == nullptr || secretKey == nullptr) {
    return false;
  }

  *accessKey = "";
  *secretKey = "";

  if (json.isMember("keys") && json["keys"].isArray() && !json["keys"].empty()) {
    const auto &keyNode = json["keys"][0];
    if (keyNode.isMember("access_key") && keyNode["access_key"].isString()) {
      *accessKey = keyNode["access_key"].asString();
    }
    if (keyNode.isMember("secret_key") && keyNode["secret_key"].isString()) {
      *secretKey = keyNode["secret_key"].asString();
    }
  }

  if (accessKey->empty() && json.isMember("access_key") && json["access_key"].isString()) {
    *accessKey = json["access_key"].asString();
  }
  if (secretKey->empty() && json.isMember("secret_key") && json["secret_key"].isString()) {
    *secretKey = json["secret_key"].asString();
  }

  return !accessKey->empty() && !secretKey->empty();
}

drogon::Task<ApiResult<EmptyData>> UserProvisioningService::ensurePolicyCredential(
    int64_t userId,
    const std::string &tenant,
    const std::string &compound,
    const Json::Value *createUserRespJson) {
  auto existing = co_await policyCredentialRepository_.findByUserId(userId);
  if (existing.has_value() && existing->status == "active" && !existing->accessKey.empty() &&
      !existing->secretKeyCipher.empty()) {
    co_return ApiResult<EmptyData>::success(EmptyData{});
  }

  std::string accessKey;
  std::string secretKey;
  if (createUserRespJson != nullptr) {
    (void)extractFirstKeyPair(*createUserRespJson, &accessKey, &secretKey);
  }

  if (accessKey.empty() || secretKey.empty()) {
    auto keyResp = co_await rgwAdminClient_.createKey(compound);
    if (!keyResp.ok()) {
      co_return ApiResult<EmptyData>::failure(
          keyResp.error.value_or(makeServiceError(ErrorCode::kRgwCommandFailed,
                                                  "create policy credential failed")));
    }

    if (!extractFirstKeyPair(*keyResp.data, &accessKey, &secretKey)) {
      co_return ApiResult<EmptyData>::failure(
          makeServiceError(ErrorCode::kRgwParseFailed,
                           "rgw create key output missing access_key/secret_key"));
    }
  }

  const auto secretCipher = secretCipher_.encrypt(secretKey);
  if (secretCipher.empty()) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kInternalError, "encrypt policy secret failed"));
  }

  PolicyCredentialEntity policyCred;
  policyCred.userId = userId;
  policyCred.tenant = tenant;
  policyCred.rgwUserCompound = compound;
  policyCred.accessKey = accessKey;
  policyCred.secretKeyCipher = secretCipher;
  policyCred.status = "active";
  policyCred.lastRotatedAt = nowDateTimeText();

  bool upserted = co_await policyCredentialRepository_.upsertCredential(policyCred);
  if (!upserted) {
    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kDbError, "save policy credential failed"));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

std::string UserProvisioningService::sanitizeUid(const std::string &username) const {
  std::string out;
  out.reserve(username.size());
  for (char c : username) {
    if (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_') {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
  }

  if (out.empty()) {
    return "user";
  }

  if (out.size() > 32) {
    out.resize(32);
  }
  return out;
}

std::string UserProvisioningService::buildTenant(const UserEntity &user) const {
  return "u" + std::to_string(user.id);
}

drogon::Task<ApiResult<EmptyData>>
UserProvisioningService::provisionForUser(const UserEntity &user) {
  auto existing = co_await rgwAccountRepository_.findByUserId(user.id);
  if (existing.has_value() && existing->status == "active") {
    auto credResp = co_await ensurePolicyCredential(user.id,
                                                    existing->tenant,
                                                    existing->rgwUserCompound,
                                                    nullptr);
    if (!credResp.ok()) {
      co_return credResp;
    }
    co_return ApiResult<EmptyData>::success(EmptyData{});
  }

  const auto tenant = buildTenant(user);
  const auto rgwUid = sanitizeUid(user.username.empty() ? user.email : user.username);
  const auto compound = tenant + "$" + rgwUid;

  RgwAccountEntity mapping;
  mapping.userId = user.id;
  mapping.tenant = tenant;
  mapping.rgwUid = rgwUid;
  mapping.rgwUserCompound = compound;
  mapping.status = "pending";
  mapping.lastError = "";
  mapping.lastSyncAt = nowDateTimeText();

  (void)co_await rgwAccountRepository_.createMapping(mapping);

  auto createResp =
      co_await rgwAdminClient_.createUser(tenant, rgwUid, user.username, user.email);
  if (!createResp.ok()) {
    const auto err = createResp.error.value_or(
        makeServiceError(ErrorCode::kProvisionFailed, "create rgw user failed"));
    (void)co_await rgwAccountRepository_.updateProvisionStatus(
        user.id, "failed", err.message);

    co_return ApiResult<EmptyData>::failure(
        makeServiceError(ErrorCode::kProvisionFailed,
                         "provision rgw account failed: " + err.message));
  }

  auto credResp = co_await ensurePolicyCredential(user.id, tenant, compound, &(*createResp.data));
  if (!credResp.ok()) {
    (void)co_await rgwAccountRepository_.updateProvisionStatus(
        user.id, "failed", credResp.error->message);
    co_return credResp;
  }

  (void)co_await rgwAccountRepository_.updateProvisionStatus(user.id, "active", "");
  (void)co_await rgwAccountRepository_.updateLastSyncAt(user.id, nowDateTimeText());

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<Json::Value>>
UserProvisioningService::getProvisionStatus(int64_t userId) {
  auto mapping = co_await rgwAccountRepository_.findByUserId(userId);
  if (!mapping.has_value()) {
    co_return ApiResult<Json::Value>::failure(
        makeServiceError(ErrorCode::kNotFound, "rgw account mapping not found"));
  }

  Json::Value data;
  data["user_id"] = static_cast<Json::Int64>(mapping->userId);
  data["tenant"] = mapping->tenant;
  data["rgw_uid"] = mapping->rgwUid;
  data["rgw_user_compound"] = mapping->rgwUserCompound;
  data["status"] = mapping->status;
  data["last_error"] = mapping->lastError;
  data["last_sync_at"] = mapping->lastSyncAt;

  co_return ApiResult<Json::Value>::success(std::move(data));
}

} // namespace cloud

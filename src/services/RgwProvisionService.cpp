#include "services/RgwProvisionService.h"

#include "common/TenantNaming.h"
#include "repositories/AuditLogRepository.h"
#include "repositories/CredentialRepository.h"
#include "repositories/TenantBindingRepository.h"

#include <exception>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

struct BindingState {
  TenantBinding binding;
  std::optional<CredentialRecord> activeCredential;
};

} // namespace

std::string RgwProvisionService::encryptSecret(const std::string &plain) {
  // TODO: Replace this placeholder with AES-GCM before production rollout.
  return "enc:" + plain;
}

std::string RgwProvisionService::maskAccessKey(const std::string &ak) const {
  if (ak.size() <= 8) {
    return "****";
  }
  return ak.substr(0, 4) + "****" + ak.substr(ak.size() - 2);
}

ServiceError
RgwProvisionService::buildRgwServiceError(const RgwCommandError &error) const {
  auto code = errorCodeFromInt(error.code);
  if (code != ErrorCode::kRgwCommandFailed &&
      code != ErrorCode::kRgwParseFailed) {
    code = ErrorCode::kRgwCommandFailed;
  }

  std::string message = error.message;
  if (!error.stderrText.empty()) {
    if (!message.empty()) {
      message += ": ";
    }
    message += error.stderrText;
  }
  return makeServiceError(code, message);
}

drogon::Task<void> RgwProvisionService::recordProvisionAudit(
    int64_t userId, const std::string &target, const std::string &result,
    const Json::Value &detail) {
  try {
    AuditLogRepository auditRepo(db_);
    co_await auditRepo.insert(userId, "credential_provision", target, result, detail);
  } catch (const std::exception &e) {
    LOG_WARN << "write provision audit failed: " << e.what();
  }
  co_return;
}

drogon::Task<std::optional<ProvisionResult>>
RgwProvisionService::provisionForUser(int64_t userId, const std::string &username,
                                      ServiceError *error) {
  try {
    // Phase 1: Use a short transaction to ensure the tenant binding exists and
    // check whether a reusable active credential is already present.
    BindingState initialState;
    {
      auto tx = co_await db_->newTransactionCoro();
      TenantBindingRepository bindingRepo(tx);
      CredentialRepository credRepo(tx);

      auto existingBinding = co_await bindingRepo.findByUserIdForUpdate(userId);
      if (existingBinding.has_value()) {
        initialState.binding = existingBinding.value();
      } else {
        initialState.binding.userId = userId;
        initialState.binding.tenant = buildTenant(static_cast<uint64_t>(userId));
        initialState.binding.rgwUid = "owner";
        initialState.binding.rgwUserCompound =
            buildRgwCompoundUser(initialState.binding.tenant, initialState.binding.rgwUid);
        initialState.binding = co_await bindingRepo.create(
            userId, initialState.binding.tenant, initialState.binding.rgwUid,
            initialState.binding.rgwUserCompound);
      }

      initialState.activeCredential =
          co_await credRepo.findActiveByBindingId(initialState.binding.id);
    }

    ProvisionResult out;
    out.tenant = initialState.binding.tenant;
    out.rgwUid = initialState.binding.rgwUid;
    out.rgwUser = initialState.binding.rgwUserCompound;

    if (initialState.activeCredential.has_value()) {
      out.accessKey = initialState.activeCredential->accessKey;
      out.secretReturned = false;

      Json::Value detail;
      detail["tenant"] = out.tenant;
      detail["rgw_user"] = out.rgwUser;
      detail["mode"] = "reuse_existing";
      co_await recordProvisionAudit(userId, out.rgwUser, "success", detail);
      co_return out;
    }

    // Phase 2: Call RGW outside of any database transaction.
    RgwCommandError rgwError;
    bool userExists =
        co_await rgw_.userExistsAsync(out.tenant, out.rgwUid, &rgwError);
    if (!userExists && !rgwError.message.empty()) {
      if (error) {
        *error = buildRgwServiceError(rgwError);
      }

      Json::Value detail;
      detail["tenant"] = out.tenant;
      detail["rgw_user"] = out.rgwUser;
      detail["phase"] = "user_exists";
      detail["reason"] = error ? error->message : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordProvisionAudit(userId, out.rgwUser, "failed", detail);
      co_return std::nullopt;
    }

    std::optional<RgwKeyPair> rgwKey;
    std::string rgwPhase = userExists ? "key_create" : "user_create";
    if (!userExists) {
      rgwKey = co_await rgw_.createUserWithGeneratedKeyAsync(
          out.tenant, out.rgwUid, username, &rgwError);
    } else {
      rgwKey = co_await rgw_.createS3KeyAsync(out.tenant, out.rgwUid, &rgwError);
    }

    if (!rgwKey.has_value()) {
      if (error) {
        *error = buildRgwServiceError(rgwError);
      }

      Json::Value detail;
      detail["tenant"] = out.tenant;
      detail["rgw_user"] = out.rgwUser;
      detail["phase"] = rgwPhase;
      detail["reason"] = error ? error->message : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordProvisionAudit(userId, out.rgwUser, "failed", detail);
      co_return std::nullopt;
    }

    // Phase 3: Use another short transaction to persist the generated
    // credential. Re-checking prevents us from overwriting a credential that
    // may have been inserted by another request while RGW was working.
    {
      auto tx = co_await db_->newTransactionCoro();
      TenantBindingRepository bindingRepo(tx);
      CredentialRepository credRepo(tx);

      auto latestBinding = co_await bindingRepo.findByUserIdForUpdate(userId);
      if (!latestBinding.has_value()) {
        if (error) {
          *error = makeServiceError(ErrorCode::kDbError,
                                    "tenant binding disappeared during provision");
        }
        Json::Value detail;
        detail["tenant"] = out.tenant;
        detail["rgw_user"] = out.rgwUser;
        detail["phase"] = "persist";
        detail["reason"] = "binding disappeared";
        co_await recordProvisionAudit(userId, out.rgwUser, "failed", detail);
        co_return std::nullopt;
      }

      auto latestActive =
          co_await credRepo.findActiveByBindingId(latestBinding->id);
      if (latestActive.has_value()) {
        out.tenant = latestBinding->tenant;
        out.rgwUid = latestBinding->rgwUid;
        out.rgwUser = latestBinding->rgwUserCompound;
        out.accessKey = latestActive->accessKey;
        out.secretKey.clear();
        out.secretReturned = false;

        Json::Value detail;
        detail["tenant"] = out.tenant;
        detail["rgw_user"] = out.rgwUser;
        detail["mode"] = "reuse_after_race";
        co_await recordProvisionAudit(userId, out.rgwUser, "success", detail);
        co_return out;
      }

      co_await credRepo.insertActive(latestBinding->id, rgwKey->accessKey,
                                     encryptSecret(rgwKey->secretKey));
      out.tenant = latestBinding->tenant;
      out.rgwUid = latestBinding->rgwUid;
      out.rgwUser = latestBinding->rgwUserCompound;
    }

    out.accessKey = rgwKey->accessKey;
    out.secretKey = rgwKey->secretKey;
    out.secretReturned = true;

    Json::Value detail;
    detail["tenant"] = out.tenant;
    detail["rgw_user"] = out.rgwUser;
    detail["mode"] = userExists ? "new_key" : "new_user_and_key";
    detail["access_key"] = out.accessKey;
    co_await recordProvisionAudit(userId, out.rgwUser, "success", detail);
    co_return out;
  } catch (const std::exception &e) {
    if (error) {
      *error = makeServiceError(ErrorCode::kDbError);
    }
    LOG_ERROR << "credential provision failed for user_id=" << userId
              << ": " << e.what();
    co_return std::nullopt;
  }
}

drogon::Task<std::optional<CurrentCredentialResult>>
RgwProvisionService::getCurrentCredentialForUser(int64_t userId, ServiceError *error) {
  try {
    LOG_INFO << "loading current credential for user_id=" << userId;
    TenantBindingRepository bindingRepo(db_);
    CredentialRepository credRepo(db_);

    auto binding = co_await bindingRepo.findByUserId(userId);
    if (!binding.has_value()) {
      LOG_INFO << "no tenant binding found for user_id=" << userId;
      if (error) {
        *error = makeServiceError(ErrorCode::kCredentialNotFound);
      }
      co_return std::nullopt;
    }

    LOG_INFO << "tenant binding loaded for user_id=" << userId
             << ", binding_id=" << binding->id;
    auto active = co_await credRepo.findActiveByBindingId(binding->id);
    if (!active.has_value()) {
      LOG_INFO << "no active credential found for binding_id=" << binding->id;
      if (error) {
        *error = makeServiceError(ErrorCode::kCredentialNotFound);
      }
      co_return std::nullopt;
    }

    LOG_INFO << "active credential loaded for binding_id=" << binding->id;
    CurrentCredentialResult result;
    result.tenant = binding->tenant;
    result.rgwUid = binding->rgwUid;
    result.rgwUser = binding->rgwUserCompound;
    result.accessKeyMasked = maskAccessKey(active->accessKey);
    co_return result;
  } catch (const std::exception &) {
    if (error) {
      *error = makeServiceError(ErrorCode::kDbError);
    }
    co_return std::nullopt;
  }
}

} // namespace cloud

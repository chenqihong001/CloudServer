#include "services/RgwProvisionService.h"

#include "common/AppConfig.h"
#include "common/CodecUtils.h"
#include "common/TenantNaming.h"
#include "repositories/AuditLogRepository.h"
#include "repositories/CredentialRepository.h"
#include "repositories/TenantBindingRepository.h"

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <exception>
#include <memory>
#include <vector>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

struct BindingState {
  TenantBinding binding;
  std::optional<CredentialRecord> activeCredential;
};

} // namespace

std::optional<std::string>
RgwProvisionService::encryptSecret(const std::string &plain,
                                   ServiceError *error) {
  try {
    const auto keyRaw = Base64Codec::decodeToBytes(getSecretCipherKeyB64());
    if (keyRaw.size() != 32) {
      if (error) {
        *error = makeServiceError(
            ErrorCode::kInternalError,
            "invalid secret cipher key length, require 32-byte AES key");
      }
      return std::nullopt;
    }

    std::vector<uint8_t> nonce(12, 0);
    if (RAND_bytes(nonce.data(), static_cast<int>(nonce.size())) != 1) {
      if (error) {
        *error =
            makeServiceError(ErrorCode::kInternalError, "generate random nonce failed");
      }
      return std::nullopt;
    }

    std::vector<uint8_t> cipher(plain.size() + 16, 0);
    std::vector<uint8_t> tag(16, 0);

    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx(
        EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);
    if (!ctx) {
      if (error) {
        *error =
            makeServiceError(ErrorCode::kInternalError, "create cipher context failed");
      }
      return std::nullopt;
    }

    if (EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) !=
        1) {
      if (error) {
        *error = makeServiceError(ErrorCode::kInternalError,
                                  "initialize AES-GCM context failed");
      }
      return std::nullopt;
    }
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN,
                            static_cast<int>(nonce.size()), nullptr) != 1) {
      if (error) {
        *error = makeServiceError(ErrorCode::kInternalError,
                                  "set AES-GCM nonce length failed");
      }
      return std::nullopt;
    }
    if (EVP_EncryptInit_ex(ctx.get(), nullptr, nullptr, keyRaw.data(),
                           nonce.data()) != 1) {
      if (error) {
        *error = makeServiceError(ErrorCode::kInternalError,
                                  "bind AES-GCM key/nonce failed");
      }
      return std::nullopt;
    }

    int written = 0;
    int totalWritten = 0;
    if (EVP_EncryptUpdate(ctx.get(), cipher.data(), &written,
                          reinterpret_cast<const uint8_t *>(plain.data()),
                          static_cast<int>(plain.size())) != 1) {
      if (error) {
        *error = makeServiceError(ErrorCode::kInternalError,
                                  "AES-GCM encryption failed");
      }
      return std::nullopt;
    }
    totalWritten += written;

    if (EVP_EncryptFinal_ex(ctx.get(), cipher.data() + totalWritten, &written) != 1) {
      if (error) {
        *error = makeServiceError(ErrorCode::kInternalError,
                                  "AES-GCM finalize failed");
      }
      return std::nullopt;
    }
    totalWritten += written;
    cipher.resize(static_cast<size_t>(totalWritten));

    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG,
                            static_cast<int>(tag.size()), tag.data()) != 1) {
      if (error) {
        *error = makeServiceError(ErrorCode::kInternalError, "read AES-GCM tag failed");
      }
      return std::nullopt;
    }

    // 密文格式：aesgcm:v1:<nonce_b64>:<cipher_b64>:<tag_b64>
    return "aesgcm:v1:" + Base64Codec::encode(nonce) + ":" +
           Base64Codec::encode(cipher) + ":" + Base64Codec::encode(tag);
  } catch (const std::exception &e) {
    if (error) {
      *error = makeServiceError(ErrorCode::kInternalError,
                                std::string("encrypt secret failed: ") + e.what());
    }
    return std::nullopt;
  }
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
    bool reusedAfterRace = false;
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
        reusedAfterRace = true;
      } else {
        auto secretCipher = encryptSecret(rgwKey->secretKey, error);
        if (!secretCipher.has_value()) {
          Json::Value detail;
          detail["tenant"] = out.tenant;
          detail["rgw_user"] = out.rgwUser;
          detail["phase"] = "encrypt_secret";
          detail["reason"] = error ? error->message
                                   : defaultErrorMessage(ErrorCode::kInternalError);
          co_await recordProvisionAudit(userId, out.rgwUser, "failed", detail);
          co_return std::nullopt;
        }

        co_await credRepo.insertActive(latestBinding->id, rgwKey->accessKey,
                                       *secretCipher);
        out.tenant = latestBinding->tenant;
        out.rgwUid = latestBinding->rgwUid;
        out.rgwUser = latestBinding->rgwUserCompound;
      }
    }

    if (reusedAfterRace) {
      // 并发场景下若本次请求在 RGW 侧生成了新 key，但数据库中已有其他请求落库，
      // 则主动回收这把多余 key，避免长期残留不可见凭证。
      RgwCommandError cleanupError;
      bool cleanupOk = co_await rgw_.removeS3KeyAsync(
          out.tenant, out.rgwUid, rgwKey->accessKey, &cleanupError);

      Json::Value detail;
      detail["tenant"] = out.tenant;
      detail["rgw_user"] = out.rgwUser;
      detail["mode"] = "reuse_after_race";
      detail["cleanup_access_key"] = rgwKey->accessKey;
      detail["cleanup_removed"] = cleanupOk;
      if (!cleanupOk) {
        detail["cleanup_error"] = cleanupError.message;
        detail["cleanup_stderr"] = cleanupError.stderrText;
      }
      co_await recordProvisionAudit(userId, out.rgwUser, "success", detail);
      co_return out;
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

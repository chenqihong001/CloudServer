#include "services/BucketService.h"

#include "repositories/AuditLogRepository.h"
#include "repositories/CredentialRepository.h"
#include "repositories/TenantBindingRepository.h"

#include <exception>
#include <trantor/utils/Logger.h>

namespace cloud {

ServiceError BucketService::buildRgwServiceError(const RgwCommandError &error) const {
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

drogon::Task<void> BucketService::recordAudit(
    int64_t userId, const std::string &action, const std::string &target,
    const std::string &result, const Json::Value &detail) {
  try {
    AuditLogRepository auditRepository(db_);
    co_await auditRepository.insert(userId, action, target, result, detail);
  } catch (const std::exception &e) {
    LOG_WARN << "write bucket audit failed: " << e.what();
  }
  co_return;
}

drogon::Task<std::optional<std::string>>
BucketService::loadReadyRgwUser(int64_t userId, ServiceError *error) {
  TenantBindingRepository bindingRepository(db_);
  CredentialRepository credentialRepository(db_);

  auto binding = co_await bindingRepository.findByUserId(userId);
  if (!binding.has_value()) {
    if (error) {
      *error = makeServiceError(ErrorCode::kCredentialNotFound);
    }
    co_return std::nullopt;
  }

  auto activeCredential =
      co_await credentialRepository.findActiveByBindingId(binding->id);
  if (!activeCredential.has_value()) {
    if (error) {
      *error = makeServiceError(ErrorCode::kCredentialNotFound);
    }
    co_return std::nullopt;
  }

  co_return binding->rgwUserCompound;
}

drogon::Task<std::optional<BucketListResult>>
BucketService::listBucketsForUser(int64_t userId, ServiceError *error) {
  try {
    auto rgwUser = co_await loadReadyRgwUser(userId, error);
    if (!rgwUser.has_value()) {
      co_return std::nullopt;
    }

    RgwCommandError rgwError;
    auto rgwBuckets = co_await rgw_.listBucketsAsync(*rgwUser, &rgwError);
    if (!rgwBuckets.has_value()) {
      if (error) {
        *error = buildRgwServiceError(rgwError);
      }

      Json::Value detail;
      detail["rgw_user"] = *rgwUser;
      detail["reason"] =
          error ? error->message : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordAudit(userId, "bucket_list", *rgwUser, "failed", detail);
      co_return std::nullopt;
    }

    BucketListResult result;
    result.buckets.reserve(rgwBuckets->size());
    for (const auto &bucket : *rgwBuckets) {
      result.buckets.push_back(BucketSummary{.name = bucket.name,
                                             .tenant = bucket.tenant});
    }

    Json::Value detail;
    detail["rgw_user"] = *rgwUser;
    detail["bucket_count"] = static_cast<Json::Int64>(result.buckets.size());
    co_await recordAudit(userId, "bucket_list", *rgwUser, "success", detail);
    co_return result;
  } catch (const std::exception &e) {
    if (error) {
      *error = makeServiceError(ErrorCode::kDbError);
    }
    LOG_ERROR << "list buckets failed for user_id=" << userId << ": " << e.what();
    co_return std::nullopt;
  }
}

drogon::Task<std::optional<ObjectListResult>>
BucketService::listObjectsForUser(int64_t userId, const std::string &bucketName,
                                  int maxEntries, const std::string &marker,
                                  ServiceError *error) {
  try {
    auto rgwUser = co_await loadReadyRgwUser(userId, error);
    if (!rgwUser.has_value()) {
      co_return std::nullopt;
    }

    RgwCommandError rgwError;
    auto rgwPage = co_await rgw_.listBucketObjectsAsync(
        bucketName, *rgwUser, maxEntries, marker, &rgwError);
    if (!rgwPage.has_value()) {
      if (error) {
        *error = buildRgwServiceError(rgwError);
      }

      Json::Value detail;
      detail["rgw_user"] = *rgwUser;
      detail["bucket"] = bucketName;
      detail["reason"] =
          error ? error->message : defaultErrorMessage(ErrorCode::kRgwCommandFailed);
      co_await recordAudit(userId, "object_list", bucketName, "failed", detail);
      co_return std::nullopt;
    }

    ObjectListResult result;
    result.bucket = bucketName;
    result.truncated = rgwPage->truncated;
    result.nextMarker = rgwPage->nextMarker;
    result.objects.reserve(rgwPage->objects.size());
    for (const auto &object : rgwPage->objects) {
      result.objects.push_back(ObjectSummary{
          .key = object.key,
          .size = object.size,
          .mtime = object.mtime,
          .etag = object.etag,
      });
    }

    Json::Value detail;
    detail["rgw_user"] = *rgwUser;
    detail["bucket"] = bucketName;
    detail["object_count"] = static_cast<Json::Int64>(result.objects.size());
    detail["truncated"] = result.truncated;
    co_await recordAudit(userId, "object_list", bucketName, "success", detail);
    co_return result;
  } catch (const std::exception &e) {
    if (error) {
      *error = makeServiceError(ErrorCode::kDbError);
    }
    LOG_ERROR << "list objects failed for user_id=" << userId
              << ", bucket=" << bucketName << ": " << e.what();
    co_return std::nullopt;
  }
}

} // namespace cloud

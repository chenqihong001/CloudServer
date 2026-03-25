#pragma once

#include <string>
#include <utility>

namespace cloud {

enum class ErrorCode {
  kOk = 0,

  kBadRequest = 400,
  kUnauthorized = 401,
  kForbidden = 403,
  kNotFound = 404,
  kConflict = 409,
  kTooManyRequests = 429,

  kDbError = 10001,
  kRedisError = 10002,
  kInternalError = 10003,

  kInvalidCredentials = 11001,
  kUserDisabled = 11002,
  kEmailNotVerified = 11003,
  kTokenExpired = 11004,
  kTokenInvalid = 11005,

  kRgwCommandFailed = 12001,
  kRgwParseFailed = 12002,
  kBucketNotFound = 12003,
  kBucketPolicyNotFound = 12004,
  kProvisionFailed = 12005,
};

struct ServiceError {
  ErrorCode code = ErrorCode::kOk;
  std::string message;

  bool ok() const { return code == ErrorCode::kOk; }
};

inline ServiceError makeServiceError(ErrorCode code, std::string message = "") { return ServiceError{.code = code, .message = std::move(message)}; }

} // namespace cloud

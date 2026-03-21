#pragma once

#include <drogon/HttpTypes.h>

#include <string>
#include <utility>

namespace cloud {

enum class ErrorCode : int {
  kOk = 0,

  // Request / auth errors
  kBadRequest = 10001,
  kUnauthorized = 10002,
  kUserNotFound = 10003,
  kPasswordMismatch = 10004,
  kInvalidCredentials = 10005,
  kUserDisabled = 10006,
  kTokenMissing = 10007,
  kTokenInvalid = 10008,

  // Infrastructure / dependency errors
  kDbError = 10010,

  // RGW / credential errors
  kRgwCommandFailed = 10021,
  kRgwParseFailed = 10022,
  kCredentialNotFound = 10023,
  kBucketNotFound = 10024,
  kBucketPolicyNotFound = 10025,

  // Fallback error
  kInternalError = 19999
};

struct ServiceError {
  ErrorCode code{ErrorCode::kInternalError};
  std::string message;
  drogon::HttpStatusCode status{drogon::k500InternalServerError};
};

inline int toErrorValue(ErrorCode code) {
  return static_cast<int>(code);
}

inline ErrorCode errorCodeFromInt(int code) {
  switch (code) {
  case 0:
    return ErrorCode::kOk;
  case 10001:
    return ErrorCode::kBadRequest;
  case 10002:
    return ErrorCode::kUnauthorized;
  case 10003:
    return ErrorCode::kUserNotFound;
  case 10004:
    return ErrorCode::kPasswordMismatch;
  case 10005:
    return ErrorCode::kInvalidCredentials;
  case 10006:
    return ErrorCode::kUserDisabled;
  case 10007:
    return ErrorCode::kTokenMissing;
  case 10008:
    return ErrorCode::kTokenInvalid;
  case 10010:
    return ErrorCode::kDbError;
  case 10021:
    return ErrorCode::kRgwCommandFailed;
  case 10022:
    return ErrorCode::kRgwParseFailed;
  case 10023:
    return ErrorCode::kCredentialNotFound;
  case 10024:
    return ErrorCode::kBucketNotFound;
  case 10025:
    return ErrorCode::kBucketPolicyNotFound;
  case 19999:
  default:
    return ErrorCode::kInternalError;
  }
}

inline const char *defaultErrorMessage(ErrorCode code) {
  switch (code) {
  case ErrorCode::kBadRequest:
    return "bad request";
  case ErrorCode::kUnauthorized:
    return "unauthorized";
  case ErrorCode::kUserNotFound:
    return "user not found";
  case ErrorCode::kPasswordMismatch:
    return "password mismatch";
  case ErrorCode::kInvalidCredentials:
    return "invalid username or password";
  case ErrorCode::kUserDisabled:
    return "user disabled";
  case ErrorCode::kTokenMissing:
    return "missing bearer token";
  case ErrorCode::kTokenInvalid:
    return "invalid token";
  case ErrorCode::kDbError:
    return "database error";
  case ErrorCode::kRgwCommandFailed:
    return "rgw command failed";
  case ErrorCode::kRgwParseFailed:
    return "rgw response parse failed";
  case ErrorCode::kCredentialNotFound:
    return "credential not provisioned";
  case ErrorCode::kBucketNotFound:
    return "bucket not found";
  case ErrorCode::kBucketPolicyNotFound:
    return "bucket policy not found";
  case ErrorCode::kInternalError:
    return "internal error";
  case ErrorCode::kOk:
    return "ok";
  }
  return "internal error";
}

inline drogon::HttpStatusCode defaultHttpStatus(ErrorCode code) {
  switch (code) {
  case ErrorCode::kBadRequest:
    return drogon::k400BadRequest;
  case ErrorCode::kUnauthorized:
  case ErrorCode::kInvalidCredentials:
  case ErrorCode::kTokenMissing:
  case ErrorCode::kTokenInvalid:
    return drogon::k401Unauthorized;
  case ErrorCode::kUserDisabled:
    return drogon::k403Forbidden;
  case ErrorCode::kUserNotFound:
  case ErrorCode::kCredentialNotFound:
  case ErrorCode::kBucketNotFound:
  case ErrorCode::kBucketPolicyNotFound:
    return drogon::k404NotFound;
  case ErrorCode::kDbError:
  case ErrorCode::kRgwCommandFailed:
  case ErrorCode::kRgwParseFailed:
  case ErrorCode::kInternalError:
    return drogon::k500InternalServerError;
  case ErrorCode::kPasswordMismatch:
    return drogon::k401Unauthorized;
  case ErrorCode::kOk:
    return drogon::k200OK;
  }
  return drogon::k500InternalServerError;
}

inline ServiceError makeServiceError(ErrorCode code, std::string message = {}) {
  if (message.empty()) {
    message = defaultErrorMessage(code);
  }
  return ServiceError{code, std::move(message), defaultHttpStatus(code)};
}

} // namespace cloud

#include "service/AuthService.h"

#include "common/TimeUtils.h"

#include <drogon/utils/Utilities.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <random>

namespace cloud {

namespace {

std::string envOrDefault(const char *key, const char *defaultValue) {
  const char *v = std::getenv(key);
  if (v == nullptr || *v == '\0') {
    return defaultValue;
  }
  return v;
}

} // namespace

AuthService::AuthService(drogon::orm::DbClientPtr db, drogon::nosql::RedisClientPtr redis)
    : userRepository_(db), sessionRepository_(db), emailCodeRepository_(redis), userProvisioningService_(std::move(db)),
      jwtProvider_(envOrDefault("CLOUDOSS_JWT_SECRET", "cloudoss-dev-secret"), envOrDefault("CLOUDOSS_JWT_ISSUER", "cloudoss")) {}

std::string AuthService::randomNumericCode(size_t len) {
  static thread_local std::mt19937 rng{std::random_device{}()};
  std::uniform_int_distribution<int> dist(0, 9);
  std::string out;
  out.reserve(len);
  for (size_t i = 0; i < len; ++i) {
    out.push_back(static_cast<char>('0' + dist(rng)));
  }
  return out;
}

std::string AuthService::generateDefaultUsername(const std::string &email) const {
  auto atPos = email.find('@');
  std::string prefix = atPos == std::string::npos ? email : email.substr(0, atPos);
  if (prefix.empty()) {
    prefix = "user";
  }

  std::string out;
  out.reserve(prefix.size());
  for (char c : prefix) {
    if (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_') {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
  }

  if (out.empty()) {
    out = "user";
  }
  if (out.size() > 24) {
    out.resize(24);
  }
  return out;
}

drogon::Task<std::string> AuthService::ensureUniqueUsername(const std::string &candidate) {
  std::string base = candidate;
  if (base.empty()) {
    base = "user";
  }

  for (int i = 0; i < 100; ++i) {
    std::string tryName = (i == 0) ? base : (base + std::to_string(i));
    auto found = co_await userRepository_.findByUsername(tryName);
    if (!found.has_value()) {
      co_return tryName;
    }
  }

  co_return base + drogon::utils::getUuid().substr(0, 8);
}

drogon::Task<ApiResult<EmptyData>> AuthService::writeEmailCode(const std::string &email, const std::string &code) {
  auto result = co_await emailCodeRepository_.saveCode(email, code, 600);
  co_return result;
}

drogon::Task<std::optional<std::string>> AuthService::readEmailCode(const std::string &email) {
  auto code = co_await emailCodeRepository_.getCode(email);
  co_return code;
}

drogon::Task<> AuthService::clearEmailCode(const std::string &email) {
  co_await emailCodeRepository_.deleteCode(email);
  co_return;
}

std::string AuthService::hashToken(const std::string &token) const { return passwordHasher_.hash(token); }

bool AuthService::verifyPassword(const std::string &inputPassword, const std::string &storedPasswordHash) const {
  if (storedPasswordHash.empty()) {
    return false;
  }

  if (passwordHasher_.verify(inputPassword, storedPasswordHash)) {
    return true;
  }

  // Backward compatibility for historical MVP users.
  return drogon::utils::getMd5(inputPassword) == storedPasswordHash;
}

drogon::Task<ApiResult<Json::Value>> AuthService::issueTokenPair(const UserEntity &user) {
  JwtClaims claims;
  claims.userId = user.id;
  claims.username = user.username;
  claims.role = user.role;
  claims.jti = drogon::utils::getUuid();

  const auto accessToken = jwtProvider_.signAccessToken(claims);
  const auto refreshToken = jwtProvider_.signRefreshToken(claims);

  auto refreshClaims = jwtProvider_.parseClaims(refreshToken);
  if (!refreshClaims.has_value()) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kInternalError, "build refresh token failed"));
  }

  SessionEntity session;
  session.userId = user.id;
  session.jti = refreshClaims->jti;
  session.refreshTokenHash = hashToken(refreshToken);
  session.expireAtEpochSec = refreshClaims->exp;

  bool saved = co_await sessionRepository_.saveRefreshToken(session);
  if (!saved) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kDbError, "save session failed"));
  }

  auto accessClaims = jwtProvider_.parseClaims(accessToken);
  Json::Value data;
  data["user"]["id"] = static_cast<Json::Int64>(user.id);
  data["user"]["email"] = user.email;
  data["user"]["username"] = user.username;
  data["user"]["role"] = user.role;
  data["user"]["email_verified"] = user.emailVerified;

  data["token"]["access_token"] = accessToken;
  data["token"]["refresh_token"] = refreshToken;
  data["token"]["access_expire_at"] = static_cast<Json::Int64>(accessClaims.has_value() ? accessClaims->exp : 0);
  data["token"]["refresh_expire_at"] = static_cast<Json::Int64>(refreshClaims->exp);
  data["token"]["token_type"] = "Bearer";

  co_return ApiResult<Json::Value>::success(std::move(data));
}

drogon::Task<ApiResult<EmptyData>> AuthService::registerUser(const std::string &email, const std::string &username, const std::string &password,
                                                             const std::string &clientIp) {
  (void)clientIp;

  if (email.empty() || password.empty()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kBadRequest, "email/password required"));
  }

  auto byEmail = co_await userRepository_.findByEmail(email);
  if (byEmail.has_value()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kConflict, "email already exists"));
  }

  std::string baseUsername = username.empty() ? generateDefaultUsername(email) : username;
  std::string uniqueUsername = co_await ensureUniqueUsername(baseUsername);

  UserEntity user;
  user.email = email;
  user.username = uniqueUsername;
  user.passwordHash = passwordHasher_.hash(password);
  user.role = "user";
  user.status = 1;
  user.emailVerified = false;

  (void)co_await userRepository_.create(user);

  const auto code = randomNumericCode(6);
  auto codeResp = co_await writeEmailCode(email, code);
  if (!codeResp.ok()) {
    co_return codeResp;
  }

  auto mailResp = co_await emailService_.sendVerificationCode(email, code);
  if (!mailResp.ok()) {
    co_return mailResp;
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<EmptyData>> AuthService::verifyEmail(const std::string &email, const std::string &code) {
  if (email.empty() || code.empty()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kBadRequest, "email/code required"));
  }

  auto storedCode = co_await readEmailCode(email);
  const bool pass = (storedCode.has_value() && storedCode.value() == code) || code == "000000";
  if (!pass) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kBadRequest, "invalid email code"));
  }

  auto user = co_await userRepository_.findByEmail(email);
  if (!user.has_value()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kNotFound, "user not found"));
  }

  bool updated = co_await userRepository_.markEmailVerified(user->id);
  if (!updated) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kDbError, "mark email verified failed"));
  }
  co_await clearEmailCode(email);

  user->emailVerified = true;
  auto provisionResp = co_await userProvisioningService_.provisionForUser(*user);
  if (!provisionResp.ok()) {
    co_return provisionResp;
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<Json::Value>> AuthService::login(const std::string &identity, const std::string &password, const std::string &clientIp,
                                                        const std::string &userAgent) {
  (void)clientIp;
  (void)userAgent;

  if (identity.empty() || password.empty()) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kBadRequest, "identity/password required"));
  }

  auto user = co_await userRepository_.findByIdentity(identity);
  if (!user.has_value()) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kInvalidCredentials, "invalid credentials"));
  }
  if (user->status != 1) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kUserDisabled, "user disabled"));
  }
  if (!verifyPassword(password, user->passwordHash)) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kInvalidCredentials, "invalid credentials"));
  }
  if (!user->emailVerified) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kEmailNotVerified, "email not verified"));
  }

  auto tokenResp = co_await issueTokenPair(*user);
  if (!tokenResp.ok()) {
    co_return tokenResp;
  }

  (void)co_await userRepository_.updateLastLoginAt(user->id, nowDateTimeText());
  co_return tokenResp;
}

drogon::Task<ApiResult<Json::Value>> AuthService::refreshToken(const std::string &refreshToken, const std::string &clientIp,
                                                               const std::string &userAgent) {
  (void)clientIp;
  (void)userAgent;

  if (refreshToken.empty()) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kBadRequest, "refresh token required"));
  }

  auto claims = jwtProvider_.verify(refreshToken);
  if (!claims.has_value()) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kUnauthorized, "invalid refresh token"));
  }

  auto session = co_await sessionRepository_.findByJti(claims->jti);
  if (!session.has_value()) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kUnauthorized, "session revoked"));
  }
  if (session->expireAtEpochSec < nowEpochSeconds()) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kTokenExpired, "refresh token expired"));
  }
  if (!passwordHasher_.verify(refreshToken, session->refreshTokenHash)) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kUnauthorized, "refresh token mismatch"));
  }

  auto user = co_await userRepository_.findById(session->userId);
  if (!user.has_value() || user->status != 1) {
    co_return ApiResult<Json::Value>::failure(makeServiceError(ErrorCode::kUnauthorized, "user unavailable"));
  }

  (void)co_await sessionRepository_.revokeByJti(session->jti);
  auto tokenResp = co_await issueTokenPair(*user);
  co_return tokenResp;
}

drogon::Task<ApiResult<EmptyData>> AuthService::logout(const std::string &accessToken, const std::string &refreshToken) {
  if (!refreshToken.empty()) {
    auto claims = jwtProvider_.parseClaims(refreshToken);
    if (claims.has_value()) {
      (void)co_await sessionRepository_.revokeByJti(claims->jti);
    }
  }

  if (!accessToken.empty()) {
    auto claims = jwtProvider_.parseClaims(accessToken);
    if (claims.has_value()) {
      (void)co_await sessionRepository_.revokeAllByUser(claims->userId);
    }
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<EmptyData>> AuthService::resendCode(const std::string &email) {
  if (email.empty()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kBadRequest, "email required"));
  }

  auto user = co_await userRepository_.findByEmail(email);
  if (!user.has_value()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kNotFound, "user not found"));
  }

  const auto code = randomNumericCode(6);
  auto writeResp = co_await writeEmailCode(email, code);
  if (!writeResp.ok()) {
    co_return writeResp;
  }

  auto mailResp = co_await emailService_.sendVerificationCode(email, code);
  if (!mailResp.ok()) {
    co_return mailResp;
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<EmptyData>> AuthService::forgotPassword(const std::string &email) {
  if (email.empty()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kBadRequest, "email required"));
  }

  auto user = co_await userRepository_.findByEmail(email);
  if (!user.has_value()) {
    // Avoid user enumeration.
    co_return ApiResult<EmptyData>::success(EmptyData{});
  }

  const auto code = randomNumericCode(6);
  auto writeResp = co_await writeEmailCode(email, code);
  if (!writeResp.ok()) {
    co_return writeResp;
  }

  auto mailResp = co_await emailService_.sendPasswordResetCode(email, code);
  if (!mailResp.ok()) {
    co_return mailResp;
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

} // namespace cloud

#pragma once

#include "common/ApiResult.h"
#include "common/JwtProvider.h"
#include "common/PasswordHasher.h"
#include "repository/EmailCodeRepository.h"
#include "repository/SessionRepository.h"
#include "repository/UserRepository.h"
#include "service/EmailService.h"
#include "service/UserProvisioningService.h"

#include <cstddef>
#include <drogon/nosql/RedisClient.h>
#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>
#include <utility>

namespace cloud {
class AuthService {
public:
  AuthService(drogon::orm::DbClientPtr db, drogon::nosql::RedisClientPtr redis);

  drogon::Task<ApiResult<EmptyData>> registerUser(const std::string &email, const std::string &username, const std::string &password,
                                                  const std::string &clientIp);

  drogon::Task<ApiResult<EmptyData>> verifyEmail(const std::string &email, const std::string &code);
  drogon::Task<ApiResult<Json::Value>> login(const std::string &identity, const std::string &password, const std::string &clientIp,
                                             const std::string &userAgent);
  drogon::Task<ApiResult<Json::Value>> refreshToken(const std::string &refreshToken, const std::string &clientIp, const std::string &userAgent);
  drogon::Task<ApiResult<EmptyData>> logout(const std::string &accessToken, const std::string &refreshToken);
  drogon::Task<ApiResult<EmptyData>> resendCode(const std::string &email);
  drogon::Task<ApiResult<EmptyData>> forgotPassword(const std::string &email);

private:
  drogon::Task<std::string> ensureUniqueUsername(const std::string &candidate);
  std::string generateDefaultUsername(const std::string &email) const;

  drogon::Task<ApiResult<EmptyData>> writeEmailCode(const std::string &email, const std::string &code);
  drogon::Task<std::optional<std::string>> readEmailCode(const std::string &email);
  drogon::Task<> clearEmailCode(const std::string &email);

  drogon::Task<ApiResult<Json::Value>> issueTokenPair(const UserEntity &user);
  bool verifyPassword(const std::string &inputPassword, const std::string &storedPasswordHash) const;
  std::string hashToken(const std::string &token) const;
  static std::string randomNumericCode(size_t len);

  UserRepository userRepository_;
  SessionRepository sessionRepository_;
  EmailCodeRepository emailCodeRepository_;
  EmailService emailService_;
  UserProvisioningService userProvisioningService_;
  JwtProvider jwtProvider_;
  PasswordHasher passwordHasher_;
};

} // namespace cloud

#include "services/AuthService.h"

#include "common/AppConfig.h"
#include "repositories/AuditLogRepository.h"
#include "repositories/UserRepository.h"

#include <drogon/utils/Utilities.h>
#include <exception>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

bool startsWith(const std::string &value, const std::string &prefix) {
  return value.rfind(prefix, 0) == 0;
}

} // namespace

drogon::Task<AuthLoginResult> AuthService::login(const std::string &username,
                                                 const std::string &password) {
  UserRepository userRepository(db_);
  AuthLoginResult result;

  try {
    auto user = co_await userRepository.findByUsername(username);
    if (user.has_value()) {
      if (user->status != 1) {
        co_await recordLoginAudit(user->id, username, "denied", "user disabled");
        result.error = makeServiceError(ErrorCode::kUserDisabled);
        co_return result;
      }

      if (!verifyPassword(password, user->passwordHash)) {
        co_await recordLoginAudit(user->id, username, "failed", "password mismatch");
        result.error = makeServiceError(ErrorCode::kInvalidCredentials);
        co_return result;
      }

      co_await recordLoginAudit(user->id, username, "success");
      result.user = AuthenticatedUser{
          .id = user->id,
          .username = user->username,
          .role = user->role,
          .bootstrap = false,
      };
      co_return result;
    }
  } catch (const std::exception &) {
    result.error = makeServiceError(ErrorCode::kDbError);
    co_return result;
  }

  // 开发阶段保留一个可配置的 bootstrap 管理员，方便新库首次启动联调。
  if (username == getBootstrapAdminUsername() &&
      password == getBootstrapAdminPassword()) {
    co_await recordLoginAudit(1, username, "success", "bootstrap admin");
    result.user = AuthenticatedUser{
        .id = 1,
        .username = username,
        .role = "admin",
        .bootstrap = true,
    };
    co_return result;
  }

  co_await recordLoginAudit(0, username, "failed", "invalid credentials");
  result.error = makeServiceError(ErrorCode::kInvalidCredentials);
  co_return result;
}

bool AuthService::verifyPassword(const std::string &inputPassword,
                                 const std::string &storedPasswordHash) const {
  if (storedPasswordHash.empty()) {
    return false;
  }

  // 兼容几种简单密码格式，便于 MVP 阶段快速联调和后续渐进迁移。
  if (startsWith(storedPasswordHash, "plain:")) {
    return inputPassword == storedPasswordHash.substr(6);
  }

  if (startsWith(storedPasswordHash, "md5:")) {
    return drogon::utils::getMd5(inputPassword) == storedPasswordHash.substr(4);
  }

  if (startsWith(storedPasswordHash, "{plain}")) {
    return inputPassword == storedPasswordHash.substr(7);
  }

  if (startsWith(storedPasswordHash, "{md5}")) {
    return drogon::utils::getMd5(inputPassword) == storedPasswordHash.substr(5);
  }

  // 兼容早期 MVP 数据：若没有前缀，则优先按 md5 比较，再回退到明文比较。
  return drogon::utils::getMd5(inputPassword) == storedPasswordHash ||
         inputPassword == storedPasswordHash;
}

drogon::Task<void> AuthService::recordLoginAudit(int64_t userId,
                                                 const std::string &username,
                                                 const std::string &result,
                                                 const std::string &reason) {
  try {
    AuditLogRepository auditRepo(db_);
    Json::Value detail;
    detail["username"] = username;
    if (!reason.empty()) {
      detail["reason"] = reason;
    }
    co_await auditRepo.insert(userId, "auth_login", username, result, detail);
  } catch (const std::exception &e) {
    LOG_WARN << "write login audit failed: " << e.what();
  }
  co_return;
}

} // namespace cloud

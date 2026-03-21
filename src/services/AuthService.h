#pragma once

#include "common/ErrorCode.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>

namespace cloud {

struct AuthenticatedUser {
  int64_t id = 0;
  std::string username;
  std::string role;
  bool bootstrap = false;
};

struct AuthLoginResult {
  std::optional<AuthenticatedUser> user;
  std::optional<ServiceError> error;

  bool ok() const { return user.has_value(); }
};

class AuthService {
public:
  explicit AuthService(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<AuthLoginResult> login(const std::string &username,
                                      const std::string &password);

private:
  bool verifyPassword(const std::string &inputPassword,
                      const std::string &storedPasswordHash) const;
  drogon::Task<void> recordLoginAudit(int64_t userId, const std::string &username,
                                      const std::string &result,
                                      const std::string &reason = "");

  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

#pragma once

#include "entity/UserEntity.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Result.h>
#include <drogon/orm/Row.h>
#include <drogon/utils/coroutine.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace cloud {

class UserRepository {
public:
  explicit UserRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<UserEntity> create(const UserEntity &entity);
  drogon::Task<std::optional<UserEntity>> findById(int64_t id);
  drogon::Task<std::optional<UserEntity>> findByEmail(const std::string &email);
  drogon::Task<std::optional<UserEntity>> findByUsername(const std::string &username);
  drogon::Task<std::optional<UserEntity>> findByIdentity(const std::string &identity);

  drogon::Task<bool> updateProfile(int64_t id, const std::string &username);
  drogon::Task<bool> updatePasswordHash(int64_t id,
                                        const std::string &passwordHash);
  drogon::Task<bool> updateStatus(int64_t id, int status);
  drogon::Task<bool> markEmailVerified(int64_t id);
  drogon::Task<bool> updateLastLoginAt(int64_t id,
                                        const std::string &dateTimeText);

private:
  std::optional<UserEntity> mapRow(const drogon::orm::Row &row) const;

  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

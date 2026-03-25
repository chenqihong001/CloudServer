#pragma once

#include "entity/PolicyCredentialEntity.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <utility>

namespace cloud {

class PolicyCredentialRepository {
public:
  explicit PolicyCredentialRepository(drogon::orm::DbClientPtr db)
      : db_(std::move(db)) {}

  drogon::Task<bool> upsertCredential(const PolicyCredentialEntity &entity);
  drogon::Task<std::optional<PolicyCredentialEntity>> findByUserId(int64_t userId);
  drogon::Task<bool> updateStatus(int64_t userId, const std::string &status);

private:
  std::optional<PolicyCredentialEntity> mapRow(const drogon::orm::Row &row) const;

  drogon::orm::DbClientPtr db_;
};

} // namespace cloud


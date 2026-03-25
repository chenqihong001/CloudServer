#pragma once

#include "entity/RgwAccountEntity.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cloud {

class RgwAccountRepository {
public:
  explicit RgwAccountRepository(drogon::orm::DbClientPtr db)
      : db_(std::move(db)) {}

  drogon::Task<bool> createMapping(const RgwAccountEntity &entity);
  drogon::Task<std::optional<RgwAccountEntity>> findByUserId(int64_t userId);
  drogon::Task<std::optional<RgwAccountEntity>> findByTenant(const std::string &tenant);
  drogon::Task<bool> updateProvisionStatus(int64_t userId,
                                           const std::string &status,
                                           const std::string &lastError);
  drogon::Task<bool> updateLastSyncAt(int64_t userId,
                                      const std::string &dateTimeText);
  drogon::Task<std::vector<RgwAccountEntity>> listProvisioned();

private:
  std::optional<RgwAccountEntity> mapRow(const drogon::orm::Row &row) const;

  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

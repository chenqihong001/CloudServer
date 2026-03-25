#pragma once

#include "entity/AccessKeyEntity.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>
#include <drogon/utils/coroutine.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cloud {

class AccessKeyRepository {
public:
  explicit AccessKeyRepository(drogon::orm::DbClientPtr db)
      : db_(std::move(db)) {}

  drogon::Task<bool> createKeyMeta(const AccessKeyEntity &entity);
  drogon::Task<std::vector<AccessKeyEntity>> listByUser(int64_t userId);
  drogon::Task<std::optional<AccessKeyEntity>> findByAccessKey(const std::string &accessKey);
  drogon::Task<bool> updateStatus(const std::string &accessKey,
                                  const std::string &status);
  drogon::Task<bool> markDeleted(const std::string &accessKey);
  drogon::Task<bool> updateLastUsedAt(const std::string &accessKey,
                                      const std::string &dateTimeText);

private:
  std::optional<AccessKeyEntity> mapRow(const drogon::orm::Row &row) const;

  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

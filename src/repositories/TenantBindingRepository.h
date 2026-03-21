#pragma once
#include <cstdint>
#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <optional>
#include <string>
namespace cloud {
struct TenantBinding {
  int64_t id = 0;
  int64_t userId = 0;
  std::string tenant;
  std::string rgwUid = "owner";
  std::string rgwUserCompound;
};

class TenantBindingRepository {
public:
  explicit TenantBindingRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}
  drogon::Task<std::optional<TenantBinding>> findByUserId(int64_t userId);
  drogon::Task<std::optional<TenantBinding>> findByUserIdForUpdate(int64_t userId);
  drogon::Task<TenantBinding> create(int64_t userId, const std::string &tenant, const std::string &rgwUid, const std::string &rgwUserCompound);

private:
  drogon::orm::DbClientPtr db_;
};

} // namespace cloud

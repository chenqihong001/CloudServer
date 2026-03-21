#include "TenantBindingRepository.h"
namespace cloud {

drogon::Task<std::optional<TenantBinding>>
TenantBindingRepository::findByUserId(int64_t userId) {
  auto r = co_await db_->execSqlCoro(
      "SELECT id,user_id,tenant,rgw_uid,rgw_user_compound "
      "FROM rgw_tenant_bindings WHERE user_id=?",
      userId);
  if (r.empty()) {
    co_return std::nullopt;
  }

  TenantBinding b;
  b.id = r[0]["id"].as<int64_t>();
  b.userId = r[0]["user_id"].as<int64_t>();
  b.tenant = r[0]["tenant"].as<std::string>();
  b.rgwUid = r[0]["rgw_uid"].as<std::string>();
  b.rgwUserCompound = r[0]["rgw_user_compound"].as<std::string>();
  co_return b;
}

drogon::Task<std::optional<TenantBinding>>
TenantBindingRepository::findByUserIdForUpdate(int64_t userId) {
  auto r = co_await db_->execSqlCoro(
      "SELECT id,user_id,tenant,rgw_uid,rgw_user_compound "
      "FROM rgw_tenant_bindings WHERE user_id=? FOR UPDATE",
      userId);
  if (r.empty()) {
    co_return std::nullopt;
  }
  TenantBinding b;
  b.id = r[0]["id"].as<int64_t>();
  b.userId = r[0]["user_id"].as<int64_t>();
  b.tenant = r[0]["tenant"].as<std::string>();
  b.rgwUid = r[0]["rgw_uid"].as<std::string>();
  b.rgwUserCompound = r[0]["rgw_user_compound"].as<std::string>();
  co_return b;
}

drogon::Task<TenantBinding> TenantBindingRepository::create(
    int64_t userId, const std::string &tenant, const std::string &rgwUid,
    const std::string &rgwUserCompound) {
  auto r = co_await db_->execSqlCoro(
      "INSERT INTO rgw_tenant_bindings(user_id,tenant,rgw_uid,rgw_user_compound) "
      "VALUES(?,?,?,?)",
      userId, tenant, rgwUid, rgwUserCompound);
  TenantBinding b;
  b.id = r.insertId();
  b.userId = userId;
  b.tenant = tenant;
  b.rgwUid = rgwUid;
  b.rgwUserCompound = rgwUserCompound;
  co_return b;
}
} // namespace cloud

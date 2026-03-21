#include "repositories/CredentialRepository.h"

namespace cloud {

drogon::Task<std::optional<CredentialRecord>>
CredentialRepository::findActiveByBindingId(int64_t bindingId) {
  auto r = co_await db_->execSqlCoro(
      "SELECT id,binding_id,access_key,secret_key_ciphertext,is_active "
      "FROM rgw_credentials WHERE binding_id=? AND is_active=1 "
      "ORDER BY id DESC LIMIT 1",
      bindingId);
  if (r.empty())
    co_return std::nullopt;
  CredentialRecord c;
  c.id = r[0]["id"].as<int64_t>();
  c.bindingId = r[0]["binding_id"].as<int64_t>();
  c.accessKey = r[0]["access_key"].as<std::string>();
  c.secretCiphertext = r[0]["secret_key_ciphertext"].as<std::string>();
  c.isActive = r[0]["is_active"].as<int>() == 1;
  co_return c;
}

drogon::Task<void> CredentialRepository::insertActive(int64_t bindingId,
                                                      const std::string &accessKey,
                                                      const std::string &secretCiphertext) {
  co_await db_->execSqlCoro(
      "INSERT INTO rgw_credentials(binding_id,access_key,secret_key_ciphertext,is_active) "
      "VALUES(?,?,?,1)",
      bindingId, accessKey, secretCiphertext);
  co_return;
}

drogon::Task<void> CredentialRepository::revokeAllByBindingId(int64_t bindingId) {
  co_await db_->execSqlCoro(
      "UPDATE rgw_credentials SET is_active=0, revoked_at=NOW() WHERE binding_id=? AND is_active=1",
      bindingId);
  co_return;
}

} // namespace cloud
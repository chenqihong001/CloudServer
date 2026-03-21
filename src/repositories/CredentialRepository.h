#pragma once
#include <drogon/orm/DbClient.h>
#include <optional>
#include <string>

namespace cloud {

struct CredentialRecord {
  int64_t id = 0;
  int64_t bindingId = 0;
  std::string accessKey;
  std::string secretCiphertext;
  bool isActive = true;
};

class CredentialRepository {
public:
  explicit CredentialRepository(drogon::orm::DbClientPtr db) : db_(std::move(db)) {}

  drogon::Task<std::optional<CredentialRecord>> findActiveByBindingId(int64_t bindingId);
  drogon::Task<void> insertActive(int64_t bindingId, const std::string &accessKey, const std::string &secretCiphertext);
  drogon::Task<void> revokeAllByBindingId(int64_t bindingId); // 撤销某个用户下的所有AK/SK

private:
  drogon::orm::DbClientPtr db_;
};
} // namespace cloud
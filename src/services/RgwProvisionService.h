#pragma once
#include "../adapters/RgwAdminAdapter.h"
#include "common/ErrorCode.h"
#include <drogon/orm/DbClient.h>
#include <optional>
#include <string>

namespace cloud {

struct ProvisionResult {
  std::string tenant;
  std::string rgwUid;
  std::string rgwUser;
  std::string accessKey;
  std::string secretKey; // 仅首次返回
  bool secretReturned = false;
};

struct CurrentCredentialResult {
  std::string tenant;
  std::string rgwUid;
  std::string rgwUser;
  std::string accessKeyMasked;
};

class RgwProvisionService {
public:
  RgwProvisionService(drogon::orm::DbClientPtr db, RgwAdminAdapter rgw)
      : db_(std::move(db)), rgw_(std::move(rgw)) {}

  drogon::Task<std::optional<ProvisionResult>> provisionForUser(
      int64_t userId, const std::string &username, ServiceError *error);
  drogon::Task<std::optional<CurrentCredentialResult>> getCurrentCredentialForUser(
      int64_t userId, ServiceError *error);

private:
  std::optional<std::string> encryptSecret(const std::string &plain,
                                           ServiceError *error);
  std::string maskAccessKey(const std::string &ak) const;
  ServiceError buildRgwServiceError(const RgwCommandError &error) const;
  drogon::Task<void> recordProvisionAudit(int64_t userId, const std::string &target,
                                          const std::string &result,
                                          const Json::Value &detail);

  drogon::orm::DbClientPtr db_;
  RgwAdminAdapter rgw_;
};

} // namespace cloud

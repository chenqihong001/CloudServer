#pragma once

#include "common/ApiResult.h"
#include "common/RgwAdminClient.h"
#include "common/SecretCipher.h"
#include "entity/UserEntity.h"
#include "repository/PolicyCredentialRepository.h"
#include "repository/RgwAccountRepository.h"

#include <drogon/orm/DbClient.h>
#include <drogon/utils/coroutine.h>
#include <json/value.h>

#include <string>
#include <utility>

namespace cloud {

class UserProvisioningService {
public:
  explicit UserProvisioningService(drogon::orm::DbClientPtr db)
      : rgwAccountRepository_(db), policyCredentialRepository_(std::move(db)),
        secretCipher_(SecretCipher::fromEnv()) {}

  drogon::Task<ApiResult<EmptyData>> provisionForUser(const UserEntity &user);
  drogon::Task<ApiResult<Json::Value>> getProvisionStatus(int64_t userId);

private:
  std::string buildTenant(const UserEntity &user) const;
  std::string sanitizeUid(const std::string &username) const;
  static bool extractFirstKeyPair(const Json::Value &json,
                                  std::string *accessKey,
                                  std::string *secretKey);
  drogon::Task<ApiResult<EmptyData>> ensurePolicyCredential(
      int64_t userId,
      const std::string &tenant,
      const std::string &compound,
      const Json::Value *createUserRespJson);

  RgwAdminClient rgwAdminClient_;
  RgwAccountRepository rgwAccountRepository_;
  PolicyCredentialRepository policyCredentialRepository_;
  SecretCipher secretCipher_;
};

} // namespace cloud

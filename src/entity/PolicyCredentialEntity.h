#pragma once

#include <cstdint>
#include <string>

namespace cloud {

struct PolicyCredentialEntity {
  int64_t id = 0;
  int64_t userId = 0;
  std::string tenant;
  std::string rgwUserCompound;
  std::string accessKey;
  std::string secretKeyCipher;
  std::string status;
  std::string createdAt;
  std::string lastRotatedAt;
};

} // namespace cloud

#pragma once

#include <cstdint>
#include <string>

namespace cloud {

struct RgwAccountEntity {
  int64_t id = 0;
  int64_t userId = 0;
  std::string tenant;
  std::string rgwUid;
  std::string rgwUserCompound;
  std::string status;
  std::string lastError;
  std::string lastSyncAt;
};

} // namespace cloud

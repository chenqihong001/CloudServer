#pragma once

#include <cstdint>
#include <string>

namespace cloud {

struct SessionEntity {
  int64_t userId = 0;
  std::string jti;
  std::string refreshTokenHash;
  int64_t expireAtEpochSec = 0;
};

} // namespace cloud

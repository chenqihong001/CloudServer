#pragma once

#include <cstdint>
#include <string>

namespace cloud {

struct AccessKeyEntity {
  int64_t id = 0;
  int64_t userId = 0;
  std::string accessKey;
  std::string status;
  std::string note;
  std::string createdAt;
  std::string lastUsedAt;
  bool deleted = false;
};

} // namespace cloud

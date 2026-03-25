#pragma once

#include <cstdint>
#include <string>

namespace cloud {

struct UserEntity {
  int64_t id = 0;
  std::string email;
  std::string username;
  std::string passwordHash;
  std::string role;
  int status = 1; // 1=active, 0=disabled
  bool emailVerified = false;
};

} // namespace cloud

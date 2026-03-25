#pragma once

#include <string>

namespace cloud {

class PasswordHasher {
public:
  std::string hash(const std::string &plain) const;
  bool verify(const std::string &plain, const std::string &hashText) const;
  bool needsRehash(const std::string &hashText) const;
};

} // namespace cloud

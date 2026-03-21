#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

namespace cloud {

inline std::string toBase36(uint64_t value) {
  static const char *kDigits = "0123456789abcdefghijklmnopqrstuvwxyz";
  if (value == 0) {
    return "0";
  }

  std::string encoded;
  while (value > 0) {
    encoded.push_back(kDigits[value % 36]);
    value /= 36;
  }
  std::reverse(encoded.begin(), encoded.end());
  return encoded;
}

inline std::string buildTenant(uint64_t userId) {
  return "u_" + toBase36(userId);
}

inline std::string buildRgwCompoundUser(const std::string &tenant,
                                        const std::string &uid = "owner") {
  return tenant + "$" + uid;
}

} // namespace cloud

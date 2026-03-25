#include "common/PasswordHasher.h"

#include <openssl/sha.h>

#include <iomanip>
#include <sstream>

namespace cloud {

namespace {

std::string sha256Hex(const std::string &text) {
  unsigned char hash[SHA256_DIGEST_LENGTH];
  SHA256(reinterpret_cast<const unsigned char *>(text.data()), text.size(), hash);

  std::ostringstream oss;
  for (unsigned char c : hash) {
    oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(c);
  }
  return oss.str();
}

} // namespace

std::string PasswordHasher::hash(const std::string &plain) const { return "sha256:" + sha256Hex(plain); }

bool PasswordHasher::verify(const std::string &plain, const std::string &hashText) const {
  if (hashText.rfind("sha256:", 0) == 0) {
    return hash(plain) == hashText;
  }
  return false;
}

bool PasswordHasher::needsRehash(const std::string &hashText) const { return hashText.rfind("sha256:", 0) != 0; }

} // namespace cloud

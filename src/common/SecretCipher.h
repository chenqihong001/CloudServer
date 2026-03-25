#pragma once

#include <array>
#include <optional>
#include <string>

namespace cloud {

class SecretCipher {
public:
  explicit SecretCipher(const std::string &masterKeyText);

  std::string encrypt(const std::string &plainText) const;
  std::optional<std::string> decrypt(const std::string &cipherText) const;

  static SecretCipher fromEnv();

private:
  std::array<unsigned char, 32> key_;
};

} // namespace cloud

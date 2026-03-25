#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace cloud {

struct JwtClaims {
  int64_t userId = 0;
  std::string username;
  std::string role;
  std::string jti;
  int64_t exp = 0;
};

class JwtProvider {
public:
  JwtProvider(std::string secret, std::string issuer) : secret_(std::move(secret)), issuer_(std::move(issuer)) {}

  std::string signAccessToken(const JwtClaims &claims) const;
  std::string signRefreshToken(const JwtClaims &claims) const;

  std::optional<JwtClaims> verify(const std::string &token) const;
  std::optional<JwtClaims> parseClaims(const std::string &token) const;

private:
  std::string secret_;
  std::string issuer_;
};

} // namespace cloud

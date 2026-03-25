#include "common/JwtProvider.h"

#include <jwt-cpp/traits/open-source-parsers-jsoncpp/defaults.h>

#include <chrono>

namespace cloud {

namespace {

int64_t nowEpoch() {
  return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}

std::string sign(const JwtClaims &claims, const std::string &secret, const std::string &issuer, int64_t ttlSec) {
  auto now = std::chrono::system_clock::now();
  auto exp = now + std::chrono::seconds(ttlSec);

  return jwt::create()
      .set_issuer(issuer)
      .set_type("JWT")
      .set_issued_at(now)
      .set_expires_at(exp)
      .set_payload_claim("uid", jwt::claim(std::to_string(claims.userId)))
      .set_payload_claim("username", jwt::claim(claims.username))
      .set_payload_claim("role", jwt::claim(claims.role))
      .set_payload_claim("jti", jwt::claim(claims.jti))
      .sign(jwt::algorithm::hs256{secret});
}

} // namespace

std::string JwtProvider::signAccessToken(const JwtClaims &claims) const { return sign(claims, secret_, issuer_, 3600); }

std::string JwtProvider::signRefreshToken(const JwtClaims &claims) const { return sign(claims, secret_, issuer_, 3600 * 24 * 7); }

std::optional<JwtClaims> JwtProvider::parseClaims(const std::string &token) const {
  try {
    auto decoded = jwt::decode(token);
    JwtClaims claims;

    claims.userId = std::stoll(decoded.get_payload_claim("uid").as_string());
    claims.username = decoded.get_payload_claim("username").as_string();
    claims.role = decoded.get_payload_claim("role").as_string();
    claims.jti = decoded.get_payload_claim("jti").as_string();
    claims.exp = static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(decoded.get_expires_at().time_since_epoch()).count());
    return claims;
  } catch (...) {
    return std::nullopt;
  }
}

std::optional<JwtClaims> JwtProvider::verify(const std::string &token) const {
  try {
    auto decoded = jwt::decode(token);
    auto verifier = jwt::verify().allow_algorithm(jwt::algorithm::hs256{secret_}).with_issuer(issuer_);
    verifier.verify(decoded);

    auto claims = parseClaims(token);
    if (!claims.has_value()) {
      return std::nullopt;
    }

    if (claims->exp < nowEpoch()) {
      return std::nullopt;
    }
    return claims;
  } catch (...) {
    return std::nullopt;
  }
}

} // namespace cloud

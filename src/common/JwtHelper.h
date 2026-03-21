#pragma once
#include <chrono>
#include <jwt-cpp/jwt.h>
#include <jwt-cpp/traits/open-source-parsers-jsoncpp/traits.h>
#include <string>

namespace cloud {
using json_trait = jwt::traits::open_source_parsers_jsoncpp;

struct JwtClaims {
  int64_t userId;
  std::string username;
};

inline std::string issueJwt(int64_t userId, const std::string &username,
                            const std::string &secret, int expiresSec) {
  auto token = jwt::create<json_trait>()
                   .set_type("JWT")
                   .set_issuer("cloudserver")
                   .set_payload_claim("uid",
                                      jwt::basic_claim<json_trait>(std::to_string(userId)))
                   .set_payload_claim("uname", jwt::basic_claim<json_trait>(username))
                   .set_expires_at(std::chrono::system_clock::now() +
                                   std::chrono::seconds(expiresSec))
                   .sign(jwt::algorithm::hs256{secret});
  return token;
}
inline bool verifyJwt(const std::string &token, const std::string &secret, JwtClaims &outClaims) {
  try {
    auto decoded = jwt::decode<json_trait>(token);
    auto verifier = jwt::verify<json_trait>().allow_algorithm(jwt::algorithm::hs256{secret}).with_issuer("cloudserver");
    // HMAC-SHA256 对称加密算法
    verifier.verify(decoded);
    outClaims.userId = std::stoll(decoded.get_payload_claim("uid").as_string());
    outClaims.username = decoded.get_payload_claim("uname").as_string();
    return true;
  } catch (...) {
    return false;
  }
}

} // namespace cloud

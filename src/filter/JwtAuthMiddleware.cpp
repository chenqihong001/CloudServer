#include "filter/JwtAuthMiddleware.h"

#include "common/HttpResponseUtils.h"

#include <cstdlib>

namespace cloud {

namespace {

std::string envOrDefault(const char *key, const char *defaultValue) {
  const char *v = std::getenv(key);
  if (v == nullptr || *v == '\0') {
    return defaultValue;
  }
  return v;
}

} // namespace

JwtAuthMiddleware::JwtAuthMiddleware()
    : jwtProvider_(envOrDefault("CLOUDOSS_JWT_SECRET", "cloudoss-dev-secret"),
                   envOrDefault("CLOUDOSS_JWT_ISSUER", "cloudoss")) {}

void JwtAuthMiddleware::doFilter(const drogon::HttpRequestPtr &req,
                                 drogon::FilterCallback &&fcb,
                                 drogon::FilterChainCallback &&fccb) {
  const auto authHeader = req->getHeader("Authorization");
  constexpr std::string_view bearerPrefix = "Bearer ";
  if (authHeader.size() <= bearerPrefix.size() ||
      authHeader.compare(0, bearerPrefix.size(), bearerPrefix) != 0) {
    fcb(makeErrorResponse(
        makeServiceError(ErrorCode::kUnauthorized, "missing bearer token")));
    return;
  }

  const auto token = authHeader.substr(bearerPrefix.size());
  auto claims = jwtProvider_.verify(token);
  if (!claims.has_value()) {
    fcb(makeErrorResponse(
        makeServiceError(ErrorCode::kUnauthorized, "invalid token")));
    return;
  }

  req->attributes()->insert("user_id", claims->userId);
  req->attributes()->insert("username", claims->username);
  req->attributes()->insert("role", claims->role);
  req->attributes()->insert("token_jti", claims->jti);

  fccb();
}

} // namespace cloud


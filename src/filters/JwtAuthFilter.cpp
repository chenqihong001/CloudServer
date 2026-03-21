#include "filters/JwtAuthFilter.h"
#include "common/ApiResponse.h"
#include "common/AppConfig.h"
#include "common/JwtHelper.h"

namespace cloud {

void JwtAuthFilter::doFilter(const drogon::HttpRequestPtr &req, drogon::FilterCallback &&fcb,
                             drogon::FilterChainCallback &&fccb) {
  const auto auth = req->getHeader("Authorization");
  if (auth.rfind("Bearer ", 0) != 0) {
    fcb(makeErr(ErrorCode::kTokenMissing));
    return;
  }
  const auto token = auth.substr(7);
  const auto secret = getJwtSecret();
  JwtClaims claims{};
  if (!verifyJwt(token, secret, claims)) {
    fcb(makeErr(ErrorCode::kTokenInvalid));
    return;
  }

  req->attributes()->insert("user_id", claims.userId);
  req->attributes()->insert("username", claims.username);
  fccb();
}

} // namespace cloud

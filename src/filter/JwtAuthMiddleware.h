#pragma once

#include "common/JwtProvider.h"

#include <drogon/HttpFilter.h>

namespace cloud {

class JwtAuthMiddleware : public drogon::HttpFilter<JwtAuthMiddleware> {
public:
  JwtAuthMiddleware();

  void doFilter(const drogon::HttpRequestPtr &req, drogon::FilterCallback &&fcb, drogon::FilterChainCallback &&fccb) override;

private:
  JwtProvider jwtProvider_;
};

} // namespace cloud

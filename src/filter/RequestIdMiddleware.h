#pragma once

#include <drogon/HttpFilter.h>

namespace cloud {

class RequestIdMiddleware : public drogon::HttpFilter<RequestIdMiddleware> {
public:
  void doFilter(const drogon::HttpRequestPtr &req,
                drogon::FilterCallback &&fcb,
                drogon::FilterChainCallback &&fccb) override;
};

} // namespace cloud


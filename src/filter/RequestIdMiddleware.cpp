#include "filter/RequestIdMiddleware.h"

#include <drogon/utils/Utilities.h>

namespace cloud {

void RequestIdMiddleware::doFilter(const drogon::HttpRequestPtr &req,
                                   drogon::FilterCallback &&fcb,
                                   drogon::FilterChainCallback &&fccb) {
  (void)fcb;
  std::string requestId = req->getHeader("X-Request-Id");
  if (requestId.empty()) {
    requestId = drogon::utils::getUuid();
  }

  req->attributes()->insert("request_id", std::move(requestId));
  fccb();
}

} // namespace cloud


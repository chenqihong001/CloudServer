#pragma once

#include <drogon/HttpRequest.h>

#include <optional>

namespace cloud {

inline std::optional<int64_t> getCurrentUserId(const drogon::HttpRequestPtr &req) {
  try {
    return req->attributes()->get<int64_t>("user_id");
  } catch (...) {
    return std::nullopt;
  }
}

} // namespace cloud

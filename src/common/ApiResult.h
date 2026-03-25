#pragma once

#include "common/ErrorCode.h"

#include <optional>
#include <utility>

namespace cloud {

template <typename T> struct ApiResult {
  std::optional<T> data;
  std::optional<ServiceError> error;

  static ApiResult<T> success(T value) {
    ApiResult<T> out;
    out.data = std::move(value);
    return out;
  }

  static ApiResult<T> failure(ServiceError err) {
    ApiResult<T> out;
    out.error = std::move(err);
    return out;
  }

  bool ok() const { return data.has_value(); }
};

struct EmptyData {};

} // namespace cloud

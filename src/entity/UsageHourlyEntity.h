#pragma once

#include <cstdint>
#include <string>

namespace cloud {

struct UsageHourlyEntity {
  int64_t userId = 0;
  std::string bucketName;
  std::string hour;
  int64_t requests = 0;
  int64_t successRequests = 0;
  int64_t failedRequests = 0;
  int64_t uploadBytes = 0;
  int64_t downloadBytes = 0;
};

} // namespace cloud

#pragma once

#include <cstdint>
#include <string>

#include <json/value.h>

namespace cloud {

struct AuditLogEntity {
  int64_t id = 0;
  int64_t userId = 0;
  std::string action;
  std::string target;
  std::string result;
  std::string requestId;
  std::string ip;
  Json::Value detail;
  std::string createdAt;
};

} // namespace cloud

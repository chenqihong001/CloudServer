#pragma once

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>

namespace cloud {

inline int64_t nowEpochSeconds() {
  return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}

inline std::string nowDateTimeText() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t t = std::chrono::system_clock::to_time_t(now);

  std::tm tmValue{};
#if defined(_WIN32)
  localtime_s(&tmValue, &t);
#else
  localtime_r(&t, &tmValue);
#endif

  std::ostringstream oss;
  oss << std::put_time(&tmValue, "%Y-%m-%d %H:%M:%S");
  return oss.str();
}

} // namespace cloud

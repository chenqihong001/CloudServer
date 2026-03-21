#include "services/UsageAutoSyncScheduler.h"

#include <drogon/drogon.h>

#include <filesystem>
#include <string>

namespace {

std::string resolveConfigPath() {
  static const char *kCandidates[] = {"config.json", "../config.json"};
  for (const auto *candidate : kCandidates) {
    if (std::filesystem::exists(candidate)) {
      return candidate;
    }
  }
  return "config.json";
}

} // namespace

int main() {
  auto configPath = resolveConfigPath();
  drogon::app().loadConfigFile(configPath);
  drogon::app().addListener("0.0.0.0", 5566);
  cloud::registerUsageAutoSyncScheduler();
  drogon::app().run();
  return 0;
}

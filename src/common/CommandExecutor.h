#pragma once

#include <json/value.h>

#include <string>
#include <vector>

namespace cloud {

struct CommandResult {
  int exitCode = -1;
  std::string output;
};

class CommandExecutor {
public:
  static bool validateArgs(const std::vector<std::string> &args);
  static std::string redactSecrets(const std::string &text);

  static CommandResult executeText(const std::vector<std::string> &args);
  static CommandResult executeWithRetry(const std::vector<std::string> &args, int retryCount);
  static CommandResult executeJson(const std::vector<std::string> &args, Json::Value *jsonOut, std::string *parseError);

private:
  static std::string shellEscape(const std::string &arg);
};

} // namespace cloud

#include "common/CommandExecutor.h"

#include <json/reader.h>

#include <array>
#include <cstdio>
#include <sstream>

namespace cloud {

bool CommandExecutor::validateArgs(const std::vector<std::string> &args) {
  for (const auto &arg : args) {
    if (arg.find('\n') != std::string::npos || arg.find('\r') != std::string::npos) {
      return false;
    }
  }
  return true;
}

std::string CommandExecutor::redactSecrets(const std::string &text) {
  std::string out = text;
  const std::vector<std::string> tokens = {"secret", "password", "passwd", "token"};
  for (const auto &token : tokens) {
    auto pos = out.find(token);
    while (pos != std::string::npos) {
      auto end = std::min(out.size(), pos + token.size() + 12);
      out.replace(pos, end - pos, token + "=***");
      pos = out.find(token, pos + token.size());
    }
  }
  return out;
}

std::string CommandExecutor::shellEscape(const std::string &arg) {
  std::string escaped = "'";
  for (char c : arg) {
    if (c == '\'') {
      escaped += "'\\''";
    } else {
      escaped += c;
    }
  }
  escaped += "'";
  return escaped;
}

CommandResult CommandExecutor::executeText(const std::vector<std::string> &args) {
  if (args.empty() || !validateArgs(args)) {
    return CommandResult{.exitCode = -1, .output = "invalid command args"};
  }

  std::ostringstream cmd;
  for (size_t i = 0; i < args.size(); ++i) {
    if (i > 0) {
      cmd << ' ';
    }
    cmd << shellEscape(args[i]);
  }
  cmd << " 2>&1";

  auto *pipe = popen(cmd.str().c_str(), "r");
  if (!pipe) {
    return CommandResult{.exitCode = -1, .output = "popen failed"};
  }

  std::array<char, 4096> buffer{};
  std::string output;
  while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
    output.append(buffer.data());
  }

  int status = pclose(pipe);
  int exitCode = status;
#ifdef WEXITSTATUS
  if (status >= 0) {
    exitCode = WEXITSTATUS(status);
  }
#endif

  return CommandResult{.exitCode = exitCode, .output = std::move(output)};
}

CommandResult CommandExecutor::executeWithRetry(const std::vector<std::string> &args, int retryCount) {
  CommandResult result;
  for (int i = 0; i <= retryCount; ++i) {
    result = executeText(args);
    if (result.exitCode == 0) {
      return result;
    }
  }
  return result;
}

CommandResult CommandExecutor::executeJson(const std::vector<std::string> &args, Json::Value *jsonOut, std::string *parseError) {
  auto result = executeText(args);
  if (result.exitCode != 0) {
    return result;
  }

  Json::CharReaderBuilder builder;
  JSONCPP_STRING errs;
  Json::Value root;
  const auto *begin = result.output.data();
  const auto *end = begin + result.output.size();
  std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
  if (!reader->parse(begin, end, &root, &errs)) {
    if (parseError) {
      *parseError = errs;
    }
    return CommandResult{.exitCode = -2, .output = result.output};
  }

  if (jsonOut) {
    *jsonOut = std::move(root);
  }
  return result;
}

} // namespace cloud

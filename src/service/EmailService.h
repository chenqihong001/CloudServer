#pragma once

#include "common/ApiResult.h"

#include <drogon/utils/coroutine.h>

#include <string>
#include <utility>

namespace cloud {

class EmailService {
public:
  EmailService();

  bool enabled() const { return !apiUrl_.empty(); }

  drogon::Task<ApiResult<EmptyData>> sendVerificationCode(const std::string &toEmail, const std::string &code);
  drogon::Task<ApiResult<EmptyData>> sendPasswordResetCode(const std::string &toEmail, const std::string &code);

private:
  drogon::Task<ApiResult<EmptyData>> sendTextEmail(const std::string &toEmail, const std::string &subject, const std::string &text);

  static std::pair<std::string, std::string> splitHostAndPath(const std::string &url);

  std::string apiUrl_;
  std::string apiToken_;
  std::string fromAddress_;
  std::string subjectPrefix_;
  double timeoutSec_{5.0};
};

} // namespace cloud

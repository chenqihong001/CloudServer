#include "service/EmailService.h"

#include <drogon/HttpClient.h>
#include <drogon/drogon.h>
#include <json/value.h>

#include <cctype>
#include <cstdlib>
#include <exception>
#include <string>

namespace cloud {

namespace {

std::string envOrDefault(const char *key, const char *defaultValue) {
  const char *v = std::getenv(key);
  if (v == nullptr || *v == '\0') {
    return defaultValue;
  }
  return v;
}

double envDouble(const char *key, double defaultValue) {
  const char *v = std::getenv(key);
  if (v == nullptr || *v == '\0') {
    return defaultValue;
  }
  try {
    return std::stod(v);
  } catch (...) {
    return defaultValue;
  }
}

std::string trimCopy(const std::string &text) {
  size_t begin = 0;
  while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
    ++begin;
  }

  size_t end = text.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return text.substr(begin, end - begin);
}

bool is2xxStatus(const drogon::HttpStatusCode status) {
  const auto code = static_cast<int>(status);
  return code >= 200 && code < 300;
}

} // namespace

EmailService::EmailService()
    : apiUrl_(trimCopy(envOrDefault("CLOUDOSS_EMAIL_API_URL", ""))), apiToken_(envOrDefault("CLOUDOSS_EMAIL_API_TOKEN", "")),
      fromAddress_(envOrDefault("CLOUDOSS_EMAIL_FROM", "noreply@cloudoss.local")),
      subjectPrefix_(envOrDefault("CLOUDOSS_EMAIL_SUBJECT_PREFIX", "[CloudOSS] ")), timeoutSec_(envDouble("CLOUDOSS_EMAIL_TIMEOUT_SEC", 5.0)) {}

std::pair<std::string, std::string> EmailService::splitHostAndPath(const std::string &url) {
  // HttpClient expects base host in `newHttpClient(host)` and path in request.
  if (url.empty()) {
    return {"", ""};
  }

  const auto schemePos = url.find("://");
  if (schemePos == std::string::npos) {
    return {"", ""};
  }

  const auto hostEnd = url.find('/', schemePos + 3);
  if (hostEnd == std::string::npos) {
    return {url, "/"};
  }

  auto host = url.substr(0, hostEnd);
  auto path = url.substr(hostEnd);
  if (path.empty()) {
    path = "/";
  }
  return {std::move(host), std::move(path)};
}

drogon::Task<ApiResult<EmptyData>> EmailService::sendVerificationCode(const std::string &toEmail, const std::string &code) {
  const auto subject = subjectPrefix_ + "邮箱验证码";
  const auto body = "您的验证码为: " + code + "。有效期 10 分钟。";
  co_return co_await sendTextEmail(toEmail, subject, body);
}

drogon::Task<ApiResult<EmptyData>> EmailService::sendPasswordResetCode(const std::string &toEmail, const std::string &code) {
  const auto subject = subjectPrefix_ + "重置密码验证码";
  const auto body = "您的重置验证码为: " + code + "。若非本人操作请忽略此邮件。";
  co_return co_await sendTextEmail(toEmail, subject, body);
}

drogon::Task<ApiResult<EmptyData>> EmailService::sendTextEmail(const std::string &toEmail, const std::string &subject, const std::string &text) {
  if (toEmail.empty()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kBadRequest, "receiver email is empty"));
  }

  // MVP compatibility: if mail gateway is not configured, keep previous behavior.
  if (!enabled()) {
    LOG_WARN << "Email service disabled because CLOUDOSS_EMAIL_API_URL is empty";
    co_return ApiResult<EmptyData>::success(EmptyData{});
  }

  const auto [host, path] = splitHostAndPath(apiUrl_);
  if (host.empty() || path.empty()) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kInternalError, "invalid CLOUDOSS_EMAIL_API_URL"));
  }

  Json::Value payload;
  payload["from"] = fromAddress_;
  payload["to"] = toEmail;
  payload["subject"] = subject;
  payload["text"] = text;

  auto req = drogon::HttpRequest::newHttpJsonRequest(payload);
  req->setMethod(drogon::Post);
  req->setPath(path);
  req->addHeader("Content-Type", "application/json");
  if (!apiToken_.empty()) {
    req->addHeader("Authorization", "Bearer " + apiToken_);
  }

  try {
    auto client = drogon::HttpClient::newHttpClient(host);
    auto resp = co_await client->sendRequestCoro(std::move(req), timeoutSec_);
    if (!resp) {
      co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kInternalError, "email request no response"));
    }

    if (!is2xxStatus(resp->getStatusCode())) {
      std::string body(resp->body());
      if (body.size() > 256) {
        body.resize(256);
      }
      co_return ApiResult<EmptyData>::failure(
          makeServiceError(ErrorCode::kInternalError,
                           "email gateway rejected request, status=" + std::to_string(static_cast<int>(resp->getStatusCode())) + ", body=" + body));
    }
  } catch (const drogon::HttpException &ex) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kInternalError, std::string("email gateway request failed: ") + ex.what()));
  } catch (const std::exception &ex) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kInternalError, std::string("email send failed: ") + ex.what()));
  } catch (...) {
    co_return ApiResult<EmptyData>::failure(makeServiceError(ErrorCode::kInternalError, "email send failed"));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

} // namespace cloud

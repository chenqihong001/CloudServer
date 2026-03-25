#include "controller/AuthController.h"

#include "common/HttpResponseUtils.h"

#include <json/value.h>

namespace cloud {

namespace {

std::string readString(const Json::Value &json, const char *key) {
  if (!json.isMember(key) || !json[key].isString()) {
    return "";
  }
  return json[key].asString();
}

} // namespace

AuthController::AuthController() : authService_(drogon::app().getDbClient("default"), drogon::app().getRedisClient("default")) {}

drogon::Task<> AuthController::postRegister(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await authService_.registerUser(readString(*jsonPtr, "email"), readString(*jsonPtr, "username"), readString(*jsonPtr, "password"),
                                                   req->peerAddr().toIp());
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> AuthController::postVerifyEmail(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await authService_.verifyEmail(readString(*jsonPtr, "email"), readString(*jsonPtr, "code"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> AuthController::postLogin(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await authService_.login(readString(*jsonPtr, "identity"), readString(*jsonPtr, "password"), req->peerAddr().toIp(),
                                            req->getHeader("User-Agent"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> AuthController::postRefreshToken(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await authService_.refreshToken(readString(*jsonPtr, "refresh_token"), req->peerAddr().toIp(), req->getHeader("User-Agent"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> AuthController::postLogout(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();

  std::string refreshToken;
  if (jsonPtr != nullptr) {
    refreshToken = readString(*jsonPtr, "refresh_token");
  }

  std::string accessToken;
  const auto authHeader = req->getHeader("Authorization");
  constexpr std::string_view bearerPrefix = "Bearer ";
  if (authHeader.size() > bearerPrefix.size() && authHeader.compare(0, bearerPrefix.size(), bearerPrefix) == 0) {
    accessToken = authHeader.substr(bearerPrefix.size());
  }

  auto result = co_await authService_.logout(accessToken, refreshToken);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> AuthController::postResendCode(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await authService_.resendCode(readString(*jsonPtr, "email"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> AuthController::postForgotPassword(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await authService_.forgotPassword(readString(*jsonPtr, "email"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

} // namespace cloud

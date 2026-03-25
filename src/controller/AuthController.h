#pragma once

#include "service/AuthService.h"

#include <drogon/HttpController.h>
#include <drogon/drogon.h>

#include <functional>

namespace cloud {

class AuthController : public drogon::HttpController<AuthController> {
public:
  AuthController();

  METHOD_LIST_BEGIN
  ADD_METHOD_TO(AuthController::postRegister, "/api/v1/auth/register", drogon::Post, "cloud::RequestIdMiddleware");
  ADD_METHOD_TO(AuthController::postVerifyEmail, "/api/v1/auth/verify-email", drogon::Post, "cloud::RequestIdMiddleware");
  ADD_METHOD_TO(AuthController::postLogin, "/api/v1/auth/login", drogon::Post, "cloud::RequestIdMiddleware");
  ADD_METHOD_TO(AuthController::postRefreshToken, "/api/v1/auth/refresh-token", drogon::Post, "cloud::RequestIdMiddleware");
  ADD_METHOD_TO(AuthController::postLogout, "/api/v1/auth/logout", drogon::Post, "cloud::RequestIdMiddleware");
  ADD_METHOD_TO(AuthController::postResendCode, "/api/v1/auth/resend-code", drogon::Post, "cloud::RequestIdMiddleware");
  ADD_METHOD_TO(AuthController::postForgotPassword, "/api/v1/auth/forgot-password", drogon::Post, "cloud::RequestIdMiddleware");
  METHOD_LIST_END

  drogon::Task<> postRegister(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> postVerifyEmail(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> postLogin(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> postRefreshToken(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> postLogout(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> postResendCode(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> postForgotPassword(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);

private:
  AuthService authService_;
};

} // namespace cloud

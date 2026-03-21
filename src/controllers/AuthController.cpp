#include "AuthController.h"
#include "common/ApiResponse.h"
#include "common/AppConfig.h"
#include "common/JwtHelper.h"
#include "services/AuthService.h"

#include <drogon/drogon.h>
#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <drogon/HttpTypes.h>
#include <drogon/utils/coroutine.h>
#include <functional>
#include <trantor/utils/Logger.h>

namespace cloud {

drogon::Task<> AuthController::login(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  auto json = req->getJsonObject();
  try {
    if (!json || !json->isMember("username") || !json->isMember("password")) {
      cb(makeErr(ErrorCode::kBadRequest, "username/password required"));
      co_return;
    }

    const std::string username = (*json)["username"].asString();
    const std::string password = (*json)["password"].asString();
    if (username.empty() || password.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "username/password required"));
      co_return;
    }

    AuthService authService(drogon::app().getDbClient("default"));
    auto loginResult = co_await authService.login(username, password);
    if (!loginResult.ok()) {
      cb(makeErr(loginResult.error.value_or(makeServiceError(ErrorCode::kInternalError))));
      co_return;
    }

    const auto jwtSecret = getJwtSecret();
    const auto expiresIn = getJwtExpiresIn();
    auto token =
        issueJwt(loginResult.user->id, loginResult.user->username, jwtSecret, expiresIn);

    Json::Value data;
    data["token"] = token;
    data["expires_in"] = expiresIn;
    data["user"]["id"] = static_cast<Json::Int64>(loginResult.user->id);
    data["user"]["username"] = loginResult.user->username;
    data["user"]["role"] = loginResult.user->role;
    data["user"]["bootstrap"] = loginResult.user->bootstrap;
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "auth login failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

} // namespace cloud

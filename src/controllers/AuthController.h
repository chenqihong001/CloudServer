#pragma once
#include <drogon/HttpController.h>

namespace cloud {

/**
 * @brief 认证相关接口。
 */
class AuthController : public drogon::HttpController<AuthController> {
public:
  METHOD_LIST_BEGIN
  ADD_METHOD_TO(AuthController::login, "/api/v1/auth/login", drogon::Post);
  METHOD_LIST_END

  /**
   * @brief 用户登录并签发 JWT。
   *
   * 请求体：
   * {
   *   "username": "admin",
   *   "password": "admin123"
   * }
   */
  drogon::Task<> login(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);
};

} // namespace cloud

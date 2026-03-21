#pragma once
#include <drogon/HttpController.h>
#include <drogon/HttpResponse.h>
#include <functional>

namespace cloud {

/**
 * @brief 凭证管理接口。
 */
class CredentialController : public drogon::HttpController<CredentialController> {
public:
  METHOD_LIST_BEGIN
  ADD_METHOD_TO(CredentialController::provision, "/api/v1/credentials/provision",
                drogon::Post, "cloud::JwtAuthFilter");
  ADD_METHOD_TO(CredentialController::current, "/api/v1/credentials/current", drogon::Get,
                "cloud::JwtAuthFilter");
  METHOD_LIST_END

  /**
   * @brief 为当前登录用户开通或复用 RGW tenant-user 凭证。
   *
   * 说明：
   * 1. 首次开通时返回明文 `secret_key`（仅返回一次）。
   * 2. 已存在有效凭证时复用当前 AK，`secret_key` 为空字符串。
   */
  drogon::Task<> provision(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);

  /**
   * @brief 获取当前用户的 tenant-user 标识与脱敏 Access Key。
   */
  drogon::Task<> current(
      drogon::HttpRequestPtr req,
      std::function<void(const drogon::HttpResponsePtr &)> cb);
};

} // namespace cloud

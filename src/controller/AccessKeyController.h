#pragma once

#include "service/AccessKeyService.h"

#include <drogon/HttpController.h>
#include <drogon/drogon.h>

#include <functional>

namespace cloud {

class AccessKeyController : public drogon::HttpController<AccessKeyController> {
public:
  AccessKeyController();

  METHOD_LIST_BEGIN
  ADD_METHOD_TO(AccessKeyController::listKeys, "/api/v1/access-keys", drogon::Get, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(AccessKeyController::createKey, "/api/v1/access-keys", drogon::Post, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(AccessKeyController::disableKey, "/api/v1/access-keys/disable", drogon::Post, "cloud::RequestIdMiddleware",
                "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(AccessKeyController::deleteKey, "/api/v1/access-keys", drogon::Delete, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  ADD_METHOD_TO(AccessKeyController::rotateKey, "/api/v1/access-keys/rotate", drogon::Post, "cloud::RequestIdMiddleware", "cloud::JwtAuthMiddleware");
  METHOD_LIST_END

  drogon::Task<> listKeys(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> createKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> disableKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> deleteKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);
  drogon::Task<> rotateKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback);

private:
  AccessKeyService accessKeyService_;
};

} // namespace cloud

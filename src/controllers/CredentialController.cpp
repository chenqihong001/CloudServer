#include "CredentialController.h"
#include "common/ApiResponse.h"
#include "services/RgwProvisionService.h"
#include <drogon/drogon.h>
#include <drogon/HttpRequest.h>
#include <trantor/utils/Logger.h>
namespace cloud {

drogon::Task<> CredentialController::provision(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    auto userId = req->attributes()->get<int64_t>("user_id");
    auto username = req->attributes()->get<std::string>("username");

    auto db = drogon::app().getDbClient("default");
    RgwProvisionService svc(db, RgwAdminAdapter("radosgw-admin"));
    ServiceError error = makeServiceError(ErrorCode::kInternalError);
    auto r = co_await svc.provisionForUser(userId, username, &error);
    if (!r.has_value()) {
      cb(makeErr(error));
      co_return;
    }

    Json::Value data;
    data["tenant"] = r->tenant;
    data["rgw_uid"] = r->rgwUid;
    data["rgw_user"] = r->rgwUser;
    data["access_key"] = r->accessKey;
    data["secret_key"] = r->secretReturned ? r->secretKey : "";
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "credential provision failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

drogon::Task<> CredentialController::current(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    auto userId = req->attributes()->get<int64_t>("user_id");
    LOG_INFO << "request current credential for user_id=" << userId;
    auto db = drogon::app().getDbClient("default");
    RgwProvisionService svc(db, RgwAdminAdapter("radosgw-admin"));
    ServiceError error = makeServiceError(ErrorCode::kInternalError);
    auto current = co_await svc.getCurrentCredentialForUser(userId, &error);
    if (!current.has_value()) {
      cb(makeErr(error));
      co_return;
    }

    Json::Value data;
    data["tenant"] = current->tenant;
    data["rgw_uid"] = current->rgwUid;
    data["rgw_user"] = current->rgwUser;
    data["access_key_masked"] = current->accessKeyMasked;
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "credential current failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

} // namespace cloud

#include "controller/AccessKeyController.h"

#include "common/AuthContextUtils.h"
#include "common/HttpResponseUtils.h"

namespace cloud {

namespace {

std::string readString(const Json::Value &json, const char *key) {
  if (!json.isMember(key) || !json[key].isString()) {
    return "";
  }
  return json[key].asString();
}

} // namespace

AccessKeyController::AccessKeyController() : accessKeyService_(drogon::app().getDbClient("default")) {}

drogon::Task<> AccessKeyController::listKeys(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto result = co_await accessKeyService_.listKeys(*userId);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> AccessKeyController::createKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto jsonPtr = req->getJsonObject();
  std::string note;
  if (jsonPtr) {
    note = readString(*jsonPtr, "note");
  }

  auto result = co_await accessKeyService_.createKey(*userId, note);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

drogon::Task<> AccessKeyController::disableKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await accessKeyService_.disableKey(*userId, readString(*jsonPtr, "access_key"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> AccessKeyController::deleteKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  std::string accessKey;
  auto jsonPtr = req->getJsonObject();
  if (jsonPtr) {
    accessKey = readString(*jsonPtr, "access_key");
  }
  if (accessKey.empty()) {
    accessKey = req->getParameter("access_key");
  }

  auto result = co_await accessKeyService_.deleteKey(*userId, accessKey);
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(Json::objectValue));
  co_return;
}

drogon::Task<> AccessKeyController::rotateKey(drogon::HttpRequestPtr req, std::function<void(const drogon::HttpResponsePtr &)> callback) {
  auto userId = getCurrentUserId(req);
  if (!userId.has_value()) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kUnauthorized, "unauthorized")));
    co_return;
  }

  auto jsonPtr = req->getJsonObject();
  if (!jsonPtr) {
    callback(makeErrorResponse(makeServiceError(ErrorCode::kBadRequest, "invalid json body")));
    co_return;
  }

  auto result = co_await accessKeyService_.rotateKey(*userId, readString(*jsonPtr, "access_key"), readString(*jsonPtr, "note"));
  if (!result.ok()) {
    callback(makeErrorResponse(*result.error));
    co_return;
  }

  callback(makeJsonResponse(*result.data));
  co_return;
}

} // namespace cloud

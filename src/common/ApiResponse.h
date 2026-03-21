#pragma once
#include "common/ErrorCode.h"

#include <drogon/HttpResponse.h>
#include <drogon/HttpTypes.h>
#include <drogon/drogon.h>
#include <json/value.h>
namespace cloud {

// 1xx 信息性状态码
// 2xx 成功状态码
// 3xx 重定向状态码
// 4xx 客户端错误
// 5xx 服务器错误

inline drogon::HttpResponsePtr makeOk(const Json::Value &data) {
  Json::Value body;
  body["code"] = 0;
  body["message"] = "OK";
  body["data"] = data;
  auto resp = drogon::HttpResponse::newHttpJsonResponse(body);
  resp->setStatusCode(drogon::k200OK);
  return resp;
}

inline drogon::HttpResponsePtr makeErr(int code, const std::string &msg, drogon::HttpStatusCode status = drogon::k400BadRequest) {
  Json::Value body;
  body["code"] = code;
  body["message"] = msg;
  body["data"] = Json::nullValue;
  auto resp = drogon::HttpResponse::newHttpJsonResponse(body);
  resp->setStatusCode(status);
  return resp;
}

inline drogon::HttpResponsePtr makeErr(ErrorCode code, const std::string &msg = {}) {
  const auto finalMessage = msg.empty() ? defaultErrorMessage(code) : msg;
  return makeErr(toErrorValue(code), finalMessage, defaultHttpStatus(code));
}

inline drogon::HttpResponsePtr makeErr(const ServiceError &error) {
  return makeErr(toErrorValue(error.code), error.message, error.status);
}

} // namespace cloud

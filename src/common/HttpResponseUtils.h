#pragma once

#include "common/ErrorCode.h"

#include <drogon/HttpResponse.h>
#include <json/value.h>

namespace cloud {

inline drogon::HttpResponsePtr makeJsonResponse(const Json::Value &data) {
  Json::Value body;
  body["code"] = 0;
  body["message"] = "ok";
  body["data"] = data;
  auto resp = drogon::HttpResponse::newHttpJsonResponse(body);
  resp->setStatusCode(drogon::k200OK);
  return resp;
}

inline drogon::HttpResponsePtr makeErrorResponse(const ServiceError &error) {
  Json::Value body;
  body["code"] = static_cast<int>(error.code);
  body["message"] = error.message;
  body["data"] = Json::nullValue;
  auto resp = drogon::HttpResponse::newHttpJsonResponse(body);
  resp->setStatusCode(drogon::k200OK);
  return resp;
}

} // namespace cloud

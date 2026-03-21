#include "controllers/BucketController.h"

#include "common/ApiResponse.h"
#include "services/BucketService.h"

#include <drogon/drogon.h>
#include <trantor/utils/Logger.h>

namespace cloud {

namespace {

int parseMaxKeys(const std::string &value, bool *ok) {
  if (ok) {
    *ok = true;
  }
  if (value.empty()) {
    return 100;
  }

  try {
    int parsed = std::stoi(value);
    if (parsed < 1 || parsed > 1000) {
      if (ok) {
        *ok = false;
      }
      return 100;
    }
    return parsed;
  } catch (...) {
    if (ok) {
      *ok = false;
    }
    return 100;
  }
}

} // namespace

drogon::Task<> BucketController::listBuckets(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    const auto userId = req->attributes()->get<int64_t>("user_id");

    BucketService bucketService(drogon::app().getDbClient("default"),
                                RgwAdminAdapter("radosgw-admin"));
    ServiceError error = makeServiceError(ErrorCode::kInternalError);
    auto bucketResult = co_await bucketService.listBucketsForUser(userId, &error);
    if (!bucketResult.has_value()) {
      cb(makeErr(error));
      co_return;
    }

    Json::Value data;
    Json::Value bucketArray(Json::arrayValue);
    for (const auto &bucket : bucketResult->buckets) {
      Json::Value item;
      item["name"] = bucket.name;
      item["tenant"] = bucket.tenant;
      bucketArray.append(item);
    }
    data["buckets"] = bucketArray;
    data["count"] = static_cast<Json::Int64>(bucketResult->buckets.size());
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "bucket list failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

drogon::Task<> BucketController::listObjects(
    drogon::HttpRequestPtr req,
    std::function<void(const drogon::HttpResponsePtr &)> cb) {
  try {
    const auto userId = req->attributes()->get<int64_t>("user_id");
    const auto bucket = req->getParameter("bucket");
    const auto marker = req->getParameter("marker");

    if (bucket.empty()) {
      cb(makeErr(ErrorCode::kBadRequest, "bucket query required"));
      co_return;
    }

    bool maxKeysValid = true;
    const auto maxKeys =
        parseMaxKeys(req->getParameter("max_keys"), &maxKeysValid);
    if (!maxKeysValid) {
      cb(makeErr(ErrorCode::kBadRequest,
                 "max_keys must be an integer between 1 and 1000"));
      co_return;
    }

    BucketService bucketService(drogon::app().getDbClient("default"),
                                RgwAdminAdapter("radosgw-admin"));
    ServiceError error = makeServiceError(ErrorCode::kInternalError);
    auto objectResult = co_await bucketService.listObjectsForUser(
        userId, bucket, maxKeys, marker, &error);
    if (!objectResult.has_value()) {
      cb(makeErr(error));
      co_return;
    }

    Json::Value data;
    data["bucket"] = objectResult->bucket;
    data["truncated"] = objectResult->truncated;
    data["next_marker"] = objectResult->nextMarker;

    Json::Value objectArray(Json::arrayValue);
    for (const auto &object : objectResult->objects) {
      Json::Value item;
      item["key"] = object.key;
      item["size"] = static_cast<Json::Int64>(object.size);
      item["mtime"] = object.mtime;
      item["etag"] = object.etag;
      objectArray.append(item);
    }
    data["objects"] = objectArray;
    data["count"] = static_cast<Json::Int64>(objectResult->objects.size());
    cb(makeOk(data));
    co_return;
  } catch (const std::exception &e) {
    LOG_ERROR << "object list failed: " << e.what();
    cb(makeErr(ErrorCode::kInternalError));
    co_return;
  }
}

} // namespace cloud

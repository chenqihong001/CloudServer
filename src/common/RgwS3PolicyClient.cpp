#include "common/RgwS3PolicyClient.h"

#include <aws/core/Aws.h>
#include <aws/core/auth/AWSCredentials.h>
#include <aws/core/client/ClientConfiguration.h>
#include <aws/core/http/Scheme.h>
#include <aws/core/utils/memory/stl/AWSStringStream.h>
#include <aws/s3/S3Client.h>
#include <aws/s3/model/DeleteBucketPolicyRequest.h>
#include <aws/s3/model/GetBucketPolicyRequest.h>
#include <aws/s3/model/HeadBucketRequest.h>
#include <aws/s3/model/PutBucketPolicyRequest.h>
#include <cctype>
#include <sstream>

namespace cloud {

namespace {

struct AwsSdkRuntime {
  Aws::SDKOptions options;
  AwsSdkRuntime() { Aws::InitAPI(options); }
  ~AwsSdkRuntime() { Aws::ShutdownAPI(options); }
};

AwsSdkRuntime &awsRuntime() {
  static AwsSdkRuntime runtime;
  return runtime;
}

std::string trim(const std::string &text) {
  size_t start = 0;
  while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start])) != 0) {
    ++start;
  }

  size_t end = text.size();
  while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return text.substr(start, end - start);
}

std::string endpointWithoutScheme(const std::string &endpoint) {
  std::string e = trim(endpoint);
  constexpr const char *kHttp = "http://";
  constexpr const char *kHttps = "https://";

  if (e.rfind(kHttp, 0) == 0) {
    e = e.substr(std::char_traits<char>::length(kHttp));
  } else if (e.rfind(kHttps, 0) == 0) {
    e = e.substr(std::char_traits<char>::length(kHttps));
  }
  return e;
}

Aws::S3::S3Client buildClient(const RgwS3Credential &credential) {
  awsRuntime();

  Aws::Client::ClientConfiguration config;
  config.region = credential.region.empty() ? "us-east-1" : credential.region;
  config.scheme = credential.useHttps ? Aws::Http::Scheme::HTTPS : Aws::Http::Scheme::HTTP;
  config.endpointOverride = endpointWithoutScheme(credential.endpoint);

  Aws::Auth::AWSCredentials cred(credential.accessKey, credential.secretKey);
  return Aws::S3::S3Client(cred, config, Aws::Client::AWSAuthV4Signer::PayloadSigningPolicy::Never, !credential.usePathStyle);
}

template <typename ErrorType> ServiceError mapS3Error(const ErrorType &error, const std::string &action) {
  const auto msg = action + " failed: " + error.GetMessage();
  if (error.GetExceptionName() == "NoSuchBucketPolicy") {
    return makeServiceError(ErrorCode::kBucketPolicyNotFound, msg);
  }

  switch (error.GetErrorType()) {
  case Aws::S3::S3Errors::NO_SUCH_BUCKET:
    return makeServiceError(ErrorCode::kBucketNotFound, msg);
  default:
    return makeServiceError(ErrorCode::kRgwCommandFailed, msg);
  }
}

} // namespace

drogon::Task<ApiResult<std::string>> RgwS3PolicyClient::getBucketPolicy(const RgwS3Credential &credential, const std::string &bucketName) {
  Aws::S3::Model::GetBucketPolicyRequest request;
  request.SetBucket(bucketName);

  auto client = buildClient(credential);
  auto outcome = client.GetBucketPolicy(request);
  if (!outcome.IsSuccess()) {
    co_return ApiResult<std::string>::failure(mapS3Error(outcome.GetError(), "get bucket policy"));
  }

  std::ostringstream policyText;
  policyText << outcome.GetResult().GetPolicy().rdbuf();
  co_return ApiResult<std::string>::success(policyText.str());
}

drogon::Task<ApiResult<EmptyData>> RgwS3PolicyClient::putBucketPolicy(const RgwS3Credential &credential, const std::string &bucketName,
                                                                      const std::string &policyJson) {
  Aws::S3::Model::PutBucketPolicyRequest request;
  request.SetBucket(bucketName);
  auto stream = Aws::MakeShared<Aws::StringStream>("CloudOSSPutBucketPolicyBody");
  (*stream) << policyJson;
  request.SetBody(stream);

  auto client = buildClient(credential);
  auto outcome = client.PutBucketPolicy(request);
  if (!outcome.IsSuccess()) {
    co_return ApiResult<EmptyData>::failure(mapS3Error(outcome.GetError(), "put bucket policy"));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<EmptyData>> RgwS3PolicyClient::deleteBucketPolicy(const RgwS3Credential &credential, const std::string &bucketName) {
  Aws::S3::Model::DeleteBucketPolicyRequest request;
  request.SetBucket(bucketName);

  auto client = buildClient(credential);
  auto outcome = client.DeleteBucketPolicy(request);
  if (!outcome.IsSuccess()) {
    co_return ApiResult<EmptyData>::failure(mapS3Error(outcome.GetError(), "delete bucket policy"));
  }

  co_return ApiResult<EmptyData>::success(EmptyData{});
}

drogon::Task<ApiResult<bool>> RgwS3PolicyClient::headBucket(const RgwS3Credential &credential, const std::string &bucketName) {
  Aws::S3::Model::HeadBucketRequest request;
  request.SetBucket(bucketName);

  auto client = buildClient(credential);
  auto outcome = client.HeadBucket(request);
  if (outcome.IsSuccess()) {
    co_return ApiResult<bool>::success(true);
  }

  const auto errorType = outcome.GetError().GetErrorType();
  if (errorType == Aws::S3::S3Errors::NO_SUCH_BUCKET) {
    co_return ApiResult<bool>::success(false);
  }

  co_return ApiResult<bool>::failure(mapS3Error(outcome.GetError(), "head bucket"));
}

} // namespace cloud

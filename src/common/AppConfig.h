#pragma once

#include <cstdlib>
#include <string>

#include <drogon/HttpAppFramework.h>

namespace cloud {

inline std::string getJwtSecret() {
  if (const char *env = std::getenv("CLOUD_JWT_SECRET"); env && env[0] != '\0') {
    return env;
  }

  const auto &config = drogon::app().getCustomConfig();
  if (config.isMember("auth") && config["auth"].isObject() &&
      config["auth"].isMember("jwt_secret")) {
    const auto secret = config["auth"]["jwt_secret"].asString();
    if (!secret.empty()) {
      return secret;
    }
  }

  return "cloudserver-dev-secret";
}

inline int getJwtExpiresIn() {
  if (const char *env = std::getenv("CLOUD_JWT_EXPIRES_IN"); env && env[0] != '\0') {
    return std::atoi(env);
  }

  const auto &config = drogon::app().getCustomConfig();
  if (config.isMember("auth") && config["auth"].isObject() &&
      config["auth"].isMember("jwt_expires_in")) {
    return config["auth"]["jwt_expires_in"].asInt();
  }

  return 7200;
}

inline std::string getBootstrapAdminUsername() {
  if (const char *env = std::getenv("CLOUD_BOOTSTRAP_USERNAME"); env && env[0] != '\0') {
    return env;
  }

  const auto &config = drogon::app().getCustomConfig();
  if (config.isMember("auth") && config["auth"].isObject() &&
      config["auth"].isMember("bootstrap_admin") &&
      config["auth"]["bootstrap_admin"].isObject() &&
      config["auth"]["bootstrap_admin"].isMember("username")) {
    return config["auth"]["bootstrap_admin"]["username"].asString();
  }

  return "admin";
}

inline std::string getBootstrapAdminPassword() {
  if (const char *env = std::getenv("CLOUD_BOOTSTRAP_PASSWORD"); env && env[0] != '\0') {
    return env;
  }

  const auto &config = drogon::app().getCustomConfig();
  if (config.isMember("auth") && config["auth"].isObject() &&
      config["auth"].isMember("bootstrap_admin") &&
      config["auth"]["bootstrap_admin"].isObject() &&
      config["auth"]["bootstrap_admin"].isMember("password")) {
    return config["auth"]["bootstrap_admin"]["password"].asString();
  }

  return "admin123";
}

} // namespace cloud

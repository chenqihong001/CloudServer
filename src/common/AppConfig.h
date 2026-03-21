#pragma once

#include <algorithm>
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

/**
 * @brief 获取用于 SK 加密的 AES-256-GCM 密钥（Base64）。
 *
 * 优先级：
 * 1. 环境变量 `CLOUD_SECRET_CIPHER_KEY_B64`
 * 2. `custom_config.security.secret_cipher_key_b64`
 * 3. 开发默认值（仅用于本地联调）
 */
inline std::string getSecretCipherKeyB64() {
  if (const char *env = std::getenv("CLOUD_SECRET_CIPHER_KEY_B64");
      env && env[0] != '\0') {
    return env;
  }

  const auto &config = drogon::app().getCustomConfig();
  if (config.isMember("security") && config["security"].isObject() &&
      config["security"].isMember("secret_cipher_key_b64")) {
    const auto key = config["security"]["secret_cipher_key_b64"].asString();
    if (!key.empty()) {
      return key;
    }
  }

  // "0123456789ABCDEF0123456789ABCDEF" 的 Base64，仅限开发测试。
  return "MDEyMzQ1Njc4OUFCQ0RFRjAxMjM0NTY3ODlBQkNERUY=";
}

/**
 * @brief 是否启用 usage 自动采集任务。
 */
inline bool isUsageAutoSyncEnabled() {
  if (const char *env = std::getenv("CLOUD_USAGE_AUTO_SYNC_ENABLED");
      env && env[0] != '\0') {
    return std::atoi(env) != 0;
  }

  const auto &config = drogon::app().getCustomConfig();
  if (config.isMember("usage") && config["usage"].isObject() &&
      config["usage"].isMember("auto_sync") &&
      config["usage"]["auto_sync"].isObject() &&
      config["usage"]["auto_sync"].isMember("enabled")) {
    return config["usage"]["auto_sync"]["enabled"].asBool();
  }

  return true;
}

/**
 * @brief usage 自动采集周期（秒）。
 */
inline int getUsageAutoSyncIntervalSec() {
  if (const char *env = std::getenv("CLOUD_USAGE_AUTO_SYNC_INTERVAL_SEC");
      env && env[0] != '\0') {
    return std::max(60, std::atoi(env));
  }

  const auto &config = drogon::app().getCustomConfig();
  if (config.isMember("usage") && config["usage"].isObject() &&
      config["usage"].isMember("auto_sync") &&
      config["usage"]["auto_sync"].isObject() &&
      config["usage"]["auto_sync"].isMember("interval_sec")) {
    return std::max(60, config["usage"]["auto_sync"]["interval_sec"].asInt());
  }

  return 3600;
}

} // namespace cloud

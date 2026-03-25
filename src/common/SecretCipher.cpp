#include "common/SecretCipher.h"

#include <cppcodec/base64_rfc4648.hpp>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

#include <cstdlib>
#include <vector>

namespace cloud {

namespace {

using Base64 = cppcodec::base64_rfc4648;

std::string envOrDefault(const char *key, const char *defaultValue) {
  const char *v = std::getenv(key);
  if (v == nullptr || *v == '\0') {
    return defaultValue;
  }
  return v;
}

} // namespace

SecretCipher::SecretCipher(const std::string &masterKeyText) {
  SHA256(reinterpret_cast<const unsigned char *>(masterKeyText.data()), masterKeyText.size(), key_.data());
}

SecretCipher SecretCipher::fromEnv() { return SecretCipher(envOrDefault("CLOUDOSS_POLICY_MASTER_KEY", "cloudoss-policy-master-key-dev")); }

std::string SecretCipher::encrypt(const std::string &plainText) const {
  if (plainText.empty()) {
    return "";
  }

  unsigned char iv[12];
  if (RAND_bytes(iv, sizeof(iv)) != 1) {
    return "";
  }

  unsigned char tag[16];
  std::vector<unsigned char> cipher(plainText.size() + 16);

  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
  if (ctx == nullptr) {
    return "";
  }

  int outLen1 = 0;
  int outLen2 = 0;
  bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, key_.data(), iv) == 1;
  if (ok) {
    ok = EVP_EncryptUpdate(ctx, cipher.data(), &outLen1, reinterpret_cast<const unsigned char *>(plainText.data()),
                           static_cast<int>(plainText.size())) == 1;
  }
  if (ok) {
    ok = EVP_EncryptFinal_ex(ctx, cipher.data() + outLen1, &outLen2) == 1;
  }
  if (ok) {
    ok = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, sizeof(tag), tag) == 1;
  }
  EVP_CIPHER_CTX_free(ctx);

  if (!ok) {
    return "";
  }

  cipher.resize(static_cast<size_t>(outLen1 + outLen2));
  std::vector<unsigned char> payload;
  payload.reserve(sizeof(iv) + sizeof(tag) + cipher.size());
  payload.insert(payload.end(), iv, iv + sizeof(iv));
  payload.insert(payload.end(), tag, tag + sizeof(tag));
  payload.insert(payload.end(), cipher.begin(), cipher.end());

  return Base64::encode(payload);
}

std::optional<std::string> SecretCipher::decrypt(const std::string &cipherText) const {
  if (cipherText.empty()) {
    return std::nullopt;
  }

  std::vector<unsigned char> payload;
  try {
    payload = Base64::decode<std::vector<unsigned char>>(cipherText);
  } catch (...) {
    return std::nullopt;
  }

  if (payload.size() < 12 + 16) {
    return std::nullopt;
  }

  const unsigned char *iv = payload.data();
  const unsigned char *tag = payload.data() + 12;
  const unsigned char *cipher = payload.data() + 12 + 16;
  const size_t cipherLen = payload.size() - 12 - 16;

  std::vector<unsigned char> plain(cipherLen + 16);

  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
  if (ctx == nullptr) {
    return std::nullopt;
  }

  int outLen1 = 0;
  int outLen2 = 0;
  bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, key_.data(), iv) == 1;
  if (ok) {
    ok = EVP_DecryptUpdate(ctx, plain.data(), &outLen1, cipher, static_cast<int>(cipherLen)) == 1;
  }
  if (ok) {
    ok = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, const_cast<unsigned char *>(tag)) == 1;
  }
  if (ok) {
    ok = EVP_DecryptFinal_ex(ctx, plain.data() + outLen1, &outLen2) == 1;
  }
  EVP_CIPHER_CTX_free(ctx);

  if (!ok) {
    return std::nullopt;
  }

  plain.resize(static_cast<size_t>(outLen1 + outLen2));
  return std::string(reinterpret_cast<const char *>(plain.data()), plain.size());
}

} // namespace cloud

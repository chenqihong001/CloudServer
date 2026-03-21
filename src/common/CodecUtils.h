#pragma once
#include <cppcodec/base64_rfc4648.hpp>
#include <stdexcept>
#include <string>
#include <vector>

using base64 = cppcodec::base64_rfc4648;

namespace cloud {

/**
 * @brief Base64 编解码工具类
 *
 * 提供 Base64 编解码功能，支持字符串、字节数组等多种输入输出格式
 * 封装了 cppcodec 库，提供更简洁的接口和错误处理
 */
class Base64Codec {
public:
  /**
   * @brief 将字符串编码为 Base64
   * @param plain 原始字符串
   * @return Base64 编码后的字符串
   */
  static std::string encode(const std::string &plain) {
    std::vector<uint8_t> data(plain.begin(), plain.end());
    return encode(data);
  }

  /**
   * @brief 将字节数组编码为 Base64
   * @param data 原始字节数据
   * @return Base64 编码后的字符串
   */
  static std::string encode(const std::vector<uint8_t> &data) {
    try {
      return base64::encode(data);
    } catch (const std::exception &e) {
      throw std::runtime_error("Base64 encode failed: " + std::string(e.what()));
    }
  }

  /**
   * @brief 将字节指针数据编码为 Base64
   * @param data 原始字节指针
   * @param size 数据大小
   * @return Base64 编码后的字符串
   */
  static std::string encode(const uint8_t *data, size_t size) {
    try {
      std::vector<uint8_t> vec(data, data + size);
      return base64::encode(vec);
    } catch (const std::exception &e) {
      throw std::runtime_error("Base64 encode failed: " + std::string(e.what()));
    }
  }

  /**
   * @brief 将 Base64 字符串解码为原始字符串
   * @param encoded Base64 编码的字符串
   * @return 解码后的原始字符串
   * @throws std::runtime_error 当解码失败时
   */
  static std::string decodeToString(const std::string &encoded) {
    std::vector<uint8_t> data = decodeToBytes(encoded);
    return std::string(data.begin(), data.end());
  }

  /**
   * @brief 将 Base64 字符串解码为字节数组
   * @param encoded Base64 编码的字符串
   * @return 解码后的字节数组
   * @throws std::runtime_error 当解码失败时
   */
  static std::vector<uint8_t> decodeToBytes(const std::string &encoded) {
    try {
      return base64::decode(encoded);
    } catch (const cppcodec::parse_error &e) {
      throw std::runtime_error("Base64 decode failed: invalid format - " + std::string(e.what()));
    } catch (const std::exception &e) {
      throw std::runtime_error("Base64 decode failed: " + std::string(e.what()));
    }
  }

  /**
   * @brief 判断字符串是否为有效的 Base64 格式
   * @param str 待检测的字符串
   * @return true 如果是有效的 Base64 格式
   */
  static bool IsValidBase64(const std::string &str) noexcept {
    try {
      // 尝试解码，如果成功则认为是有效的 Base64
      auto decoded = base64::decode(str);
      return true;
    } catch (...) {
      return false;
    }
  }
};

} // namespace cloud
//
// Created by Frank Zha on 12/24/26.
//

/// @file interfaces/output_adapter.h
/// @brief 按行向 Electron 返回 JSON 响应。
#ifndef AGENTHUB_OUTPUT_ADAPTER_H
#define AGENTHUB_OUTPUT_ADAPTER_H

#include <iosfwd>
#include <nlohmann/json_fwd.hpp>
#include <string>

/// @brief 每条响应写成一行 UTF-8 JSON 并立即刷新输出流。调用方需串行写入。
class output_adapter {
public:
    /// @brief 使用标准输出。
    output_adapter();

    /// @param stream 生命周期覆盖适配器的输出流。
    explicit output_adapter(std::ostream& stream);

    /**
     * @brief 返回成功响应。
     * @param id 原请求的整数或字符串 ID。
     * @param result 可序列化为 JSON 的返回值。
     */
    void reply(const nlohmann::json& id, const nlohmann::json& result) const;

    /**
     * @brief 返回错误响应。
     * @param id 原请求 ID，无法辨认时为 null。
     * @param code 供 Electron 判断错误类型的标识符。
     * @param message 错误说明。
     */
    void error(const nlohmann::json& id, const std::string& code, const std::string& message) const;

private:
    void write(const nlohmann::json& response) const;
    std::ostream& stream_;
};
#endif //AGENTHUB_OUTPUT_ADAPTER_H

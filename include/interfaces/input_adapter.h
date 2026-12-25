//
// Created by Frank Zha on 12/24/26.
//
/// @file interfaces/input_adapter.h
/// @brief 接收 Electron 的 JSON Lines 请求并分发给已注册的函数。
#ifndef AGENTHUB_INPUT_ADAPTER_H
#define AGENTHUB_INPUT_ADAPTER_H

#include "output_adapter.h"

#include <functional>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <unordered_map>

/// @brief 按方法名同步分发请求，每行由 output_adapter 返回一条响应。
class input_adapter {
public:
    /// @brief 接收 params 对象并返回结果。参数引用仅在调用期间有效。
    using handler = std::function<nlohmann::json(const nlohmann::json&)>;

    /// @brief 处理函数可抛出此异常，将可公开的错误码和说明传给 Electron。
    struct request_error : std::runtime_error {
        /// @param code 错误标识符。
        /// @param message 可直接返回给调用方的错误说明。
        request_error(const std::string& code, const std::string& message)
            : std::runtime_error(message), code(code) {}
        std::string code; ///< 错误标识符。
    };

    /// @brief 默认通过标准输出返回响应。
    input_adapter() = default;

    /// @param output 用于返回响应的输出适配器，底层流由调用方持有。
    explicit input_adapter(output_adapter output) : output_(output) {}

    /**
     * @brief 注册可由 Electron 调用的函数。应在开始收取请求之前完成注册。
     * @param method 方法名，区分大小写。
     * @param callback 处理函数，捕获的引用须在请求处理期间有效。
     * @throws std::invalid_argument 方法名为空、重复注册或函数为空。
     */
    void bind(std::string method, handler callback);

    /**
     * @brief 解析一条请求，调用对应函数并返回结果或错误。
     * @param line 包含 id、method 和可选 params 对象的一行 JSON。
     */
    void receive(const std::string& line) const;

    /**
     * @brief 阻塞等待输入，逐行调用 receive()，遇到 EOF 后返回。
     * @param stream 来自 Electron 的输入流，通常为 std::cin。
     * @throws std::ios_base::failure 输入或输出失败。
     */
    void run(std::istream& stream) const;

private:
    output_adapter output_;
    std::unordered_map<std::string, handler> handlers_;
};
#endif //AGENTHUB_INPUT_ADAPTER_H

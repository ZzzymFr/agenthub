/**
 * @file network/client.h
 * @brief 使用 HTTP、服务器发送事件（SSE）和 WebSocket 的同步客户端。
 */
#ifndef AGENTHUB_NETWORK_CLIENT_H
#define AGENTHUB_NETWORK_CLIENT_H

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

/// @brief 跨平台网络传输接口。调用方负责账户授权和应用层消息格式。
namespace network {

/// @brief 每项为一行请求头，例如 `Content-Type: application/json`，不能包含 CR、LF 或 NUL。
using headers = std::vector<std::string>;

/// @brief 创建客户端时复制的网络限制。三个值都必须大于零。
struct options {
    /// 建立连接的最长时间，单位为毫秒。默认 10 秒。
    long connect_timeout_ms = 10000;
    /// 单次 HTTP 请求（含整个 SSE 流）、WebSocket 握手或一次收发的总时限，单位为毫秒。
    long timeout_ms = 120000;
    /// 单个响应体、SSE 行、事件数据或接收的 WebSocket 消息的字节上限。默认 16 MiB。
    std::size_t max_bytes = 16 * 1024 * 1024;
};

/// @brief HTTP 请求结果。流式请求还需要检查 stopped 和应用层结束事件。
struct response {
    long status = 0;       ///< HTTP 状态码，初始值为 0。
    std::string body;      ///< 完整响应体。成功的 SSE 流通过回调交付，此字段为空。
    bool stopped = false;  ///< SSE 回调主动停止接收时为 true。

    /// @brief 判断 HTTP 状态是否成功。
    /// @return 状态码在 200 到 299 之间时返回 true，即使 stopped 为 true。
    bool ok() const { return status >= 200 && status < 300; }
};

/// @brief 从 SSE 流中解析出的完整事件。空行结束一条事件，无 data 字段时不触发回调。
struct sse_event {
    std::string event;  ///< 事件名。缺省或为空时使用 `message`。
    std::string data;   ///< 多个 data 字段按原顺序以换行符连接，内容可以为空。
    std::string id;     ///< 流中最近一次有效的 id。省略时沿用上一次的值。
};

/**
 * @brief 在请求线程中同步处理一条 SSE 事件。
 *
 * 返回 true 继续接收，返回 false 让 http_client::post_sse() 提前返回。
 * 事件引用只在回调期间有效。若要在回调结束后使用事件，请复制所需数据。
 */
using event_handler = std::function<bool(const sse_event&)>;

/**
 * @brief 串行发送 HTTP 或 HTTPS 请求，复用可用的底层连接。
 *
 * 每次调用需单独传入请求头。非 2xx 响应保留状态码和响应体。
 * 同一实例不能并发使用，也不能在 SSE 回调中重入。
 */
class http_client {
public:
    /**
     * @brief 创建客户端，首次请求时建立连接。
     * @param config 连接、请求和接收大小限制。
     * @throws std::invalid_argument 配置值不大于零。
     * @throws std::runtime_error libcurl 初始化失败。
     */
    explicit http_client(options config = {});

    /// 释放客户端及其缓存的连接。
    ~http_client();

    /**
     * @brief 发送 GET 请求。
     * @param url 完整的 HTTP 或 HTTPS 地址。
     * @param fields 仅用于本次请求的请求头。
     * @return 包含状态码和响应体的结果。
     * @throws std::invalid_argument 地址为空、含 NUL 或请求头包含非法字符。
     * @throws std::runtime_error 传输失败、超时或协议不受支持。
     * @throws std::length_error 响应体超过 options::max_bytes。
     */
    response get(const std::string& url, const headers& fields = {});

    /**
     * @brief 按原始字节发送 POST 请求，保留请求体中的 NUL。
     * @param url 完整的 HTTP 或 HTTPS 地址。
     * @param body 请求体，允许为空。
     * @param fields 本次请求的请求头。发送 JSON 时应指定 `Content-Type: application/json`。
     * @return 包含状态码和响应体的结果。
     * @throws std::invalid_argument 地址为空、含 NUL 或请求头包含非法字符。
     * @throws std::runtime_error 传输失败、超时或协议不受支持。
     * @throws std::length_error 响应体超过 options::max_bytes。
     */
    response post(const std::string& url, const std::string& body, const headers& fields = {});

    /**
     * @brief 发送 POST 请求，并逐条交付完整的 SSE 事件。
     *
     * 自动添加 `Accept: text/event-stream`。HTTP 204 和非 2xx 响应不触发回调。
     * 流结束时尚未由空行结束的事件会被丢弃。回调抛出的异常会传回调用方。
     *
     * @param url 完整的 HTTP 或 HTTPS 地址。
     * @param body 请求体，按原始字节发送。
     * @param on_event 每条事件的处理函数，返回 false 可中止接收。
     * @param fields 本次请求的附加请求头。
     * @return 回调主动中止时 response::stopped 为 true。非 2xx 的错误体见 response::body。
     * @throws std::invalid_argument 回调为空、地址为空或地址及请求头含非法字符。
     * @throws std::runtime_error 传输失败、超时或成功响应的内容类型不符合 SSE 要求。
     * @throws std::length_error 单行、事件数据或错误响应体超过 options::max_bytes。
     */
    response post_sse(const std::string& url, const std::string& body,
                      const event_handler& on_event, const headers& fields = {});

private:
    struct impl;
    std::unique_ptr<impl> state_;
};

/**
 * @brief 持有一条 WS 或 WSS 连接，串行收发文本消息。
 *
 * 构造时完成握手。收发失败或连接关闭后，需要创建新实例并自行恢复上下文。
 */
class websocket {
public:
    /**
     * @brief 查询当前加载的 libcurl 是否启用 WSS，不连接远端服务器。
     * @return 支持 WSS 时返回 true。
     * @throws std::runtime_error libcurl 初始化失败。
     */
    static bool supported();

    /**
     * @brief 连接服务器并完成 WebSocket 升级握手。
     * @param url 完整的 `ws://` 或 `wss://` 地址。
     * @param fields 握手时附加的请求头。
     * @param config 连接、收发和接收大小限制。
     * @throws std::invalid_argument 配置值不合法、地址为空或地址及请求头含非法字符。
     * @throws std::runtime_error libcurl 不支持 WSS、初始化失败或握手失败。
     */
    explicit websocket(const std::string& url, const headers& fields = {}, options config = {});

    /// 尝试关闭仍然打开的连接并释放资源。
    ~websocket();

    /**
     * @brief 发送一条完整的文本消息。
     * @param message 调用方提供的 UTF-8 文本。
     * @throws std::logic_error 连接已关闭。
     * @throws std::runtime_error 发送失败或超时，连接随即释放。
     */
    void send_text(const std::string& message);

    /**
     * @brief 等待并合并一条文本消息的所有分片，跳过心跳帧。
     * @param[out] message 仅在成功接收完整消息时覆盖。
     * @retval true 已接收一条完整消息。
     * @retval false 收到对端关闭帧，连接已释放。
     * @throws std::logic_error 调用时连接已关闭。
     * @throws std::runtime_error 接收失败、超时或收到二进制消息。
     * @throws std::length_error 收到的文本消息超过 options::max_bytes。
     */
    bool receive_text(std::string& message);

    /// 尝试发送关闭帧并释放连接，不等待对端确认。可以重复调用。
    void close() noexcept;

private:
    struct impl;
    std::unique_ptr<impl> state_;
};

}  // namespace network

#endif

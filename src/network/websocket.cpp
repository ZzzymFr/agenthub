#include "curl_handle.h"

#include <chrono>
#include <climits>
#include <cstring>
#include <utility>

namespace network {

using clock_type = std::chrono::steady_clock;

bool websocket::supported() {
    detail::initialize();
    const auto* version = curl_version_info(CURLVERSION_NOW);
    for (auto p = version->protocols; *p; ++p) {
        if (std::strcmp(*p, "wss") == 0)
            return true;
    }
    return false;
}

struct websocket::impl {
    detail::handle curl;
    std::unique_ptr<CURLM, decltype(&curl_multi_cleanup)> poller{curl_multi_init(), curl_multi_cleanup};
    curl_socket_t socket = CURL_SOCKET_BAD;

    impl(const std::string& url, const headers& fields, options config) : curl(config) {
        if (!poller)
            throw std::runtime_error("curl_multi_init failed");
        curl.prepare(url, fields, "ws,wss");
        curl.set(CURLOPT_CONNECT_ONLY, 2L);
        curl.set(CURLOPT_WRITEFUNCTION, +[](char*, std::size_t n, std::size_t m, void*) {
            return n * m;  // 握手失败时不要将服务端响应写到标准输出
        });
        const auto result = curl_easy_perform(curl.easy.get());
        long status = 0;
        detail::check(curl_easy_getinfo(curl.easy.get(), CURLINFO_RESPONSE_CODE, &status));
        if (status && status != 101)
            throw std::runtime_error("WebSocket handshake HTTP " + std::to_string(status));
        detail::check(result);
        detail::check(curl_easy_getinfo(curl.easy.get(), CURLINFO_ACTIVESOCKET, &socket));
        if (socket == CURL_SOCKET_BAD)
            throw std::runtime_error("No active WebSocket");
    }

    // CONNECT_ONLY 的收发是非阻塞的。用 libcurl 统一等待 Winsock / POSIX 套接字。
    void wait(short events, clock_type::time_point deadline) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - clock_type::now()).count();
        if (left <= 0)
            detail::check(CURLE_OPERATION_TIMEDOUT);
        curl_waitfd fd{socket, events, 0};
        int ready = 0;
        const auto result = curl_multi_poll(poller.get(), &fd, 1,
                                            left > INT_MAX ? INT_MAX : static_cast<int>(left), &ready);
        if (result != CURLM_OK)
            throw std::runtime_error(curl_multi_strerror(result));
    }

    void send(const std::string& message) {
        const auto deadline = clock_type::now() + std::chrono::milliseconds(curl.config.timeout_ms);
        std::size_t offset = 0;
        for (;;) {
            std::size_t sent = 0;
            const auto result = curl_ws_send(curl.easy.get(), message.c_str() + offset,
                                             message.size() - offset, &sent, 0, CURLWS_TEXT);
            if (result == CURLE_AGAIN) {
                wait(CURL_WAIT_POLLOUT, deadline);
                continue;
            }
            detail::check(result);
            offset += sent;
            if (offset == message.size())
                return;
            wait(CURL_WAIT_POLLOUT, deadline);
        }
    }

    bool receive(std::string& message) {
        const auto deadline = clock_type::now() + std::chrono::milliseconds(curl.config.timeout_ms);
        char buffer[16384];
        std::string text;
        for (;;) {
            if (clock_type::now() >= deadline)
                detail::check(CURLE_OPERATION_TIMEDOUT);
            const curl_ws_frame* frame = nullptr;
            std::size_t received = 0;
            const auto result = curl_ws_recv(curl.easy.get(), buffer, sizeof(buffer), &received, &frame);
            if (result == CURLE_AGAIN) {
                wait(CURL_WAIT_POLLIN, deadline);
                continue;
            }
            detail::check(result);
            if (frame->flags & CURLWS_CLOSE)
                return false;
            if (frame->flags & (CURLWS_PING | CURLWS_PONG))
                continue;  // libcurl 自动回复 ping
            if (frame->flags & CURLWS_BINARY)
                throw std::runtime_error("Expected a WebSocket text message");
            detail::append(text, buffer, received, curl.config.max_bytes);
            if (!frame->bytesleft && !(frame->flags & CURLWS_CONT)) {
                message = std::move(text);
                return true;
            }
        }
    }
};

websocket::websocket(const std::string& url, const headers& fields, options config) {
    if (!supported())
        throw std::runtime_error("libcurl lacks WSS support");
    state_.reset(new impl(url, fields, config));
}

websocket::~websocket() { close(); }

void websocket::send_text(const std::string& message) {
    if (!state_)
        throw std::logic_error("WebSocket is closed");
    try {
        state_->send(message);
    } catch (...) {
        state_.reset();  // 传输到一半的帧不能安全地继续使用
        throw;
    }
}

bool websocket::receive_text(std::string& message) {
    if (!state_)
        throw std::logic_error("WebSocket is closed");
    try {
        if (state_->receive(message))
            return true;
        close();
        return false;
    } catch (...) {
        state_.reset();
        throw;
    }
}

void websocket::close() noexcept {
    if (state_) {
        std::size_t sent = 0;
        curl_ws_send(state_->curl.easy.get(), "", 0, &sent, 0, CURLWS_CLOSE);
        state_.reset();
    }
}

}  // namespace network

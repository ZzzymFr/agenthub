#include "curl_handle.h"

#include <exception>
#include <utility>

namespace network {
namespace {

// libcurl 的写回调可能在 UTF-8 字符、行或 CRLF 中间分块。
class sse_parser {
public:
    sse_parser(const event_handler& callback, std::size_t limit)
        : callback_(callback), limit_(limit) {}

    bool feed(const char* data, std::size_t size) {
        std::size_t start = 0;
        for (std::size_t i = 0; i < size; ++i) {
            const char ch = data[i];
            if (after_cr_ && ch == '\n') {
                after_cr_ = false;
                start = i + 1;
                continue;
            }
            after_cr_ = ch == '\r';
            if (after_cr_ || ch == '\n') {
                detail::append(line_, data + start, i - start, limit_);
                if (!finish_line())
                    return false;
                line_.clear();
                start = i + 1;
            }
        }
        detail::append(line_, data + start, size - start, limit_);
        return true;
    }

private:
    bool finish_line() {
        if (first_line_) {
            first_line_ = false;
            if (line_.compare(0, 3, "\xef\xbb\xbf") == 0)
                line_.erase(0, 3);
        }
        if (line_.empty()) {
            if (has_data_) {
                if (current_.event.empty())
                    current_.event = "message";
                if (!callback_(current_))
                    return false;
            }
            current_.data.clear();
            current_.event.clear();
            has_data_ = false;  // SSE 的 id 跨事件保留
            return true;
        }
        const auto colon = line_.find(':');
        if (colon == 0)
            return true;
        const auto field = line_.substr(0, colon);
        auto value = colon == std::string::npos ? line_.size() : colon + 1;
        if (value < line_.size() && line_[value] == ' ')
            ++value;
        if (field == "data") {
            if (has_data_)
                detail::append(current_.data, "\n", 1, limit_);
            detail::append(current_.data, line_.data() + value, line_.size() - value, limit_);
            has_data_ = true;
        } else if (field == "event") {
            current_.event = line_.substr(value);
        } else if (field == "id" && line_.find('\0', value) == std::string::npos) {
            current_.id = line_.substr(value);
        }
        return true;
    }

    const event_handler& callback_;
    std::size_t limit_;
    sse_event current_;
    std::string line_;
    bool first_line_ = true;
    bool after_cr_ = false;
    bool has_data_ = false;
};

struct transfer {
    detail::handle& curl;
    response result;
    sse_parser parser;
    bool streaming;
    std::exception_ptr failure;

    transfer(detail::handle& curl, const event_handler& callback)
        : curl(curl), parser(callback, curl.config.max_bytes), streaming(bool(callback)) {}

    void read_status() {
        detail::check(curl_easy_getinfo(curl.easy.get(), CURLINFO_RESPONSE_CODE, &result.status));
        // 鉴权、限流等错误通常返回 JSON，留给调用方处理。
        streaming = streaming && result.ok() && result.status != 204;
        if (streaming) {
            char* type = nullptr;
            detail::check(curl_easy_getinfo(curl.easy.get(), CURLINFO_CONTENT_TYPE, &type));
            const auto length = sizeof("text/event-stream") - 1;
            if (!type || !curl_strnequal(type, "text/event-stream", length) ||
                (type[length] && type[length] != ';' && type[length] != ' '))
                throw std::runtime_error("Expected text/event-stream");
        }
    }

    static std::size_t write(char* data, std::size_t size, std::size_t count, void* user) noexcept {
        auto& self = *static_cast<transfer*>(user);
        const auto bytes = size * count;
        try {
            if (!self.result.status)
                self.read_status();
            if (!self.streaming) {
                detail::append(self.result.body, data, bytes, self.curl.config.max_bytes);
            } else if (!self.parser.feed(data, bytes)) {
                self.result.stopped = true;
                return 0;
            }
            return bytes;
        } catch (...) {
            // C 回调边界内捕获异常，等 curl_easy_perform 返回后再抛出。
            self.failure = std::current_exception();
            return 0;
        }
    }
};

}  // namespace

struct http_client::impl {
    explicit impl(options config) : curl(config) {}
    detail::handle curl;

    response perform(const std::string& url, const std::string* body,
                     const headers& fields, const event_handler& callback) {
        transfer request(curl, callback);
        curl.prepare(url, fields, "http,https");
        curl.set(CURLOPT_WRITEFUNCTION, &transfer::write);
        curl.set(CURLOPT_WRITEDATA, &request);
        curl.set(CURLOPT_ACCEPT_ENCODING, "");
        if (body) {
            curl.set(CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body->size()));
            curl.set(CURLOPT_POSTFIELDS, body->c_str());
        }
        const CURLcode code = curl_easy_perform(curl.easy.get());
        if (request.failure)
            std::rethrow_exception(request.failure);
        if (!request.result.stopped)
            detail::check(code);
        if (!request.result.status)
            request.read_status();
        return std::move(request.result);
    }
};

http_client::http_client(options config) : state_(new impl(config)) {}
http_client::~http_client() = default;

response http_client::get(const std::string& url, const headers& fields) {
    return state_->perform(url, nullptr, fields, {});
}

response http_client::post(const std::string& url, const std::string& body, const headers& fields) {
    return state_->perform(url, &body, fields, {});
}

response http_client::post_sse(const std::string& url, const std::string& body,
                               const event_handler& on_event, const headers& fields) {
    if (!on_event)
        throw std::invalid_argument("Missing SSE handler");
    headers stream_fields = fields;
    stream_fields.emplace_back("Accept: text/event-stream");
    return state_->perform(url, &body, stream_fields, on_event);
}

}  // namespace network

#ifndef AGENTHUB_CURL_HANDLE_H
#define AGENTHUB_CURL_HANDLE_H

#include "network/client.h"
#include <curl/curl.h>
#include <stdexcept>

namespace network {
namespace detail {

inline void check(CURLcode code) {
    if (code != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(code));
}

inline void initialize() {
    struct runtime {
        runtime() { check(curl_global_init(CURL_GLOBAL_DEFAULT)); }
        ~runtime() { curl_global_cleanup(); }
    };
    static runtime curl;
}

struct handle {
    options config;
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> fields{nullptr, curl_slist_free_all};
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> easy{nullptr, curl_easy_cleanup};

    explicit handle(options opts) : config(opts) {
        if (opts.connect_timeout_ms <= 0 || opts.timeout_ms <= 0 || !opts.max_bytes)
            throw std::invalid_argument("Invalid network limits");
        initialize();
        easy.reset(curl_easy_init());
        if (!easy)
            throw std::runtime_error("curl_easy_init failed");
    }

    template<typename T>
    void set(CURLoption option, T value) {
        check(curl_easy_setopt(easy.get(), option, value));
    }

    void prepare(const std::string& url, const headers& values, const char* protocols) {
        // 清除上次请求的凭证、回调和请求体，保留 easy handle 的连接缓存。
        curl_easy_reset(easy.get());
        fields.reset();
        if (url.empty() || url.find('\0') != std::string::npos)
            throw std::invalid_argument("Invalid URL");
        for (const auto& field : values) {
            if (field.find_first_of("\r\n\0", 0, 3) != std::string::npos)
                throw std::invalid_argument("Invalid HTTP header");
            curl_slist* list = curl_slist_append(fields.get(), field.c_str());
            if (!list)
                throw std::bad_alloc();
            fields.release();
            fields.reset(list);
        }
        set(CURLOPT_PROTOCOLS_STR, protocols);
        set(CURLOPT_URL, url.c_str());
        set(CURLOPT_HTTPHEADER, fields.get());
        set(CURLOPT_NOSIGNAL, 1L);
        set(CURLOPT_CONNECTTIMEOUT_MS, config.connect_timeout_ms);
        set(CURLOPT_TIMEOUT_MS, config.timeout_ms);
    }
};

inline void append(std::string& output, const char* data, std::size_t size, std::size_t limit) {
    if (size > limit - output.size())
        throw std::length_error("Response exceeds configured size limit");
    output.append(data, size);
}

}  // namespace detail
}  // namespace network

#endif

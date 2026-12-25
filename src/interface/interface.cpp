//
// Created by Frank Zha on 12/24/26.
//

#include "interfaces/input_adapter.h"
#include "interfaces/output_adapter.h"

#include <iostream>
#include <utility>

using nlohmann::json;

output_adapter::output_adapter() : output_adapter(std::cout) {}

output_adapter::output_adapter(std::ostream& stream) : stream_(stream) {}

void output_adapter::write(const json& response) const {
    stream_ << response.dump() << '\n' << std::flush;
    if (!stream_)
        throw std::ios_base::failure("Cannot write response");
}

void output_adapter::reply(const json& id, const json& result) const {
    write({{"id", id}, {"result", result}});
}

void output_adapter::error(const json& id, const std::string& code, const std::string& message) const {
    write({{"id", id}, {"error", {{"code", code}, {"message", message}}}});
}

void input_adapter::bind(std::string method, handler callback) {
    if (method.empty() || !callback)
        throw std::invalid_argument("Expected method name and handler");
    if (!handlers_.emplace(std::move(method), std::move(callback)).second)
        throw std::invalid_argument("Method already registered");
}

void input_adapter::receive(const std::string& line) const {
    json request;
    try {
        request = json::parse(line);
    } catch (const json::exception&) {
        return output_.error(nullptr, "parse_error", "Invalid JSON");
    }

    const auto id = request.find("id");
    if (id == request.end() || !(id->is_string() || id->is_number_integer()))
        return output_.error(nullptr, "invalid_request", "Expected a string or integer id");

    // 兼容早期请求草案的 methods 字段，避免两个字段同时指定不同处理函数。
    if (request.contains("method") && request.contains("methods"))
        return output_.error(*id, "invalid_request", "Specify only one method");
    const auto method = request.find(request.contains("method") ? "method" : "methods");
    if (method == request.end() || !method->is_string() || method->get_ref<const std::string&>().empty())
        return output_.error(*id, "invalid_request", "Expected a non-empty method name");
    const auto handler = handlers_.find(method->get_ref<const std::string&>());
    if (handler == handlers_.end())
        return output_.error(*id, "method_not_found", "Unknown method");

    const auto params = request.find("params");
    if (params != request.end() && !params->is_object())
        return output_.error(*id, "invalid_params", "Expected a params object");

    json result;
    try {
        if (params == request.end())
            result = handler->second(json::object());
        else
            result = handler->second(*params);
    } catch (const request_error& error) {
        return output_.error(*id, error.code, error.what());
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return output_.error(*id, "internal_error", "Request failed");
    }
    output_.reply(*id, result);
}

void input_adapter::run(std::istream& stream) const {
    std::string line;
    while (std::getline(stream, line))
        receive(line);
    if (stream.bad() || !stream.eof())
        throw std::ios_base::failure("Cannot read requests");
}

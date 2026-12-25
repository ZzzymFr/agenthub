#include "network/client.h"
#include "test_helpers.h"

#include <iostream>
#include <stdexcept>

namespace {

void http_tests(const std::string& base) {
    network::http_client client;
    std::string body("a\0b", 3);
    auto result = client.post(base + "/echo", body, {"X-Test: first"});
    require(result.ok() && result.body == body, "POST body or header");
    result = client.get(base + "/clean");
    require(result.status == 204 && result.body.empty(), "GET after POST");
    expect_error<std::invalid_argument>([&] { client.get(base, {"X-Test: a\r\nb"}); });
    expect_error<std::runtime_error>([&] { client.get("file:///nonexistent"); });

    std::vector<network::sse_event> events;
    auto collect = [&](const network::sse_event& event) {
        events.push_back(event);
        return true;
    };
    result = client.post_sse(base + "/events", "{}", collect);
    require(result.ok() && !result.stopped && result.body.empty(), "SSE status");
    require(events.size() == 2 && events[0].event == "delta" &&
            events[0].data == "abc\n123" && events[0].id == "9" &&
            events[1].event == "message" && events[1].data.empty() && events[1].id == "9",
            "SSE events, ID, CR/LF and incomplete final record");
    result = client.post_sse(base + "/denied", "", collect);
    require(result.status == 403 && result.body == "denied" && events.size() == 2, "SSE error body");
    expect_error<std::runtime_error>([&] {
        client.post_sse(base + "/echo", "not SSE", collect, {"X-Test: first"});
    });
    result = client.post_sse(base + "/events", "", [](const network::sse_event&) { return false; });
    require(result.stopped, "SSE stop");
    expect_error<std::logic_error>([&] {
        client.post_sse(base + "/events", "", [](const network::sse_event&) -> bool {
            throw std::logic_error("handler");
        });
    });
    require(client.get(base + "/clean").ok(), "reuse after callback exception");
    network::options limits;
    limits.max_bytes = 2;
    expect_error<std::length_error>([&] {
        network::http_client(limits).post(base + "/echo", body, {"X-Test: first"});
    });
}

void websocket_tests(const std::string& base) {
    if (!network::websocket::supported()) {
#ifdef REQUIRE_WSS
        throw std::runtime_error("Bundled curl lacks WSS");
#else
        std::cout << "System curl lacks WSS, skipping WebSocket tests\n";
        return;
#endif
    }
    expect_error<std::runtime_error>([&] { network::websocket denied(base + "/denied"); });
    network::websocket ws(base + "/socket", {"X-Test: websocket"});
    std::string data;
    const std::string payload(100000, 'x');
    ws.send_text(payload);
    require(ws.receive_text(data) && data == payload, "fragmented WebSocket message");
    ws.send_text("again");
    require(ws.receive_text(data) && data == "again", "WebSocket reuse");
    require(!ws.receive_text(data), "remote close");
    ws.close();
    expect_error<std::logic_error>([&] { ws.send_text("closed"); });

    network::options limits;
    limits.timeout_ms = 500;
    network::websocket idle(base + "/idle", {"X-Test: websocket"}, limits);
    expect_error<std::runtime_error>([&] { idle.receive_text(data); });
    expect_error<std::logic_error>([&] { idle.receive_text(data); });
}

}  // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected localhost address");
        http_tests(std::string("http://") + argv[1]);
        websocket_tests(std::string("ws://") + argv[1]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

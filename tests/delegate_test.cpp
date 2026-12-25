#include "delegate.h"
#include "test_helpers.h"

#include <iostream>
#include <string>

namespace {

void mark(std::string& log, int value) {
    log += std::to_string(value);
}

struct listener {
    void append(std::string& log, int) { log += 'A'; }
    int record(std::string& log, int) const {
        log += 'B';
        return 1;
    }
};

void test_delegate() {
    listener first;
    const listener second;
    const auto* pointer = &second;
    delegate<std::string&, int> event;
    std::string log;
    event.broadcast(log, 0);
    require(log.empty(), "Empty broadcast");

    event.bind(mark);
    event.bind(first, &listener::append);
    event.bind(pointer, &listener::record);
    event.bind([](std::string& output, int) { output += 'C'; });
    event.broadcast(log, 4);
    require(log == "4ABC", "Function, object, const pointer and lambda in binding order");

    delegate<std::string> copies;
    copies.bind([](std::string text) { require(text == "value", "First listener"); });
    copies.bind([](std::string text) { require(text == "value", "No moved-from broadcast arguments"); });
    copies.broadcast("value");

    delegate<> changed;
    int calls = 0;
    changed.bind([&] {
        if (++calls == 1)
            changed.bind([&] { ++calls; });
    });
    changed.broadcast();
    require(calls == 1, "Defer bindings made during broadcast");
    changed.broadcast();
    require(calls == 3, "Include new listener in the next broadcast");

    expect_error<std::invalid_argument>([&] { changed.bind(nullptr); });
    expect_error<std::invalid_argument>([&] {
        event.bind(static_cast<listener*>(nullptr), &listener::append);
    });
    delegate<> failed;
    failed.bind([] { throw std::logic_error("listener"); });
    failed.bind([&] { ++calls; });
    expect_error<std::logic_error>([&] { failed.broadcast(); });
    require(calls == 3, "An exception stops delivery");
}

}  // namespace

int main() {
    try {
        test_delegate();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

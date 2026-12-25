#pragma once

#include <stdexcept>

inline void require(bool condition, const char* description) {
    if (!condition)
        throw std::runtime_error(description);
}

template<class Exception, class Test>
void expect_error(Test test) {
    try {
        test();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error("Expected exception");
}

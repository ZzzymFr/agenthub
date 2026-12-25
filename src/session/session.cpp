#include "sessions/session.h"

#include <stdexcept>
#include <utility>

session::session(std::string name, std::string session_id)
    : name_(std::move(name)), session_id_(std::move(session_id)) {}

void session::save() const {
    const auto on_save = on_save_.lock();
    if (!on_save)
        throw std::logic_error("Session has no active session manager");
    on_save->broadcast(*this);
}

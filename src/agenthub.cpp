#include "interfaces/input_adapter.h"
#include "sessions/session_json.h"
#include "sessions/session_manager.h"
#include "user_settings.h"

#include <exception>
#include <iostream>

namespace {

using nlohmann::json;

const std::string& string_param(const json& params, const char* key) {
    const auto it = params.find(key);
    if (it == params.end() || !it->is_string())
        throw input_adapter::request_error("invalid_params", std::string("Expected string parameter: ") + key);
    return it->get_ref<const std::string&>();
}

const session& requested_session(const session_manager& manager, const json& params) {
    const auto* value = manager.get_session(string_param(params, "session_id"));
    if (!value)
        throw input_adapter::request_error("session_not_found", "Session not found");
    return *value;
}

void bind_session_methods(input_adapter& input, session_manager& manager) {
    input.bind("create_session", [&manager](const json& params) -> json {
        const auto& name = string_param(params, "name");
        session::model_slots slots{};
        if (!params.contains("models") || !parse_session_models(params.at("models"), slots))
            throw input_adapter::request_error("invalid_params",
                "Expected three model slots with at least one enabled model");
        return manager.create_session(name, slots);
    });
    input.bind("get_session", [&manager](const json& params) -> json {
        return requested_session(manager, params);
    });
    input.bind("get_sessions", [&manager](const json&) {
        auto result = json::array();
        for (const auto& value : manager.get_sessions())
            result.push_back(*value);
        return result;
    });
}

}  // namespace

int main() {
    try {
        user_settings settings;
        session_manager manager(settings);
        if (!settings.get_save_location().empty())
            manager.load_sessions();

        input_adapter input;
        bind_session_methods(input, manager);
        input.run(std::cin);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}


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

const std::string& setting_key(const json& params) {
    if (params.contains("term") && params.contains("key"))
        throw input_adapter::request_error("invalid_params", "Specify only one setting key");
    const auto& key = string_param(params, params.contains("term") ? "term" : "key");
    if (key.empty() || key.find('\0') != std::string::npos || key == "providers")
        throw input_adapter::request_error("invalid_params", "Invalid or reserved setting key");
    return key;
}

void bind_settings_methods(input_adapter& input, user_settings& settings) {
    input.bind("get_settings", [&settings](const json&) -> json {
        return settings;
    });
    input.bind("get_setting", [&settings](const json& params) -> json {
        const auto& key = setting_key(params);
        try {
            return std::get<std::string>(settings.get_setting(key));
        } catch (const std::out_of_range&) {
            throw input_adapter::request_error("setting_not_found", "Setting not found");
        }
    });
    input.bind("edit_settings", [&settings](const json& params) {
        const auto& key = setting_key(params);
        const auto& value = string_param(params, params.contains("term") ? "item" : "value");
        if (key == "save_location" && value.find('\0') != std::string::npos)
            throw input_adapter::request_error("invalid_params", "Invalid save location");
        settings.edit_settings(key, value);
        return true;
    });
}

const session& require_session(const session* value) {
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
        return require_session(manager.get_session(string_param(params, "session_id")));
    });
    input.bind("get_sessions", [&manager](const json&) {
        auto result = json::array();
        for (const auto& value : manager.get_sessions())
            result.push_back(*value);
        return result;
    });
    input.bind("rename_session", [&manager](const json& params) -> json {
        const auto& id = string_param(params, "session_id");
        if (params.contains("new_name") && params.contains("name"))
            throw input_adapter::request_error("invalid_params", "Specify only one session name");
        const auto& name = string_param(params, params.contains("new_name") ? "new_name" : "name");
        return require_session(manager.rename_session(id, name));
    });
    input.bind("delete_session", [&manager](const json& params) {
        const auto& id = string_param(params, "session_id");
        try {
            manager.delete_session(id);
        } catch (const std::out_of_range&) {
            throw input_adapter::request_error("session_not_found", "Session not found");
        }
        return true;
    });
}

}  // namespace

int main() {
    try {
        user_settings settings;
        session_manager manager(settings);
        if (!std::get<std::string>(settings.get_setting("save_location")).empty())
            manager.load_sessions();

        input_adapter input;
        bind_settings_methods(input, settings);
        bind_session_methods(input, manager);
        input.run(std::cin);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}


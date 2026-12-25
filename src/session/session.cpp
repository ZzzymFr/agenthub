#include "sessions/session.h"
#include "sessions/session_json.h"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

namespace {

struct model_entry {
    models::models value;
    const char* name;
};

// 指针始终指向静态表中的枚举值，不依赖请求、临时变量或其他会话的生命周期。
constexpr model_entry catalog[] = {
    {models::models::Haiku, "Haiku"}, {models::models::Sonnet, "Sonnet"},
    {models::models::Opus, "Opus"},   {models::models::Fable, "Fable"},
    {models::models::Sol, "Sol"},     {models::models::Astra, "Astra"},
    {models::models::Luna, "Luna"},   {models::models::Terra, "Terra"}
};

const model_entry& describe(models::models model) {
    const auto it = std::ranges::find(catalog, model, &model_entry::value);
    if (it == std::end(catalog))
        throw std::invalid_argument("Unknown model");
    return *it;
}

bool has_enabled_model(const session::model_slots& slots) {
    return std::ranges::any_of(slots, [](const auto* model) { return model != nullptr; });
}

}  // namespace

session::session(std::string name, std::string session_id, const model_slots& slots)
    : name_(std::move(name)), session_id_(std::move(session_id)) {
    if (!has_enabled_model(slots))
        throw std::invalid_argument("At least one model must be enabled");
    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (slots[i])
            models_[i] = &describe(*slots[i]).value;
    }
}

bool parse_session_models(const nlohmann::json& data, session::model_slots& slots) {
    session::model_slots parsed{};
    if (!data.is_array() || data.size() != parsed.size())
        return false;
    for (std::size_t i = 0; i < parsed.size(); ++i) {
        if (data[i].is_null())
            continue;
        if (!data[i].is_string())
            return false;
        const auto& name = data[i].get_ref<const std::string&>();
        const auto it = std::ranges::find(catalog, name, &model_entry::name);
        if (it == std::end(catalog))
            return false;
        parsed[i] = &it->value;
    }
    if (!has_enabled_model(parsed))
        return false;
    slots = parsed;
    return true;
}

void to_json(nlohmann::json& record, const session& value) {
    auto slots = nlohmann::json::array();
    for (const auto* model : value.get_models()) {
        if (model)
            slots.push_back(describe(*model).name);
        else
            slots.push_back(nullptr);
    }
    record = {{"session_id", value.get_session_id()}, {"name", value.get_name()},
              {"models", std::move(slots)}};
}

void session::save() const {
    const auto on_save = on_save_.lock();
    if (!on_save)
        throw std::logic_error("Session has no active session manager");
    on_save->broadcast(*this);
}

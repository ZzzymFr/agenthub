//
// Created by Frank Zha on 12/24/26.
//
#include "user_settings.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#include <memory>
#include <windows.h>
#include <shlobj.h>
#endif

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

fs::path local_data_directory() {
#ifdef _WIN32
    PWSTR raw = nullptr;
    const auto result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, &CoTaskMemFree);
    if (FAILED(result) || !path)
        throw std::runtime_error("Cannot locate LocalAppData");
    return fs::path(path.get());
#else
#ifndef __APPLE__
    // XDG 规范要求忽略相对路径。
    if (const auto* data = std::getenv("XDG_DATA_HOME"); data && fs::path(data).is_absolute())
        return data;
#endif
    const auto* home = std::getenv("HOME");
    if (!home || !fs::path(home).is_absolute())
        throw std::runtime_error("Cannot locate the user's home directory");
#ifdef __APPLE__
    return fs::path(home) / "Library" / "Application Support";
#else
    return fs::path(home) / ".local" / "share";
#endif
#endif
}

}  // namespace

user_settings::user_settings()
    : settings{{"providers", provider_slots{}}, {"save_location", std::string{}},
               {"claude_api", "None"}, {"openai_api", "None"},
               {"claude_code", "None"}, {"codex", "None"}} {
    std::ifstream in("user_setting.json");
    if (in) {
        const auto config = json::parse(in, nullptr, false);
        if (!config.is_object() || (config.contains("save_location") && !config.at("save_location").is_string())) {
            std::cerr << "Invalid user_setting.json\n";
            return;
        }
        for (const auto& [key, value] : config.items()) {
            if (key != "providers" && value.is_string())
                edit_settings(key, value.get<std::string>());
        }
    }

    if (std::get<std::string>(get_setting("save_location")).empty()) {
        const auto path = (local_data_directory() / "AgentHub" / "sessions").u8string();
        edit_settings("save_location", std::string(path.begin(), path.end()));
    }
    if (!in.is_open())
        initialise_settings();
}

void user_settings::edit_settings(std::string term, setting_variant item) {
    if ((term == "providers") != std::holds_alternative<provider_slots>(item))
        throw std::invalid_argument("Setting type does not match key");
    settings.insert_or_assign(std::move(term), std::move(item));
}

void to_json(json& config, const user_settings& value) {
    config = json::object();
    for (const auto& [key, item] : value.get_settings()) {
        if (const auto* text = std::get_if<std::string>(&item))
            config[key] = *text;
    }
}

void user_settings::initialise_settings() const {
    // 已存在但无法读取的配置文件不能被默认设置覆盖。
    std::ofstream out("user_setting.json", std::ios::noreplace);
    if (out)
        out << json(*this).dump(4);
}

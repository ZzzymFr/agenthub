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

user_settings::user_settings() {
    providers.fill(nullptr);
    std::ifstream in("user_setting.json");
    if (in) {
        try {
            const auto setting = json::parse(in);
            save_location = setting.value("save_location", std::string{});
        } catch (const json::exception&) {
            std::cerr << "Invalid user_setting.json\n";
            return;
        }
    }

    if (save_location.empty()) {
        const auto path = (local_data_directory() / "AgentHub" / "sessions").u8string();
        save_location.assign(path.begin(), path.end());
    }
    if (!in.is_open())
        initialise_settings();
}

void user_settings::initialise_settings() {
    json setting;
    setting["claude_api"] = "None";
    setting["openai_api"] = "None";
    setting["claude_code"] = "None";
    setting["codex"] = "None";
    setting["save_location"] = save_location;

    // 已存在但无法读取的配置文件不能被默认设置覆盖。
    std::ofstream out("user_setting.json", std::ios::noreplace);
    if (out)
        out << setting.dump(4);
}

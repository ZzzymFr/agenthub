//
// Created by Frank Zha on 12/24/26.
//
#include "user_settings.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <iostream>

using json = nlohmann::json;

user_settings::user_settings() {
    providers.fill(nullptr);
    std::ifstream in("user_setting.json");
    if (!in) {
        initialise_settings();
        return;
    }
    try {
        const auto setting = json::parse(in);
        save_location = setting.value("save_location", std::string{});
    } catch (const json::exception&) {
        std::cerr << "Invalid user_setting.json\n";
    }
}

void user_settings::initialise_settings() {
    json setting;
    setting["claude_api"] = "None";
    setting["openai_api"] = "None";
    setting["claude_code"] = "None";
    setting["codex"] = "None";
    setting["save_location"] = "";

    // 已存在但无法读取的配置文件不能被默认设置覆盖。
    std::ofstream out("user_setting.json", std::ios::noreplace);
    if (out)
        out << setting.dump(4);
}

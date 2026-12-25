//
// Created by Frank Zha on 12/24/26.
//
#include "sessions/session_manager.h"
#include "user_settings.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <random>
#include <stdexcept>
#include <utility>

namespace fs = std::filesystem;

namespace models {
// 文件里保存系列名称，调整枚举顺序不会改变已有记录的含义。
NLOHMANN_JSON_SERIALIZE_ENUM(models, {
    {models::Haiku, "Haiku"}, {models::Sonnet, "Sonnet"}, {models::Opus, "Opus"},
    {models::Fable, "Fable"}, {models::Sol, "Sol"}, {models::Astra, "Astra"},
    {models::Luna, "Luna"}, {models::Terra, "Terra"}
})
}  // namespace models

namespace {

fs::path session_directory(const user_settings& settings) {
    const auto location = settings.get_save_location();
    if (location.empty())
        throw std::logic_error("Session save location is not configured");
    if (location.find('\0') != std::string::npos)
        throw std::invalid_argument("Invalid session save location");
    return fs::path(std::u8string(location.begin(), location.end()));
}

bool valid_session_id(const std::string& id) {
    return !id.empty() && id != "." && id != ".." &&
           id.find_first_of("<>:\"/\\|?*") == std::string::npos &&
           std::none_of(id.begin(), id.end(), [](unsigned char c) { return c < 32; });
}

std::u8string session_filename(const std::string& id) {
    return u8"session-" + std::u8string(id.begin(), id.end()) + u8".json";
}

}  // namespace

session_manager::session_manager(user_settings& settings)
    : settings_(settings), on_save_(std::make_shared<session::save_delegate>()) {
    on_save_->bind(this, &session_manager::save_session);
}

session& session_manager::create_session(std::string name, std::string session_id) {
    auto& value = created_sessions_.emplace_back(std::move(name), std::move(session_id));
    bind(value);
    return value;
}

void session_manager::bind(session& value) const {
    value.on_save_ = on_save_;
}

const std::vector<session>& session_manager::load_sessions() {
    const auto directory = session_directory(settings_);
    if (!fs::exists(directory)) {
        loaded_sessions_.clear();
        return loaded_sessions_;
    }

    // 扫描完成后再替换旧列表，避免 I/O 异常留下只加载了一部分的结果。
    std::vector<session> loaded;
    for (const auto& entry : fs::directory_iterator(directory)) {
        const auto filename = entry.path().filename().u8string();
        if (!filename.starts_with(u8"session-") || !filename.ends_with(u8".json") ||
            !fs::is_regular_file(entry.symlink_status()))
            continue;

        std::ifstream input(entry.path(), std::ios::binary);
        if (!input)
            throw fs::filesystem_error("Cannot open session file", entry.path(),
                                       std::make_error_code(std::errc::io_error));
        input.exceptions(std::ios::badbit);
        try {
            const auto record = nlohmann::json::parse(input);
            auto id = record.at("session_id").get<std::string>();
            if (!valid_session_id(id) || session_filename(id) != filename)
                continue;

            session value(record.at("name").get<std::string>(), std::move(id));
            const auto& models = record.at("models");
            models.get_to(value.models_);
            // 默认枚举转换会把未知名称映射到首项。回验也能发现多余的数组元素。
            if (nlohmann::json(value.models_) != models)
                continue;

            bind(value);
            loaded.push_back(std::move(value));
        } catch (const nlohmann::json::exception&) {
            // 单个损坏文件不影响同目录的其他会话。
            continue;
        }
    }
    std::sort(loaded.begin(), loaded.end(), [](const session& lhs, const session& rhs) {
        return lhs.get_session_id() < rhs.get_session_id();
    });
    loaded_sessions_.swap(loaded);
    return loaded_sessions_;
}

void session_manager::save_session(const session& value) const {
    const auto directory = session_directory(settings_);
    const auto& id = value.session_id_;
    if (!valid_session_id(id))
        throw std::invalid_argument("Invalid session ID");

    const nlohmann::json record = {
        {"session_id", id}, {"name", value.name_}, {"models", value.models_}
    };
    const auto data = record.dump(2);
    const auto file = directory / session_filename(id);
    fs::create_directories(directory);

    // 同目录写完再替换，写入或关闭失败时保留上次保存的内容。
    auto temporary = file;
    temporary += ".tmp-" + std::to_string(std::random_device{}());
    std::ofstream output(temporary, std::ios::binary | std::ios::noreplace);
    if (!output)
        throw std::ios_base::failure("Cannot create temporary session file");
    try {
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output << data << '\n';
        output.close();
        fs::rename(temporary, file);
    } catch (...) {
        output.exceptions(std::ios::goodbit);
        if (output.is_open())
            output.close();
        std::error_code ignored;
        fs::remove(temporary, ignored);
        throw;
    }
}

//
// Created by Frank Zha on 12/24/26.
//
#include "sessions/session_manager.h"
#include "sessions/session_json.h"
#include "user_settings.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <random>
#include <stdexcept>
#include <utility>

namespace fs = std::filesystem;

namespace {

fs::path session_directory(const std::string& location) {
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

session& session_manager::create_session(std::string name, const session::model_slots& slots) {
    const auto directory = session_directory(settings_.get_save_location());
    for (int attempt = 0; attempt < 8; ++attempt) {
        auto id = generate_session_id();
        if (get_session(id))
            continue;
        // 目录中可能还有加载时跳过的损坏文件，不能占用其文件名。
        if (fs::exists(fs::symlink_status(directory / session_filename(id))))
            continue;

        auto& value = append_session(std::make_unique<session>(std::move(name), std::move(id), slots));
        try {
            value.save();
        } catch (...) {
            sessions_.pop_back();
            throw;
        }
        return value;
    }
    throw std::runtime_error("Cannot allocate a unique session ID");
}

const session* session_manager::get_session(const std::string& id) const noexcept {
    const auto it = std::ranges::find(sessions_, id, &session::get_session_id);
    return it == sessions_.end() ? nullptr : it->get();
}

session& session_manager::append_session(std::unique_ptr<session> value) {
    bind(*value);
    sessions_.push_back(std::move(value));
    return *sessions_.back();
}

void session_manager::bind(session& value) const {
    value.on_save_ = on_save_;
}

const session_manager::session_list& session_manager::load_sessions() {
    if (!sessions_.empty())
        return sessions_;

    const auto directory = session_directory(settings_.get_save_location());
    if (!fs::exists(directory))
        return sessions_;

    try {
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

                session::model_slots slots{};
                if (!parse_session_models(record.at("models"), slots))
                    continue;

                append_session(std::make_unique<session>(record.at("name").get<std::string>(),
                                                         std::move(id), slots));
            } catch (const nlohmann::json::exception&) {
                // 单个损坏文件不影响同目录的其他会话。
                continue;
            }
        }
        std::ranges::sort(sessions_, {}, &session::get_session_id);
        const auto duplicates = std::ranges::unique(sessions_, {}, &session::get_session_id);
        sessions_.erase(duplicates.begin(), duplicates.end());
    } catch (...) {
        sessions_.clear();
        throw;
    }
    return sessions_;
}

void session_manager::save_session(const session& value) const {
    const auto directory = session_directory(settings_.get_save_location());
    const auto& id = value.session_id_;
    if (!valid_session_id(id))
        throw std::invalid_argument("Invalid session ID");

    const auto data = nlohmann::json(value).dump(2);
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

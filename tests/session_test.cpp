#include "sessions/session_manager.h"
#include "user_settings.h"
#include "test_helpers.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <random>
#include <set>

namespace fs = std::filesystem;

namespace {

constexpr auto active_model = models::models::Haiku;
constexpr session::model_slots one_model{&active_model, nullptr, nullptr};

std::string filename(const session& value) {
    return "session-" + value.get_session_id() + ".json";
}

void test_default_save_location() {
#ifndef _WIN32
    // 测试进程使用临时用户目录，避免触及真实会话。
    const auto home = fs::current_path() / u8"测试 用户";
    require(setenv("HOME", home.c_str(), 1) == 0 &&
            setenv("XDG_DATA_HOME", "relative", 1) == 0, "Set temporary user directories");
#endif
    user_settings settings;
    const auto location = std::get<std::string>(settings.get_setting("save_location"));
    const fs::path directory(std::u8string(location.begin(), location.end()));
    require(directory.is_absolute() && directory.filename() == "sessions" &&
            directory.parent_path().filename() == "AgentHub", "Absolute application session path");
    const auto defaults = nlohmann::json::parse(std::ifstream("user_setting.json"));
    require(defaults.at("save_location") == location && !defaults.contains("providers"),
            "First launch persists the default path and excludes runtime pointers");
    for (const auto* key : {"claude_api", "openai_api", "claude_code", "codex"}) {
        require(defaults.at(key) == "None" && std::get<std::string>(settings.get_setting(key)) == "None",
                "Config file and settings map use the same defaults");
    }

    for (const auto* config : {R"({"save_location":"","other":1})", R"({"other":2})"}) {
        std::ofstream("user_setting.json") << config;
        require(std::get<std::string>(user_settings().get_setting("save_location")) == location,
                "Default for empty or missing location");
        require(nlohmann::json::parse(std::ifstream("user_setting.json")) == nlohmann::json::parse(config),
                "Keep existing settings untouched");
    }

#ifndef _WIN32
#ifdef __APPLE__
    require(directory == home / "Library/Application Support/AgentHub/sessions", "Application Support");
#else
    require(directory == home / ".local/share/AgentHub/sessions", "Ignore relative XDG_DATA_HOME");
    const auto data = home / "data";
    require(setenv("XDG_DATA_HOME", data.c_str(), 1) == 0, "Set XDG data directory");
    require(std::get<std::string>(user_settings().get_setting("save_location")) == (data / "AgentHub/sessions").string(),
            "Honor absolute XDG_DATA_HOME");
#endif
    session_manager manager(settings);
    require(manager.load_sessions().empty() && !fs::exists(directory), "Loading does not create the directory");
    const auto& value = manager.create_session("default", one_model);
    require(fs::exists(directory / filename(value)) && session_manager(settings).load_sessions().size() == 1,
            "Creation immediately persists to the default location");
#endif
}

void test_settings_map() {
    const nlohmann::json config = {
        {"save_location", "custom"}, {"openai_api", "configured"}, {"theme", "dark"},
        {"providers", "reserved"}, {"number", 42}
    };
    std::ofstream("user_setting.json") << config;
    user_settings settings;
    require(std::get<std::string>(settings.get_setting("openai_api")) == "configured" &&
            std::get<std::string>(settings.get_setting("claude_api")) == "None" &&
            std::get<std::string>(settings.get_setting("theme")) == "dark",
            "Load known and additional string settings, preserving missing defaults");
    require(std::get<provider_slots>(settings.get_setting("providers")) == provider_slots{},
            "File values cannot replace runtime provider pointers");
    expect_error<std::out_of_range>([&] { settings.get_setting("number"); });
    expect_error<std::out_of_range>([&] { settings.get_setting("unknown"); });

    const auto& location = settings.get_settings().at("save_location");
    require(std::get<std::string>(location) == "custom", "Read the configured location from the map");
    expect_error<std::invalid_argument>([&] { settings.edit_settings("save_location", provider_slots{}); });
    expect_error<std::invalid_argument>([&] { settings.edit_settings("providers", "invalid"); });
    require(std::get<std::string>(location) == "custom", "Reject incompatible values without edits");
    settings.edit_settings("save_location", "updated");
    require(std::get<std::string>(location) == "updated" && &settings.get_setting("save_location") == &location,
            "Bulk and single reads share the edited map entry");
    require(nlohmann::json::parse(std::ifstream("user_setting.json")) == config,
            "In-memory changes leave the original config untouched");
}

void test_session_ids() {
    user_settings settings;
    settings.edit_settings("save_location", "generated");
    std::set<std::string> ids;
    {
        session_manager manager(settings);
        const auto& sessions = manager.load_sessions();
        require(&sessions == &manager.get_sessions() && sessions.empty(), "One session list");
        expect_error<std::invalid_argument>([&] { manager.create_session("disabled", {}); });
        require(sessions.empty() && !fs::exists("generated"), "Reject disabled sessions before saving");
        for (int i = 0; i < 512; ++i) {
            const auto& item = manager.create_session("same name", one_model);
            require(&item == sessions.back().get(), "Return the appended session");
            const auto& id = item.get_session_id();
            require(id.size() == 64 && id.find_first_not_of("0123456789abcdef") == std::string::npos,
                    "SHA-256 hexadecimal ID");
            require(ids.insert(id).second, "Unique IDs even with identical names");
        }
        require(sessions.size() == ids.size(), "One session per generated ID");
    }

    session_manager restarted(settings);
    const auto& restored = restarted.load_sessions();
    require(restored.size() == ids.size(), "Restore every new session without explicit saves");
    for (const auto& item : restored)
        require(ids.contains(item->get_session_id()), "Preserve generated IDs on startup");
    const auto* loaded = restored.front().get();
    const auto& next = restarted.create_session("same name", one_model);
    require(restored.size() == ids.size() + 1 && !ids.contains(next.get_session_id()),
            "New IDs differ from loaded IDs in the shared list");

    const auto capacity = restored.capacity();
    while (restored.size() <= capacity)
        restarted.create_session("force reallocation", one_model);
    require(restored.front().get() == loaded && restored[ids.size()].get() == &next,
            "Loaded and created session addresses survive vector growth");
    loaded->save();
    next.save();
    require(fs::exists(fs::path("generated") / filename(next)), "Created reference still saves after growth");
}

void test_save() {
    user_settings settings;
    expect_error<std::invalid_argument>([] { session disabled("invalid", "id0", {}); });
    session external("external", "id1", one_model);
    expect_error<std::logic_error>([&] { external.save(); });
    {
        session_manager manager(settings);
        settings.edit_settings("save_location", "");
        expect_error<std::logic_error>([&] { manager.create_session("unconfigured", one_model); });
        require(manager.get_sessions().empty(), "No session without a save location");

        settings.edit_settings("save_location", "one/nested");
        const auto& value = manager.create_session("first \"name\"", one_model);
        const fs::path file = fs::path("one/nested") / filename(value);
        require(fs::is_regular_file(file), "File exists when create_session returns");
        const auto first = nlohmann::json::parse(std::ifstream(file));
        require(first.at("name") == "first \"name\"" && first.at("session_id") == value.get_session_id(),
                "Saved session identity");
        require(first.at("models") == nlohmann::json::array({"Haiku", nullptr, nullptr}),
                "Preserve one enabled model and two disabled slots");

        // 非法 UTF-8 使首次保存的 JSON 序列化失败，已有会话应保持不变。
        expect_error<nlohmann::json::type_error>([&] { manager.create_session("\xff", one_model); });
        require(manager.get_sessions().size() == 1 && manager.get_sessions().front().get() == &value,
                "Roll back only the session whose initial save failed");
        const auto& other = [&]() -> const session& {
            auto model = models::models::Haiku;
            return manager.create_session("other", {nullptr, &model, nullptr});
        }();
        const auto& slots = other.get_models();
        require(!slots[0] && slots[1] && *slots[1] == models::models::Haiku && !slots[2],
                "Session retains enabled model after the caller's value goes out of scope");
        manager.bind(external);
        external.save();
        require(nlohmann::json::parse(std::ifstream("one/nested/session-id1.json")).at("name") == "external",
                "Save an explicitly bound session");
        std::ofstream(file) << "{}";
        value.save();
        require(nlohmann::json::parse(std::ifstream(file)) == first, "Replace the same ID");
        require(nlohmann::json::parse(std::ifstream(file.parent_path() / filename(other))).at("name") == "other",
                "Do not overwrite another ID");

        settings.edit_settings("save_location", "two");
        value.save();
        const auto updated = fs::path("two") / filename(value);
        require(nlohmann::json::parse(std::ifstream(updated)) == first,
                "Use updated settings on every save");
        for (const auto* id : {"", "../outside", "..\\outside", "X:drive"}) {
            session bad("bad", id, one_model);
            manager.bind(bad);
            expect_error<std::invalid_argument>([&] { bad.save(); });
        }

        settings.edit_settings("save_location", updated.generic_string());
        expect_error<fs::filesystem_error>([&] { value.save(); });
        require(nlohmann::json::parse(std::ifstream(updated)) == first,
                "Failed save preserves previous record");
        manager.delete_session(value.get_session_id());
        require(!fs::exists(updated) && fs::is_regular_file(file),
                "Delete the last successful save and keep older copies");
    }
    expect_error<std::logic_error>([&] { external.save(); });
}

void test_delete() {
    user_settings settings;
    settings.edit_settings("save_location", "deletion");
    session_manager manager(settings);
    const auto& first = manager.create_session("same", one_model);
    const auto& other = manager.create_session("same", one_model);
    const auto first_id = first.get_session_id();
    const auto other_id = other.get_session_id();
    const auto file = fs::path("deletion") / filename(first);

    // 切换目录后，不能按新目录拼接删除路径。
    settings.edit_settings("save_location", "elsewhere");
    fs::create_directory("elsewhere");
    const auto unrelated = fs::path("elsewhere") / file.filename();
    std::ofstream(unrelated) << "{}";
    manager.delete_session(first.get_session_id());
    require(!fs::exists(file) && fs::is_regular_file(unrelated), "Delete only the original file");
    require(!manager.get_session(first_id) && manager.get_sessions().size() == 1 &&
            manager.get_session(other_id) == &other, "Keep the other session at the same address");
    expect_error<std::out_of_range>([&] { manager.delete_session(first_id); });

    settings.edit_settings("save_location", "deletion");
    session_manager restarted(settings);
    const auto& loaded = restarted.load_sessions();
    require(loaded.size() == 1 && loaded.front()->get_session_id() == other_id,
            "Deleted session stays absent after restart");
    const auto other_file = fs::path("deletion") / filename(other);
    fs::remove(other_file);
    fs::create_directory(other_file);
    expect_error<fs::filesystem_error>([&] { restarted.delete_session(other_id); });
    require(restarted.get_session(other_id) && fs::is_directory(other_file),
            "Keep the session and refuse to remove a directory");
    fs::remove(other_file);
    restarted.delete_session(other_id);
    require(loaded.empty(), "Allow deletion when the file is already gone");
}

void test_load() {
    const fs::path source = "saved";
    std::ofstream("user_setting.json") << R"({"save_location":"saved"})";
    user_settings settings;
    require(std::get<std::string>(settings.get_setting("save_location")) == "saved", "Read save_location from user settings");

    require(session_manager(settings).load_sessions().empty() && !fs::exists(source), "Missing directory");
    fs::create_directory(source);

    const nlohmann::json record = {
        {"session_id", "a"}, {"name", "first \"session\""},
        {"models", {"Terra", "Sonnet", "Astra"}}
    };
    std::ofstream(source / "session-a.json") << record;
    std::ofstream(source / "session-b.json") <<
        R"({"session_id":"b","name":"second","models":["Sol",null,"Opus"]})";
    std::ofstream(source / "other.json") << record;
    std::ofstream(source / "session-b.json.tmp-1") << record;
    std::ofstream(source / "session-bad.json") << "{";
    std::ofstream(source / "session-mismatch.json") << record;
    std::ofstream(source / "session-unknown.json") <<
        R"({"session_id":"unknown","name":"bad","models":["Sol","Unknown","Opus"]})";
    std::ofstream(source / "session-short.json") <<
        R"({"session_id":"short","name":"bad","models":["Sol"]})";
    std::ofstream(source / "session-disabled.json") <<
        R"({"session_id":"disabled","name":"bad","models":[null,null,null]})";
    fs::create_directory(source / "session-dir.json");

    session_manager manager(settings);
    const auto& loaded = manager.load_sessions();
    require(loaded.size() == 2 && loaded[0]->get_session_id() == "a" &&
            loaded[1]->get_session_id() == "b", "Only valid sessions in ID order");
    require(loaded[0]->get_name() == record.at("name").get<std::string>() &&
            loaded[0]->get_models()[0] && *loaded[0]->get_models()[0] == models::models::Terra,
            "Restore legacy name and models");
    require(!loaded[1]->get_models()[1], "Restore a disabled model as nullptr");
    require(fs::file_size(source / "session-a.json") == record.dump().size(), "Loading does not rewrite files");
    require(!manager.get_session("disabled") && fs::exists(source / "session-disabled.json"),
            "Skip all-disabled records without deleting them");
    const auto& draft = manager.create_session("draft", {nullptr, nullptr, &active_model});
    require(loaded.size() == 3 && loaded.back()->get_session_id() == draft.get_session_id(),
            "Append new sessions to loaded ones");
    require(manager.load_sessions().size() == 3, "Do not duplicate or discard sessions");

    settings.edit_settings("save_location", "saved/session-a.json");
    session_manager failing(settings);
    expect_error<fs::filesystem_error>([&] { failing.load_sessions(); });
    require(failing.get_sessions().empty(), "Read failure leaves no partial list");

    settings.edit_settings("save_location", "restored");
    for (const auto& value : loaded)
        value->save();
    require(nlohmann::json::parse(std::ifstream("restored/session-a.json")) == record,
            "Loaded session saves all fields via delegate");
    require(nlohmann::json::parse(std::ifstream("restored/session-b.json")) ==
            nlohmann::json::parse(std::ifstream(source / "session-b.json")),
            "Every loaded session is bound");
    require(fs::exists(fs::path("restored") / filename(draft)), "New session saves alongside loaded ones");
    require(session_manager(settings).load_sessions().size() == 3, "Restart with old and new IDs");

    settings.edit_settings("save_location", "");
    expect_error<std::logic_error>([&] { session_manager(settings).load_sessions(); });
    settings.edit_settings("save_location", "empty");
    fs::create_directory("empty");
    require(session_manager(settings).load_sessions().empty(), "Empty directory");
}

}  // namespace

int main() {
    const auto previous = fs::current_path();
    const auto root = fs::temp_directory_path() / ("agenthub-save-" + std::to_string(std::random_device{}()));
    if (!fs::create_directory(root))
        return 1;
    int status = 0;
    try {
        fs::current_path(root);
        test_default_save_location();
        test_settings_map();
        test_session_ids();
        test_save();
        test_load();
        test_delete();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        status = 1;
    }
    fs::current_path(previous);
    fs::remove_all(root);
    return status;
}

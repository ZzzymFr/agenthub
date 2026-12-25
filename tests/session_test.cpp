#include "sessions/session_manager.h"
#include "user_settings.h"
#include "test_helpers.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <random>

namespace fs = std::filesystem;

namespace {

void test_save() {
    user_settings settings;
    session external("external", "id1");
    expect_error<std::logic_error>([&] { external.save(); });
    {
        session_manager manager(settings);
        auto& value = manager.create_session("first \"name\"", "id1");
        settings.set_save_location("");
        expect_error<std::logic_error>([&] { value.save(); });

        settings.set_save_location("one/nested");
        auto& other = manager.create_session("other", "id2");
        value.save();
        other.save();
        const fs::path file = "one/nested/session-id1.json";
        const auto first = nlohmann::json::parse(std::ifstream(file));
        require(first.at("name") == "first \"name\"" && first.at("session_id") == "id1",
                "Saved session identity");
        require(first.at("models") == nlohmann::json::array({"Haiku", "Haiku", "Haiku"}),
                "Saved session models");

        manager.bind(external);
        external.save();
        require(nlohmann::json::parse(std::ifstream(file)).at("name") == "external",
                "Replace the same ID");
        require(nlohmann::json::parse(std::ifstream("one/nested/session-id2.json")).at("name") == "other",
                "Do not overwrite another ID");

        settings.set_save_location("two");
        value.save();
        require(nlohmann::json::parse(std::ifstream("two/session-id1.json")) == first,
                "Use updated settings on every save");
        for (const auto* id : {"", "../outside", "..\\outside", "X:drive"}) {
            session bad("bad", id);
            manager.bind(bad);
            expect_error<std::invalid_argument>([&] { bad.save(); });
        }

        settings.set_save_location("two/session-id1.json");
        expect_error<fs::filesystem_error>([&] { value.save(); });
        require(nlohmann::json::parse(std::ifstream("two/session-id1.json")) == first,
                "Failed save preserves previous record");
    }
    expect_error<std::logic_error>([&] { external.save(); });
}

void test_load() {
    const fs::path source = "saved";
    std::ofstream("user_setting.json") << R"({"save_location":"saved"})";
    user_settings settings;
    require(settings.get_save_location() == "saved", "Read save_location from user settings");

    session_manager manager(settings);
    require(manager.load_sessions().empty() && !fs::exists(source), "Missing directory");
    auto& draft = manager.create_session("unsaved", "draft");
    manager.create_session("second", "b").save();

    const nlohmann::json record = {
        {"session_id", "a"}, {"name", "first \"session\""},
        {"models", {"Terra", "Sonnet", "Astra"}}
    };
    std::ofstream(source / "session-a.json") << record;
    std::ofstream(source / "other.json") << record;
    std::ofstream(source / "session-b.json.tmp-1") << record;
    std::ofstream(source / "session-bad.json") << "{";
    std::ofstream(source / "session-mismatch.json") << record;
    std::ofstream(source / "session-unknown.json") <<
        R"({"session_id":"unknown","name":"bad","models":["Sol","Unknown","Opus"]})";
    std::ofstream(source / "session-short.json") <<
        R"({"session_id":"short","name":"bad","models":["Sol"]})";
    fs::create_directory(source / "session-dir.json");

    const auto& loaded = manager.load_sessions();
    require(loaded.size() == 2 && loaded[0].get_session_id() == "a" &&
            loaded[1].get_session_id() == "b", "Only valid sessions in ID order");
    require(loaded[0].get_name() == record.at("name").get<std::string>() &&
            loaded[0].get_models()[0] == models::models::Terra, "Restore name and models");
    require(manager.load_sessions().size() == 2, "Reload does not duplicate sessions");

    settings.set_save_location("saved/session-a.json");
    expect_error<fs::filesystem_error>([&] { manager.load_sessions(); });
    require(loaded.size() == 2, "Read failure keeps last successful list");

    settings.set_save_location("restored");
    for (const auto& value : loaded)
        value.save();
    require(nlohmann::json::parse(std::ifstream("restored/session-a.json")) == record,
            "Loaded session saves all fields via delegate");
    require(nlohmann::json::parse(std::ifstream("restored/session-b.json")) ==
            nlohmann::json::parse(std::ifstream(source / "session-b.json")),
            "Every loaded session is bound");
    draft.save();
    require(manager.load_sessions().size() == 3, "Reload latest directory and keep created references");

    settings.set_save_location("");
    expect_error<std::logic_error>([&] { manager.load_sessions(); });
    settings.set_save_location("empty");
    fs::create_directory("empty");
    require(manager.load_sessions().empty(), "Empty directory replaces old list");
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
        test_save();
        test_load();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        status = 1;
    }
    fs::current_path(previous);
    fs::remove_all(root);
    return status;
}

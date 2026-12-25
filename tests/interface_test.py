"""通过标准输入输出验证常驻进程的 JSON Lines 协议。"""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def exchange(process, message):
    line = message if isinstance(message, str) else json.dumps(message, ensure_ascii=False)
    process.stdin.write(line + "\n")
    process.stdin.flush()
    # 在关闭 stdin 前读到响应，验证服务端会立即刷新。
    return json.loads(process.stdout.readline())


def main(executable, root):
    config = root / "user_setting.json"
    original = {"save_location": "sessions", "theme": "dark", "providers": "reserved"}
    config.write_text(json.dumps(original), encoding="utf-8")
    directory = root / "sessions"
    with subprocess.Popen([executable], cwd=root, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          encoding="utf-8") as process:
        def request(request_id, method, **params):
            response = exchange(process, {"id": request_id, "method": method, "params": params})
            assert response["id"] == request_id and "error" not in response, response
            return response["result"]

        initial = exchange(process, {"id": "settings", "method": "get_settings"})["result"]
        assert initial["save_location"] == "sessions" and initial["theme"] == "dark"
        assert "providers" not in initial and initial["codex"] == "None"
        assert request("change", "edit_settings", term="theme", item="浅色") is True
        assert request("read", "get_setting", key="theme") == "浅色"
        assert request("add", "edit_settings", key="locale", value="zh-CN") is True
        edited = dict(initial, theme="浅色", locale="zh-CN")
        assert request("read-all", "get_settings") == edited
        assert request(0, "get_sessions") == []
        for params in [{"name": "missing"}, {"name": "disabled", "models": [None] * 3}]:
            response = exchange(process, {"id": "disabled", "method": "create_session", "params": params})
            assert response["id"] == "disabled" and "result" not in response
            assert response["error"]["code"] == "invalid_params", response
            assert "at least one" in response["error"]["message"], response
        assert request("empty", "get_sessions") == []
        assert not directory.exists()
        name = '草稿 "一"\n第二行'
        enabled = [None, "Sonnet", None]
        created = request("create-1", "create_session", name=name, models=enabled)
        assert created["name"] == name and created["models"] == enabled
        session_id = created["session_id"]
        file = directory / ("session-" + session_id + ".json")
        assert json.loads(file.read_text(encoding="utf-8")) == created

        for message, expected_id, code in [
            ("{", None, "parse_error"),
            ([], None, "invalid_request"),
            ({"id": True, "method": "get_sessions"}, None, "invalid_request"),
            ({"id": 2, "method": "not_registered"}, 2, "method_not_found"),
            ({"id": "absent", "method": "get_setting", "params": {"key": "missing"}},
             "absent", "setting_not_found"),
            ({"id": "reserved", "method": "get_setting", "params": {"key": "providers"}},
             "reserved", "invalid_params"),
            ({"id": "providers", "method": "edit_settings", "params": {"term": "providers", "item": "x"}},
             "providers", "invalid_params"),
            ({"id": "type", "method": "edit_settings", "params": {"key": "theme", "value": 123}},
             "type", "invalid_params"),
            ({"id": "bad-path", "method": "edit_settings", "params": {"key": "save_location", "value": "a\0b"}},
             "bad-path", "invalid_params"),
            ({"id": "manual", "method": "save_session", "params": {"session_id": session_id}},
             "manual", "method_not_found"),
            ({"id": 3, "method": "create_session", "params": []}, 3, "invalid_params"),
            ({"id": 4, "method": "create_session"}, 4, "invalid_params"),
            ({"id": 5, "method": "create_session", "params": {"name": 1}}, 5, "invalid_params"),
            ({"id": 6, "method": "get_session", "params": {"session_id": "missing"}},
             6, "session_not_found"),
            ({"id": "unknown", "method": "rename_session", "params": {
                "session_id": "missing", "new_name": "新名称"}}, "unknown", "session_not_found"),
            ({"id": "no-id", "method": "rename_session", "params": {"new_name": "新名称"}},
             "no-id", "invalid_params"),
            ({"id": "no-name", "method": "rename_session", "params": {"session_id": session_id}},
             "no-name", "invalid_params"),
            ({"id": "bad-name", "method": "rename_session", "params": {
                "session_id": session_id, "new_name": 1}}, "bad-name", "invalid_params"),
            ({"id": "two-names", "method": "rename_session", "params": {
                "session_id": session_id, "new_name": "甲", "name": "乙"}}, "two-names", "invalid_params"),
            ({"id": "delete-no-id", "method": "delete_session"}, "delete-no-id", "invalid_params"),
            ({"id": "delete-type", "method": "delete_session", "params": {"session_id": 1}},
             "delete-type", "invalid_params"),
            ({"id": "delete-missing", "method": "delete_session", "params": {"session_id": "missing"}},
             "delete-missing", "session_not_found"),
            ({"id": "bad-mix", "method": "create_session", "params": {
                "name": "bad", "models": [None, "Unknown", None]}}, "bad-mix", "invalid_params"),
            ({"id": "short", "method": "create_session", "params": {
                "name": "bad", "models": [None]}}, "short", "invalid_params"),
        ]:
            response = exchange(process, message)
            assert response["id"] == expected_id and "result" not in response, response
            assert response["error"]["code"] == code, response

        assert request(7, "get_session", session_id=session_id) == created
        assert exchange(process, {"id": 8, "methods": "get_sessions"}) == {"id": 8, "result": [created]}
        assert request(9, "get_settings") == edited
        slots = ["Haiku", None, "Terra"]
        mixed = request("mixed", "create_session", name="mixed", models=slots)
        assert mixed["models"] == slots
        assert request("all", "get_sessions") == [created, mixed]
        renamed = dict(created, name='定稿 "一"\n第二行')
        assert request("rename", "rename_session", session_id=session_id, new_name=renamed["name"]) == renamed
        assert request("renamed", "get_session", session_id=session_id) == renamed
        assert request("after-rename", "get_sessions") == [renamed, mixed]
        assert json.loads(file.read_text(encoding="utf-8")) == created
        assert request("path", "edit_settings", key="save_location", value="新目录") is True
        moved = request("create-next", "create_session", name="next", models=enabled)
        new_file = root / "新目录" / ("session-" + moved["session_id"] + ".json")
        assert json.loads(new_file.read_text(encoding="utf-8")) == moved
        assert request("delete", "delete_session", session_id=moved["session_id"]) is True
        assert not new_file.exists()
        assert request("remaining", "get_sessions") == [renamed, mixed]
        for method in ["get_session", "delete_session"]:
            response = exchange(process, {"id": method, "method": method,
                                          "params": {"session_id": moved["session_id"]}})
            assert response["id"] == method and response["error"]["code"] == "session_not_found", response
        assert json.loads(file.read_text(encoding="utf-8")) == created
        assert json.loads(config.read_text(encoding="utf-8")) == original
        process.stdin.close()
        assert process.wait(timeout=5) == 0 and process.stdout.read() == ""

    # 重启后在一次写入中发送多条请求，校验恢复、顺序和每行一条响应。
    rename_loaded = {"id": 12, "method": "rename_session",
                     "params": {"session_id": session_id, "name": mixed["name"]}}
    delete_loaded = {"id": 13, "method": "delete_session", "params": {"session_id": mixed["session_id"]}}
    result = subprocess.run([executable], cwd=root, encoding="utf-8", stdout=subprocess.PIPE,
                            input='{"id":10,"method":"get_sessions"}\n{"id":11,"method":"get_settings"}\n'
                                  + json.dumps(rename_loaded) + "\n" + json.dumps(delete_loaded) + "\n",
                            check=True, timeout=5)
    restored = sorted([created, mixed], key=lambda item: item["session_id"])
    assert [json.loads(line) for line in result.stdout.splitlines()] == [
        {"id": 10, "result": restored}, {"id": 11, "result": initial},
        {"id": 12, "result": dict(created, name=mixed["name"])}, {"id": 13, "result": True}]
    assert not (directory / ("session-" + mixed["session_id"] + ".json")).exists()
    assert json.loads(file.read_text(encoding="utf-8")) == created


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as temp:
        main(str(Path(sys.argv[1]).resolve()), Path(temp))

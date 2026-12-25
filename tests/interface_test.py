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
    (root / "user_setting.json").write_text('{"save_location":"sessions"}', encoding="utf-8")
    directory = root / "sessions"
    with subprocess.Popen([executable], cwd=root, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          encoding="utf-8") as process:
        def request(request_id, method, **params):
            response = exchange(process, {"id": request_id, "method": method, "params": params})
            assert response["id"] == request_id and "error" not in response, response
            return response["result"]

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
            ({"id": 3, "method": "create_session", "params": []}, 3, "invalid_params"),
            ({"id": 4, "method": "create_session"}, 4, "invalid_params"),
            ({"id": 5, "method": "create_session", "params": {"name": 1}}, 5, "invalid_params"),
            ({"id": 6, "method": "get_session", "params": {"session_id": "missing"}},
             6, "session_not_found"),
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
        file.unlink()
        assert request(9, "save_session", session_id=session_id) is True
        assert json.loads(file.read_text(encoding="utf-8")) == created
        slots = ["Haiku", None, "Terra"]
        mixed = request("mixed", "create_session", name="mixed", models=slots)
        assert mixed["models"] == slots
        assert request("all", "get_sessions") == [created, mixed]
        process.stdin.close()
        assert process.wait(timeout=5) == 0 and process.stdout.read() == ""

    # 重启后在一次写入中发送多条请求，校验恢复、顺序和每行一条响应。
    result = subprocess.run([executable], cwd=root, encoding="utf-8", stdout=subprocess.PIPE,
                            input='{"id":10,"method":"get_sessions"}\n{"id":11,"method":"get_sessions"}\n',
                            check=True, timeout=5)
    restored = sorted([created, mixed], key=lambda item: item["session_id"])
    assert [json.loads(line) for line in result.stdout.splitlines()] == [
        {"id": 10, "result": restored}, {"id": 11, "result": restored}]


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as temp:
        main(str(Path(sys.argv[1]).resolve()), Path(temp))

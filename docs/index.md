# AgentHub C++ 接口文档

构建 CMake 目标 `agenthub` 可生成命令行程序。程序启动时读取当前工作目录的 `user_setting.json`，文件缺失时创建默认配置。程序加载一次会话，随后等待标准输入中的 JSON 请求。关闭输入管道即可退出。

主程序和测试通过 CMake 对象库 `agenthub_core` 共用通用多播委托、会话读写和跨平台网络客户端。

## Electron 调用

Electron 主进程通过 `spawn` 启动一次程序。双方使用 UTF-8 JSON Lines，每条消息以换行结束。标准输出只发送响应，标准错误输出诊断信息。Electron 应按行解析响应，一次读取可能只收到半行，也可能包含多行。

下面的函数接收可执行文件绝对路径、存放配置的可写工作目录和处理响应的回调。返回的子进程可以继续接收请求。应用退出时调用 `child.stdin.end()`。

```js
const { spawn } = require('node:child_process');
const { createInterface } = require('node:readline');

function startAgentHub(executable, cwd, onResponse) {
    const child = spawn(executable, [], { cwd, windowsHide: true });
    child.on('error', console.error);
    child.stderr.pipe(process.stderr, { end: false });
    const lines = createInterface({ input: child.stdout, crlfDelay: Infinity });
    lines.on('line', line => onResponse(JSON.parse(line)));
    return child;
}

function createSession(child, id, name, models) {
    const request = { id, method: 'create_session', params: { name, models } };
    child.stdin.write(JSON.stringify(request) + '\n');
}
```

请求的 `id` 使用整数或字符串，响应会原样带回。同一时间有多个请求时，为每条请求分配不同的 ID。实际会话由 C++ 管理，后续操作用返回的 `session_id` 定位会话。

| method | params 对象 | result |
| --- | --- | --- |
| `create_session` | `{"name":"草稿","models":["Haiku",null,"Terra"]}` | 保存成功后的会话对象，包含 `session_id`、`name`、`models` |
| `get_session` | `{"session_id":"已有的会话 ID"}` | 对应的会话对象 |
| `get_sessions` | 可省略 | 当前全部会话的数组 |
| `save_session` | `{"session_id":"已有的会话 ID"}` | 保存成功时为 `true` |

`create_session` 必须提供 `models` 数组，恰好包含三个位置，至少启用一个模型。每个位置使用 models::models 中的系列名称或 `null`。例如 `[null,"Sonnet",null]` 仅启用第二个模型。省略 `models` 或传入 `[null,null,null]` 时返回 `invalid_params`，不会创建会话或写入文件。会话文件和响应都保留空位。

成功响应示例为 `{"id":1,"result":[]}`。失败响应示例为 `{"id":2,"error":{"code":"session_not_found","message":"Session not found"}}`。无法解析 JSON 或无法识别请求 ID 时，响应的 `id` 为 `null`。每次只处理一条请求，单条请求出错后继续接收下一条。

input_adapter::run() 通过 input_adapter::receive() 逐行分发，调用 input_adapter::bind() 注册的函数。方法名字段也兼容 `methods`，两种写法只能选其一。省略 `params` 时处理函数收到空对象。处理函数返回的 JSON 由 output_adapter::reply() 发送。可预期的业务错误可抛出 input_adapter::request_error，由 output_adapter::error() 返回。未注册的函数无法通过该接口调用。

## 绑定和广播

包含 `delegate.h` 即可单独使用委托。通过 delegate::bind() 注册函数、Lambda 或成员函数，调用 delegate::broadcast() 时按注册顺序同步执行。绑定成员函数时，第一个参数可以是对象引用或指针。委托不延长目标对象的生命周期。

```cpp
#include "delegate.h"
#include <iostream>
#include <string>

void print_name(const std::string& name) { std::cout << name << '\n'; }

struct observer {
    std::string last;
    void remember(const std::string& name) { last = name; }
};

void notify() {
    observer view;
    delegate<const std::string&> changed;
    changed.bind(print_name);
    changed.bind(view, &observer::remember);
    changed.broadcast("draft");
}
```

每次绑定都会新增一次调用。广播期间新增的监听函数从下一次广播生效。如果某个监听函数抛出异常，后续监听函数不会执行，异常由广播调用方处理。

## 会话保存目录

user_settings 首次创建 `user_setting.json` 时，将当前用户的默认会话目录写入 `save_location`。已有配置中的非空路径优先。旧配置缺少该字段或值为 `""` 时，程序在内存中使用默认路径，保留原文件。下表中的环境变量表示系统目录，自定义路径按原值读取，不展开环境变量或 `~`。

| 平台 | 默认会话目录 |
| --- | --- |
| Windows | `%LOCALAPPDATA%\AgentHub\sessions`，通过系统的 `FOLDERID_LocalAppData` 获取 |
| macOS | `~/Library/Application Support/AgentHub/sessions` |
| Linux | `$XDG_DATA_HOME/AgentHub/sessions`，变量为空、未设置或为相对路径时使用 `~/.local/share/AgentHub/sessions` |

创建第一个会话时会自动创建保存目录。可用 user_settings::get_save_location() 获取实际路径，或用 user_settings::set_save_location() 临时指定目录。运行时显式调用 `set_save_location("")` 会清空当前目录设置。

## 保存会话

session_manager 在构造时将保存函数绑定到 `delegate<const session&>`。session_manager::create_session() 为新会话绑定该委托并立即调用 session::save()。管理器收到广播后读取 user_settings::get_save_location()，将会话写入 JSON 文件。首次保存成功后才返回会话引用。如果保存失败，管理器会从列表移除本次创建的会话并抛出异常。

```cpp
#include "sessions/session_manager.h"
#include "user_settings.h"

void save_example() {
    user_settings settings;
    session_manager manager(settings);
    manager.load_sessions();
    const auto first = models::models::Haiku;
    const auto third = models::models::Terra;
    manager.create_session("草稿", {&first, nullptr, nullptr});
    manager.create_session("另一个草稿", {&first, nullptr, &third});
}
```

session_manager::create_session() 对 32 字节随机数计算 SHA-256，得到由 64 个小写十六进制字符组成的 ID。同名会话可以共存。创建时会检查列表中的 ID 和当前保存目录中的文件名，遇到冲突会重新生成。连续 8 次冲突会抛出异常，不会添加重复会话。

示例自动生成两个 `session-<ID>.json` 文件，分别包含 `session_id`、`name` 和 `models`。后续调用 session::save() 会替换该目录中的同名文件。修改保存目录不会迁移已有文件。

session::get_models() 返回三个只读模型指针。使用前先检查指针是否为空。构造会话时读取传入的枚举值，随后指向程序内的静态常量，因此局部变量离开作用域后仍可使用会话。调用方无需释放这些指针。

管理器通过一个 `std::vector<std::unique_ptr<session>>` 持有会话。可用 `auto& item = *sessions[i]` 保留会话引用。追加会话导致列表扩容时，已有会话的地址保持不变，列表迭代器和指向 `unique_ptr` 元素的引用可能失效。管理器销毁时，其持有的会话也会销毁。

独立创建的会话可通过 session_manager::bind() 关联或更换管理器，不会加入列表。设置对象应比管理器存活更久。没有有效管理器或未设置目录时，保存会抛出 `std::logic_error`。

## 加载会话

程序启动时先调用一次 session_manager::load_sessions()，管理器会按 ID 排序并绑定保存委托。后续新建的会话追加到同一列表，通过 session_manager::get_sessions() 随时读取全部会话。

```cpp
#include "sessions/session_manager.h"
#include "user_settings.h"

void load_example() {
    user_settings settings;
    session_manager manager(settings);
    manager.load_sessions();
}
```

加载只扫描指定目录中的普通 `session-<ID>.json` 文件。符号链接、损坏的 JSON、模型列表无效或文件名与 ID 不匹配的记录会被跳过。三个位置全部为 `null` 的旧记录会被跳过，原文件保留。目录不存在时返回空列表。未设置目录时抛出 `std::logic_error`。

加载不会写回旧文件。旧会话保留原 ID，再次保存时沿用原文件名。读取目录或文件失败时列表保持为空。列表已有会话时再次调用 session_manager::load_sessions() 会直接返回当前列表。

## 选择网络接口

包含 `network/client.h` 即可使用。构建步骤和完整示例见[网络接口指南](network.md)。

| 需求 | 入口 | 如何判断结果 |
| --- | --- | --- |
| 获取资源或提交请求 | network::http_client::get() 和 network::http_client::post() | 查看 network::response::ok() 和 network::response::body |
| 接收服务器发送事件 | network::http_client::post_sse() | 每条 network::sse_event 触发一次回调，主动中止时 network::response::stopped 为真 |
| 在一条连接上多次收发文本 | network::websocket::send_text() 和 network::websocket::receive_text() | 收到关闭帧时接收函数返回 false，继续通信需要新建连接 |

使用 network::options 调整超时和接收大小限制。同一客户端实例应串行使用。HTTP 错误响应可以通过状态码和响应体检查，传输失败会抛出异常。流式推理是否成功还需要根据服务端的结束事件判断。

## 其他公开类型

- models::models 用于在应用内区分模型系列。
- provider::type 区分 API 与订阅计划。服务商和工具仍处于声明阶段。

## 生成文档

安装 Doxygen 后，在项目根目录运行 `doxygen Doxyfile`，打开 `docs/html/index.html`。此方式只读取公开头文件和 Markdown 文档，无需构建 libcurl。

也可以在安装 Doxygen 后重新配置 CMake，单独构建 `docs` 目标。生成的首页位于 `build/docs/html/index.html`。

```sh
cmake -S . -B build
cmake --build build --target docs
```

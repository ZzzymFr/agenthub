# AgentHub C++ 接口文档

AgentHub 提供通用多播委托、会话读写和跨平台网络客户端。应用链接 CMake 目标 `agenthub` 后，按需包含相应头文件。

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

## 保存会话

session_manager 在构造时将保存函数绑定到 `delegate<const session&>`。通过 session_manager::create_session() 创建的会话会自动关联该委托。session::save() 只负责广播当前会话，管理器接收通知后读取 user_settings::get_save_location()，再写入对应的 JSON 文件。

```cpp
#include "sessions/session_manager.h"
#include "user_settings.h"

void save_example() {
    user_settings settings;
    settings.set_save_location("data/sessions");
    session_manager manager(settings);
    auto& draft = manager.create_session("草稿", "demo");
    draft.save();
}
```

示例写入 `data/sessions/session-demo.json`，文件包含 `session_id`、`name` 和 `models`。首次保存自动创建目录，再次保存相同 ID 会替换该目录中的同名文件。修改保存目录只影响后续保存。

已有会话可通过 session_manager::bind() 关联或更换管理器。设置对象应比管理器存活更久。管理器销毁后，不要使用它返回的会话引用。独立持有的会话在管理器销毁后需要重新绑定。没有有效管理器或未设置目录时，保存会抛出 `std::logic_error`。

## 加载会话

user_settings 构造时读取当前工作目录下 `user_setting.json` 的 `save_location` 字段。也可调用 user_settings::set_save_location() 在内存中指定目录。session_manager::load_sessions() 每次读取当前目录，返回按会话 ID 排序的列表。加载的会话已绑定保存委托，可直接调用 session::save()。

```cpp
#include "sessions/session_manager.h"
#include "user_settings.h"

void load_example() {
    user_settings settings;
    settings.set_save_location("data/sessions");
    session_manager manager(settings);
    const auto& sessions = manager.load_sessions();
    for (const auto& item : sessions) {
        if (item.get_session_id() == "demo")
            item.save();
    }
}
```

加载只扫描指定目录中的普通 `session-<ID>.json` 文件。符号链接、损坏的 JSON、模型列表无效或文件名与 ID 不匹配的记录会被跳过。目录不存在时返回空列表。未设置目录时抛出 `std::logic_error`。

下次成功加载会替换列表，之前的元素引用随之失效。需要保留某条记录时可按值复制。加载不会使 session_manager::create_session() 创建的会话引用失效。读取目录或文件失败时，管理器保留上次成功加载的列表。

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

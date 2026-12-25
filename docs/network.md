# AgentHub 网络接口

程序和测试链接 CMake 对象库 `agenthub_core`，包含 `network/client.h` 即可使用网络接口。公开的用户设置接口使用 C++17 的 `std::variant`，项目本身使用 C++23 构建。

## 构建

使用 CMake 3.21 或更新版本，准备 C 和 C++ 编译器。默认配置下载 curl 8.24.0 源码，校验 SHA-256 后静态链接 libcurl，包含 HTTPS 和 WSS 支持。

会话保存使用 C++23 的独占文件创建模式和 nlohmann/json。CMake 优先使用已安装的 nlohmann/json 3.11 以上版本，否则下载并校验 3.12.0。离线构建可指定 `-DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=<已解压的 JSON 源码绝对路径>`。

会话 ID 的随机数生成和 SHA-256 计算在 Windows 10 及以上使用系统的 BCrypt，在 macOS 和 Linux 使用 OpenSSL 的 libcrypto。后两个平台即使使用系统 libcurl，也需要 OpenSSL 开发文件。

| 平台 | 默认 TLS 配置 | 输出 |
| --- | --- | --- |
| Windows | 系统 Schannel | `agenthub.exe` |
| macOS | OpenSSL 和 Apple SecTrust，需要 OpenSSL 开发文件 | `agenthub` |
| Linux | OpenSSL，需要开发文件和可信 CA 证书 | `agenthub` |

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

在 macOS 和 Linux 使用 Ninja 或 Make 构建后，运行 `./build/agenthub`。在 Windows 使用 Visual Studio 生成器时，运行 `.\build\Release\agenthub.exe`。

CMake 找不到 OpenSSL 时可指定 `-DOPENSSL_ROOT_DIR=<安装目录>`。离线构建时可指定 `-DFETCHCONTENT_SOURCE_DIR_CURL=<已解压的 curl 8.24.0 源码绝对路径>`。使用已安装的 libcurl 8.6 或更新版本时指定 `-DAGENTHUB_USE_SYSTEM_CURL=ON`，其协议支持取决于实际编译选项。发布内置版本时一并保留构建目录中的 `curl-LICENSE.txt`，并检查所链接 TLS 和压缩库的部署依赖。

## HTTP 和 SSE

```cpp
#include "network/client.h"
#include <iostream>

void stream(const std::string& endpoint, const std::string& token, const std::string& json) {
    network::http_client client;
    network::headers fields{"Authorization: Bearer " + token, "Content-Type: application/json"};
    auto reply = client.post_sse(endpoint, json, [](const network::sse_event& event) {
        std::cout << event.event << " " << event.data << '\n';
        return true;
    }, fields);
    if (!reply.ok())
        std::cerr << "HTTP " << reply.status << '\n';
}
```

- 调用 `get(url, fields)` 或 `post(url, body, fields)` 获取完整的 `response.body`。请求体按原始字节发送，调用方指定内容类型。
- `post_sse` 自动添加 `Accept: text/event-stream`，按完整事件回调。返回 `false` 可中止接收，此时 `response.stopped` 为真。非 2xx 响应保留状态码和错误体，不触发事件回调。
- 同一客户端串行复用连接。回调在请求线程运行，不要从回调重入同一客户端。网络错误抛出 `std::runtime_error`，超出接收大小限制抛出 `std::length_error`。回调抛出的异常会传回调用方。

## WebSocket

```cpp
#include "network/client.h"

bool exchange(const std::string& url, const network::headers& fields,
              const std::string& request, std::string& first_message) {
    if (!network::websocket::supported())
        return false;
    network::websocket ws(url, fields);
    ws.send_text(request);
    return ws.receive_text(first_message);
}
```

保留同一个 `websocket` 实例即可连续收发。每次 `receive_text` 读取一条完整文本消息，对端正常关闭时返回 `false`。可主动调用 `close()`，实例析构时也会释放连接。收发失败后需要重新建连。

`network::options` 默认连接超时 10 秒，单次 HTTP 请求或 WebSocket 收发时限 120 秒，接收上限 16 MiB。可通过构造函数调整。生产环境使用 HTTPS 或 WSS。网络层不自动重发请求，协议切换、上下文恢复和业务完成事件由调用方处理。

## 本地验证

测试需要 Python 3.7 以上的标准库，仅在回环地址监听随机端口。配置时添加 `-DAGENTHUB_BUILD_TESTS=ON`，构建后执行 `ctest --test-dir build -C Release --output-on-failure`。系统库缺少 WSS 时跳过 WebSocket 测试，默认内置库则要求该测试通过。

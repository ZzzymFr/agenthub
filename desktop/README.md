# AgentHub 桌面端

使用 Node.js 22.12.0 或更高版本。在项目根目录运行以下命令。

```sh
cd desktop
npm ci
npm start
```

首次启动时 Electron 会按需下载运行时。后续在 `desktop/` 下运行 `npm start` 即可。

在 CLion 中打开仓库根目录，安装依赖后，从右上角的运行配置列表选择 **AgentHub Desktop**，点击运行。该配置调用 `desktop/package.json` 中的 `start` 脚本。

`main.js` 创建窗口后直接加载本地主页。`renderer.js` 处理侧栏、模型选择和快捷提示，`preferences.js` 处理图像设置，`language.js` 提供中英文界面。

点击侧栏左下角的「设置」打开图像面板。点击「← 退出设置」或按 Esc 返回。字号、字体、主题和语言即时生效。主页右上角的主题按钮和设置页使用同一项偏好。

## 图像设置

Electron 主进程通过 `graphic-store.js` 将四项偏好保存到 `app.getPath('userData')` 下的 `graphic.json`。macOS 默认路径为 `~/Library/Application Support/AgentHub/graphic.json`。首次启动时自动创建文件。

| 字段 | 可选值 | 默认值 |
| --- | --- | --- |
| `fontSize` | 12 至 18 的整数，单位为像素 | `14` |
| `fontFamily` | `serif`、`system`、`sans`、`mono`、`pingfang`、`heiti`、`hiragino`、`stsong`、`avenir`、`baskerville`、`courier` | `serif` |
| `theme` | `system`、`light`、`dark` | `system` |
| `language` | `locales/` 中的语言代码，内置 `zh-CN`、`en` | `zh-CN` |

首次启动或字体配置无效时使用衬线字体。已保存的有效选择会保留。`graphic-options.mjs` 定义字体预设，字体缺失或不支持某个字符时按预设顺序使用本机的后备字体。

桌面端不启动 C++ 后端。输入内容和模型选择只保留在当前页面中。点击发送会提示尚未连接模型并保留草稿。

## 添加界面语言

1. 复制 `desktop/locales/zh-CN.json` 或 `desktop/locales/en.json`，在同一目录用目标语言代码命名，例如 `ja.json`。
2. 保留键名，将 `language.name` 改为该语言的自称，例如「日本語」，再翻译其他字符串。
3. 重启桌面端，在「设置 → 图像 → 语言」中选择新语言。应用会自动识别文件，缺少的键会回退到简体中文。

# AgentHub 桌面端

使用 Node.js 22.12.0 或更高版本。在项目根目录运行以下命令。

```sh
cd desktop
npm ci
npm start
```

首次启动时 Electron 会按需下载运行时。后续在 `desktop/` 下运行 `npm start` 即可。

`main.js` 负责窗口生命周期，界面由本地的 `index.html` 和 `style.css` 渲染。当前版本只创建窗口，可独立于 C++ 后端运行。

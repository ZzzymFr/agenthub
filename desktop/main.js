const { app, BrowserWindow } = require('electron');
const path = require('node:path');

function createWindow() {
    const window = new BrowserWindow({
        title: 'AgentHub',
        width: 1200,
        height: 800,
        minWidth: 640,
        minHeight: 480,
        show: false,
        webPreferences: {
            contextIsolation: true,
            nodeIntegration: false,
            sandbox: true,
        },
    });

    window.once('ready-to-show', () => window.show());
    window.loadFile(path.join(__dirname, 'index.html')).catch(error => {
        console.error('无法加载 AgentHub 主窗口', error);
        app.exit(1);
    });
}

app.whenReady().then(() => {
    createWindow();

    app.on('activate', () => {
        if (BrowserWindow.getAllWindows().length === 0) {
            createWindow();
        }
    });
});

app.on('window-all-closed', () => {
    if (process.platform !== 'darwin') {
        app.quit();
    }
});

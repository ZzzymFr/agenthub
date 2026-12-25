const { app, BrowserWindow, ipcMain } = require('electron');
const path = require('node:path');
const { loadGraphics, saveGraphics } = require('./graphic-store');
const locales = require('./locale-store');

function createWindow() {
    const window = new BrowserWindow({
        title: 'AgentHub',
        width: 1200,
        height: 800,
        minWidth: 640,
        minHeight: 480,
        ...(process.platform === 'darwin' && {
            titleBarStyle: 'hiddenInset',
            trafficLightPosition: { x: 18, y: 21 },
        }),
        show: false,
        webPreferences: {
            preload: path.join(__dirname, 'preload.js'),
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
    const file = path.join(app.getPath('userData'), 'graphic.json');
    ipcMain.handle('graphics:locales', () => locales);
    ipcMain.handle('graphics:load', () => loadGraphics(file));
    ipcMain.handle('graphics:save', (_, settings) => saveGraphics(file, settings));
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

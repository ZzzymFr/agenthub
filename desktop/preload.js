const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('graphics', {
    loadLocales: () => ipcRenderer.invoke('graphics:locales'),
    load: () => ipcRenderer.invoke('graphics:load'),
    save: settings => ipcRenderer.invoke('graphics:save', settings),
});

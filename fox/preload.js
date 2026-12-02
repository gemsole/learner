// 渲染进程 <-> 主进程 桥接
const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('api', {
  assetUrl: (name) => ipcRenderer.invoke('asset-url', name),
  moveWindow: (dx, dy) => ipcRenderer.send('win-move', dx, dy),
  getCursor: () => ipcRenderer.invoke('get-cursor'),
  getBounds: () => ipcRenderer.invoke('get-bounds'),
  loadState: () => ipcRenderer.invoke('load-state'),
  saveState: (patch) => ipcRenderer.send('save-state', patch),
  setTrayIcon: (dataUrl) => ipcRenderer.send('tray-icon', dataUrl),
  quit: () => ipcRenderer.send('app-quit'),
  on: (channel, cb) => {
    ipcRenderer.on(channel, (_e, data) => cb(data));
  }
});

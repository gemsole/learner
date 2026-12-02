// 九尾狐桌宠 · 主进程
const { app, BrowserWindow, Tray, Menu, ipcMain, screen, nativeImage } = require('electron');
const path = require('path');
const fs = require('fs');
const { pathToFileURL } = require('url');

const WIN_W = 300;
const WIN_H = 400;
const EDGE_MARGIN = 24;

let win = null;
let tray = null;
let forceQuit = false;
let saveTimer = null;

const stateFile = () => path.join(app.getPath('userData'), 'pet-state.json');

function loadState() {
  try {
    return JSON.parse(fs.readFileSync(stateFile(), 'utf8'));
  } catch {
    return null;
  }
}

function persistState(patch) {
  const cur = loadState() || {};
  const next = Object.assign(cur, patch);
  clearTimeout(saveTimer);
  saveTimer = setTimeout(() => {
    try {
      fs.writeFileSync(stateFile(), JSON.stringify(next));
    } catch {}
  }, 400);
}

function initialPosition(saved) {
  if (saved && Number.isFinite(saved.x) && Number.isFinite(saved.y)) {
    return { x: saved.x, y: saved.y };
  }
  const wa = screen.getPrimaryDisplay().workArea;
  return { x: wa.x + wa.width - WIN_W - EDGE_MARGIN, y: wa.y + wa.height - WIN_H - EDGE_MARGIN };
}

function createWindow() {
  const saved = loadState();
  const pos = initialPosition(saved);
  win = new BrowserWindow({
    width: WIN_W,
    height: WIN_H,
    x: pos.x,
    y: pos.y,
    transparent: true,
    frame: false,
    alwaysOnTop: true,
    skipTaskbar: true,
    resizable: false,
    hasShadow: false,
    fullscreenable: false,
    maximizable: false,
    minimizable: false,
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false
    }
  });
  win.setAlwaysOnTop(true, 'screen-saver');
  win.setVisibleOnAllWorkspaces(true, { visibleOnFullScreen: true });
  win.loadFile(path.join(__dirname, 'renderer', 'index.html'));

  win.on('close', (e) => {
    if (!forceQuit) {
      e.preventDefault();
      win.hide();
    }
  });
}

function createTray(iconDataUrl) {
  if (tray) return;
  const icon = iconDataUrl
    ? nativeImage.createFromDataURL(iconDataUrl)
    : nativeImage.createFromPath(path.join(__dirname, 'assets', 'fox.png'));
  tray = new Tray(icon.resize({ width: 24, height: 24 }));
  tray.setToolTip('九尾狐桌宠');
  tray.setContextMenu(
    Menu.buildFromTemplate([
      {
        label: '显示 / 隐藏',
        click: () => {
          if (!win) return;
          win.isVisible() ? win.hide() : win.show();
        }
      },
      {
        label: '重置心情',
        click: () => {
          if (win) win.webContents.send('reset-mood');
        }
      },
      { type: 'separator' },
      {
        label: '退出',
        click: () => {
          forceQuit = true;
          app.quit();
        }
      }
    ])
  );
  tray.on('click', () => {
    if (win && !win.isVisible()) win.show();
  });
}

app.whenReady().then(() => {
  if (!app.requestSingleInstanceLock()) {
    app.quit();
    return;
  }
  app.on('second-instance', () => {
    if (win) win.show();
  });

  createWindow();

  ipcMain.on('win-move', (_e, dx, dy) => {
    if (!win) return;
    const [x, y] = win.getPosition();
    win.setPosition(Math.round(x + dx), Math.round(y + dy));
    persistState({ x: Math.round(x + dx), y: Math.round(y + dy) });
  });

  ipcMain.handle('get-cursor', () => screen.getCursorScreenPoint());
  ipcMain.handle('asset-url', (_e, name) => pathToFileURL(path.join(__dirname, 'assets', name)).href);
  ipcMain.handle('get-bounds', () => (win ? win.getBounds() : null));
  ipcMain.handle('load-state', () => loadState());
  ipcMain.on('save-state', (_e, patch) => persistState(patch || {}));
  ipcMain.on('tray-icon', (_e, dataUrl) => createTray(dataUrl));
  ipcMain.on('app-quit', () => {
    forceQuit = true;
    app.quit();
  });

  app.on('activate', () => {
    if (win && !win.isVisible()) win.show();
  });
});

app.on('window-all-closed', (e) => {
  // 桌宠常驻托盘，不因窗口关闭退出
});

app.on('before-quit', () => {
  if (win) {
    const [x, y] = win.getPosition();
    try {
      fs.writeFileSync(stateFile(), JSON.stringify(Object.assign(loadState() || {}, { x, y })));
    } catch {}
  }
});

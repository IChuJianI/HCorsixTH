import { fileIo as fs, fileUri, ListFileOptions, picker } from '@kit.CoreFileKit';
import { BusinessError, zlib } from '@kit.BasicServicesKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { window } from '@kit.ArkUI';
import { pointer } from '@kit.InputKit';
import common from '@ohos.app.ability.common';
import sdl from 'libSDL3.so';

const DOMAIN = 0x0000;
const TAG = 'HCorsixTH/IMPORT';
const ASSET_VERSION = '33';
const PICKER_START_URI = 'file://docs/storage/Users/currentUser/Download';

@Entry
@Component
struct Index {
  // extract: 解压内置资源; import: 导入主题医院数据; game: 启动引擎
  @State view: string = 'extract';
  @State status: string = '正在准备游戏资源…';
  @State busy: boolean = false;
  private filesDir: string = '';
  private mainWindow: window.Window | undefined = undefined;
  private windowId: number = -1;
  private pollTimer: number = -1;
  private desiredFullscreen: boolean = false;
  private lastRefullscreenMs: number = 0;
  private fitAttempts: number = 0;
  private gameCursorHidden: boolean = true;
  private gameCursorStyle: pointer.PointerStyle = pointer.PointerStyle.DEFAULT;
  private appliedVisible: boolean = true;
  private appliedStyle: pointer.PointerStyle = pointer.PointerStyle.DEFAULT;
  private saveTransferBusy: boolean = false;

  aboutToAppear(): void {
    hilog.info(DOMAIN, TAG, 'Index aboutToAppear');
    const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
    this.filesDir = context.getApplicationContext().filesDir;
    this.prepareAssets();
    this.ensureMainWindow();
    // Poll game -> shell requests: resolution changes, fullscreen toggle,
    // cursor visibility/style and save import/export.
    this.pollTimer = setInterval(() => {
      this.pollWindowSize();
      this.pollWindowMode();
      this.pollCursor();
      this.pollSaveTransfer();
    }, 100);
  }

  aboutToDisappear(): void {
    if (this.pollTimer !== -1) {
      clearInterval(this.pollTimer);
      this.pollTimer = -1;
    }
  }

  private delay(ms: number): Promise<void> {
    return new Promise<void>((resolve) => {
      setTimeout(() => {
        resolve();
      }, ms);
    });
  }

  private async ensureMainWindow(): Promise<window.Window | undefined> {
    if (this.mainWindow !== undefined) {
      return this.mainWindow;
    }
    try {
      const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
      this.mainWindow = await window.getLastWindow(context);
      try {
        this.windowId = this.mainWindow.getWindowProperties().id;
      } catch (e) {
        hilog.warn(DOMAIN, TAG, 'getWindowProperties failed');
      }
    } catch (e) {
      const err = e as BusinessError;
      const message = err.message !== undefined ? err.message : String(e);
      hilog.warn(DOMAIN, TAG, 'getLastWindow failed: %{public}s', message);
    }
    return this.mainWindow;
  }

  private async pollWindowSize(): Promise<void> {
    const request = sdl.consumeWindowSizeRequest();
    if (request === 0) {
      return;
    }
    const width = request >>> 16;
    const height = request & 0xFFFF;
    if (width <= 0 || height <= 0) {
      return;
    }
    try {
      const win = await this.ensureMainWindow();
      if (win === undefined) {
        return;
      }
      // Window.resize() takes the full window rect (including the system title
      // bar), while the game asks for a content pixel size: add the decoration.
      let extraW = 0;
      let extraH = 0;
      try {
        const rect = win.getWindowProperties().windowRect;
        const content = this.getUIContext().getComponentUtils().getRectangleById('SDL_XComponent');
        extraW = Math.max(0, rect.width - Math.round(content.size.width));
        extraH = Math.max(0, rect.height - Math.round(content.size.height));
      } catch (e) {
        hilog.warn(DOMAIN, TAG, 'decoration measure failed');
      }
      await win.resize(width + extraW, height + extraH);
      hilog.info(DOMAIN, TAG, 'window resized to %{public}dx%{public}d', width, height);
    } catch (e) {
      const err = e as BusinessError;
      const message = err.message !== undefined ? err.message : String(e);
      hilog.warn(DOMAIN, TAG, 'resize window failed: %{public}s', message);
    }
  }

  // ---- window mode (fullscreen toggle, same approach as PvZPortableH) ----

  private async pollWindowMode(): Promise<void> {
    const request = sdl.consumeWindowModeRequest();
    if (request !== 0) {
      hilog.info(DOMAIN, TAG, 'window mode request %{public}d', request);
      await this.setFullscreenWindow(request === 1);
    }
    if (this.desiredFullscreen) {
      this.keepFullscreen();
    }
  }

  // Window-level ESC shortcut: claims the key before the default ESC handling
  // (which leaves the immersive window), then hands the press back to the game
  // so its own ESC menus keep working.
  private onEscapeShortcut(): void {
    if (this.view !== 'game') {
      return;
    }
    sdl.sendEscape();
  }

  // Backstop for anything that still leaves the immersive maximized state
  // while the player wants fullscreen. Throttled so a window-manager animation
  // does not cause repeated maximize calls.
  private keepFullscreen(): void {
    const win = this.mainWindow;
    if (win === undefined) {
      return;
    }
    let status: window.WindowStatusType = window.WindowStatusType.UNDEFINED;
    try {
      status = win.getWindowStatus();
    } catch (e) {
      return;
    }
    if (status !== window.WindowStatusType.FLOATING) {
      return;
    }
    const now = Date.now();
    if (now - this.lastRefullscreenMs < 800) {
      return;
    }
    this.lastRefullscreenMs = now;
    this.setFullscreenWindow(true);
  }

  private async setFullscreenWindow(fullscreen: boolean): Promise<void> {
    const win = await this.ensureMainWindow();
    if (win === undefined) {
      return;
    }
    this.desiredFullscreen = fullscreen;
    hilog.info(DOMAIN, TAG, 'applying window mode fullscreen=%{public}s', fullscreen ? 'true' : 'false');
    try {
      if (fullscreen) {
        // Maximized immersive window; the title bar and dock do not appear
        // when the pointer reaches the top/bottom screen edge.
        await win.maximize(window.MaximizePresentation.ENTER_IMMERSIVE_DISABLE_TITLE_AND_DOCK_HOVER);
      } else {
        await win.recover();
      }
    } catch (e) {
      const err = e as BusinessError;
      hilog.warn(DOMAIN, TAG, 'window mode switch failed: %{public}s',
        err.message !== undefined ? err.message : String(e));
      try {
        await win.setTitleAndDockHoverShown(!fullscreen, !fullscreen);
        await win.setWindowLayoutFullScreen(fullscreen);
      } catch (e2) {
        const err2 = e2 as BusinessError;
        hilog.error(DOMAIN, TAG, 'window mode fallback failed: %{public}s',
          err2.message !== undefined ? err2.message : String(e2));
      }
    }
    if (!fullscreen) {
      await this.delay(200);
      this.fitAttempts = 0;
      await this.fitWindowedToGameAspect();
    }
  }

  // ---- windowed mode (same 4:3 floating window approach as PvZPortableH) ----

  private scheduleWindowedFit(delayMs: number): void {
    setTimeout(() => {
      this.fitWindowedToGameAspect();
    }, delayMs);
  }

  // Windowed mode fills the floating window with the game canvas without
  // letterbox bars or stretching, so the content area itself is shaped to
  // 4:3. Measure the XComponent (px) and grow/resize the floating window until
  // the content width : height is 4:3; a second pass adjusts the other
  // dimension in case the system clamps the requested size.
  private async fitWindowedToGameAspect(): Promise<void> {
    if (this.desiredFullscreen) {
      return;
    }
    const win = await this.ensureMainWindow();
    if (win === undefined) {
      return;
    }
    let status: window.WindowStatusType = window.WindowStatusType.UNDEFINED;
    try {
      status = win.getWindowStatus();
    } catch (e) {
      const err = e as BusinessError;
      hilog.warn(DOMAIN, TAG, 'getWindowStatus failed: %{public}s',
        err.message !== undefined ? err.message : String(e));
    }
    if (status !== window.WindowStatusType.FLOATING) {
      if (this.fitAttempts < 12) {
        this.fitAttempts++;
        this.scheduleWindowedFit(250);
      } else {
        hilog.warn(DOMAIN, TAG, 'windowed fit skipped, status=%{public}d', status);
      }
      return;
    }
    this.fitAttempts = 0;
    try {
      try {
        await win.setResizeByDragEnabled(false);
      } catch (e) {
        hilog.warn(DOMAIN, TAG, 'disable resize by drag failed');
      }
      try {
        // Floating game window: title bar keeps minimize and close only.
        win.setWindowTitleButtonVisible(false, true, true);
      } catch (e) {
        hilog.warn(DOMAIN, TAG, 'title button switch failed');
      }
      let rect = win.getWindowProperties().windowRect;
      let content = this.getUIContext().getComponentUtils().getRectangleById('SDL_XComponent');
      let contentW = Math.round(content.size.width);
      let contentH = Math.round(content.size.height);
      hilog.info(DOMAIN, TAG, 'windowed fit rect=%{public}dx%{public}d content=%{public}dx%{public}d',
        rect.width, rect.height, contentW, contentH);
      if (contentW <= 0 || contentH <= 0) {
        return;
      }
      const extraW = Math.max(0, rect.width - contentW);
      const extraH = Math.max(0, rect.height - contentH);
      if (contentW * 3 > contentH * 4 + 4) {
        // Wider than 4:3: grow the height so the width stays untouched.
        const wantH = Math.round(contentW * 3 / 4) + extraH;
        if (Math.abs(wantH - rect.height) > 2) {
          await win.resize(rect.width, wantH);
          await this.delay(250);
        }
      } else if (contentW * 3 < contentH * 4 - 4) {
        // Taller than 4:3: grow the width so the height stays untouched.
        const wantW = Math.round(contentH * 4 / 3) + extraW;
        if (Math.abs(wantW - rect.width) > 2) {
          await win.resize(wantW, rect.height);
          await this.delay(250);
        }
      }
      rect = win.getWindowProperties().windowRect;
      content = this.getUIContext().getComponentUtils().getRectangleById('SDL_XComponent');
      const fittedW = Math.round(content.size.width);
      const fittedH = Math.round(content.size.height);
      if (fittedW <= 0 || fittedH <= 0 || Math.abs(fittedW * 3 - fittedH * 4) <= 8) {
        return;
      }
      if (fittedW * 3 > fittedH * 4) {
        const wantH = Math.round(fittedW * 3 / 4) + Math.max(0, rect.height - fittedH);
        if (Math.abs(wantH - rect.height) > 2) {
          await win.resize(rect.width, wantH);
        }
      } else {
        const wantW = Math.round(fittedH * 4 / 3) + Math.max(0, rect.width - fittedW);
        if (Math.abs(wantW - rect.width) > 2) {
          await win.resize(wantW, rect.height);
        }
      }
    } catch (e) {
      const err = e as BusinessError;
      hilog.warn(DOMAIN, TAG, 'windowed 4:3 fit failed: %{public}s',
        err.message !== undefined ? err.message : String(e));
    }
  }

  // ---- game cursor ----
  // Inside the game content the game draws its own cursor and asks for the
  // system pointer to be hidden; everywhere else (asset extraction, first-run
  // import, window title bar/borders, other windows or displays) the system
  // pointer stays visible.

  private pollCursor(): void {
    const request = sdl.consumeCursorRequest();
    if (request !== 0) {
      if (request < 0) {
        this.gameCursorHidden = true;
      } else {
        this.gameCursorHidden = false;
        this.gameCursorStyle = this.toPointerStyle(request - 1);
      }
    }
    const inGame = this.isPointerOverGame();
    const wantVisible = !inGame || !this.gameCursorHidden;
    const wantStyle = inGame && wantVisible ? this.gameCursorStyle : pointer.PointerStyle.DEFAULT;
    this.applyCursor(wantVisible, wantStyle);
  }

  private isPointerOverGame(): boolean {
    const win = this.mainWindow;
    if (this.view !== 'game' || win === undefined) {
      return false;
    }
    try {
      const props = win.getWindowProperties();
      if (!win.isFocused()) {
        return false;
      }
      const loc = sdl.getPointerLocation();
      if (!loc.valid) {
        return false;
      }
      if (props.displayId !== undefined && props.displayId !== loc.displayId) {
        return false;
      }
      const rect = this.getUIContext().getComponentUtils().getRectangleById('SDL_XComponent');
      const left = rect.screenOffset.x;
      const top = rect.screenOffset.y;
      return loc.x >= left && loc.x < left + rect.size.width &&
        loc.y >= top && loc.y < top + rect.size.height;
    } catch (e) {
      return false;
    }
  }

  private toPointerStyle(systemCursor: number): pointer.PointerStyle {
    switch (systemCursor) {
      case 1:
        return pointer.PointerStyle.TEXT_CURSOR;
      case 2:
        return pointer.PointerStyle.LOADING;
      case 3:
        return pointer.PointerStyle.CURSOR_CROSS;
      case 4:
        return pointer.PointerStyle.RUNNING;
      case 9:
        return pointer.PointerStyle.MOVE;
      case 10:
        return pointer.PointerStyle.CURSOR_FORBID;
      case 11:
        return pointer.PointerStyle.HAND_POINTING;
      case 20:
        return pointer.PointerStyle.HELP;
      default:
        return pointer.PointerStyle.DEFAULT;
    }
  }

  private applyCursor(wantVisible: boolean, wantStyle: pointer.PointerStyle): void {
    if (wantVisible !== this.appliedVisible) {
      try {
        pointer.setPointerVisibleSync(wantVisible);
        this.appliedVisible = wantVisible;
        hilog.info(DOMAIN, TAG, 'pointer visible=%{public}s', wantVisible ? 'true' : 'false');
      } catch (e) {
        const err = e as BusinessError;
        hilog.warn(DOMAIN, TAG, 'set pointer visible failed: %{public}s',
          err.message !== undefined ? err.message : String(e));
      }
    }
    if (wantVisible && wantStyle !== this.appliedStyle && this.windowId >= 0) {
      try {
        pointer.setPointerStyleSync(this.windowId, wantStyle);
        this.appliedStyle = wantStyle;
      } catch (e) {
        const err = e as BusinessError;
        hilog.warn(DOMAIN, TAG, 'set pointer style failed: %{public}s',
          err.message !== undefined ? err.message : String(e));
      }
    }
  }

  // ---- save transfer (export/import saves via the system document picker) ----
  // The game requests 1 = export or 2 = import through SDL; the shell drives
  // the system picker and reports back 0 cancelled, 1 exported, 2 imported,
  // negative failed (a toast explains the failure).

  private showToast(message: string): void {
    try {
      this.getUIContext().getPromptAction().showToast({ message: message, duration: 2500 });
    } catch (e) {
      hilog.warn(DOMAIN, TAG, 'showToast failed');
    }
  }

  private savesDir(): string {
    return `${this.homeDir()}/.config/CorsixTH/Saves`;
  }

  private cacheDir(): string {
    const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
    return context.cacheDir;
  }

  private formatTimestamp(): string {
    const d = new Date();
    const pad = (n: number): string => n < 10 ? '0' + n : '' + n;
    return `${d.getFullYear()}${pad(d.getMonth() + 1)}${pad(d.getDate())}-` +
      `${pad(d.getHours())}${pad(d.getMinutes())}${pad(d.getSeconds())}`;
  }

  private baseName(uri: string, path: string): string {
    const raw = path.length > 0 ? path : uri;
    const slash = raw.lastIndexOf('/');
    let name = slash >= 0 ? raw.substring(slash + 1) : raw;
    const query = name.indexOf('?');
    if (query >= 0) {
      name = name.substring(0, query);
    }
    try {
      name = decodeURIComponent(name);
    } catch (e) {
      hilog.warn(DOMAIN, TAG, 'failed to decode file name');
    }
    return name;
  }

  private parentDirOf(path: string): string {
    const slash = path.lastIndexOf('/');
    return slash > 0 ? path.substring(0, slash) : path;
  }

  private hasSaveFiles(dir: string): boolean {
    let names: string[] = [];
    try {
      names = fs.listFileSync(dir);
    } catch (e) {
      return false;
    }
    for (const name of names) {
      if (name.toLowerCase().endsWith('.sav')) {
        return true;
      }
      const full = this.joinPath(dir, name);
      if (this.isDir(full) && this.hasSaveFiles(full)) {
        return true;
      }
    }
    return false;
  }

  // Relative paths of all .sav files below dir (prefix directories included).
  private collectSaveFiles(dir: string): string[] {
    const result: string[] = [];
    let names: string[] = [];
    try {
      names = fs.listFileSync(dir);
    } catch (e) {
      return result;
    }
    for (const name of names) {
      const full = this.joinPath(dir, name);
      if (this.isDir(full)) {
        for (const rel of this.collectSaveFiles(full)) {
          result.push(this.joinPath(name, rel));
        }
      } else if (name.toLowerCase().endsWith('.sav')) {
        result.push(name);
      }
    }
    return result;
  }

  // Sanitises an archive entry path and strips any leading ".../Saves/" part
  // so the .sav lands directly in the game's save directory layout.
  private saveRelPath(rel: string): string {
    const keep: string[] = [];
    for (const part of rel.split('/')) {
      if (part.length > 0 && part !== '.' && part !== '..') {
        keep.push(part);
      }
    }
    for (let i = 0; i < keep.length - 1; i++) {
      if (keep[i].toLowerCase() === 'saves') {
        return keep.slice(i + 1).join('/');
      }
    }
    return keep.join('/');
  }

  private copyLocalFile(src: string, dst: string): void {
    if (this.exists(dst)) {
      fs.unlinkSync(dst);
    }
    fs.copyFileSync(src, dst);
  }

  private pollSaveTransfer(): void {
    if (this.saveTransferBusy) {
      return;
    }
    const request = sdl.consumeSaveTransferRequest();
    if (request === 0) {
      return;
    }
    hilog.info(DOMAIN, TAG, 'save transfer request %{public}d', request);
    this.saveTransferBusy = true;
    const job: Promise<number> = request === 1 ? this.exportSaves() : this.importSaves();
    job.then((result: number) => {
      sdl.reportSaveTransferResult(result);
    }).catch((e: Object) => {
      const err = e as BusinessError;
      const message = err.message !== undefined ? err.message : String(e);
      hilog.error(DOMAIN, TAG, 'save transfer failed: %{public}s', message);
      this.showToast((request === 1 ? '导出存档失败：' : '导入存档失败：') + message);
      sdl.reportSaveTransferResult(-1);
    }).finally(() => {
      this.saveTransferBusy = false;
    });
  }

  private async exportSaves(): Promise<number> {
    const saves = this.savesDir();
    if (!this.isDir(saves) || !this.hasSaveFiles(saves)) {
      this.showToast('没有可导出的存档');
      return -1;
    }
    const stagingDir = this.joinPath(this.cacheDir(), 'save-export');
    const zipPath = this.joinPath(stagingDir, 'saves.zip');
    this.removePath(stagingDir);
    this.ensureDir(stagingDir);
    try {
      await zlib.compressFile(saves, zipPath, {});
      const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
      const options = new picker.DocumentSaveOptions();
      options.newFileNames = [`HCorsixTH-Saves-${this.formatTimestamp()}.zip`];
      options.defaultFilePathUri = PICKER_START_URI;
      const documentPicker = new picker.DocumentViewPicker(context);
      const uris = await documentPicker.save(options);
      if (uris.length === 0) {
        return 0;
      }
      const src = fs.openSync(zipPath, fs.OpenMode.READ_ONLY);
      try {
        const dst = fs.openSync(uris[0], fs.OpenMode.WRITE_ONLY | fs.OpenMode.TRUNC);
        try {
          fs.copyFileSync(src.fd, dst.fd);
        } finally {
          fs.closeSync(dst);
        }
      } finally {
        fs.closeSync(src);
      }
      return 1;
    } catch (e) {
      const err = e as BusinessError;
      const code = err.code !== undefined ? '[' + err.code + '] ' : '';
      const message = err.message !== undefined ? err.message : String(e);
      hilog.error(DOMAIN, TAG, 'export saves failed: %{public}s%{public}s', code, message);
      this.showToast('导出存档失败：' + code + message);
      return -1;
    } finally {
      this.removePath(stagingDir);
    }
  }

  private async importSaves(): Promise<number> {
    const tmpDir = this.joinPath(this.cacheDir(), 'save-import');
    let imported = 0;
    try {
      const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
      const options = new picker.DocumentSelectOptions();
      options.maxSelectNumber = 50;
      options.defaultFilePathUri = PICKER_START_URI;
      options.fileSuffixFilters = ['所有文件 (*.*)|.*', '存档文件 (.sav)|.sav', '存档压缩包 (.zip)|.zip'];
      const documentPicker = new picker.DocumentViewPicker(context);
      const uris = await documentPicker.select(options);
      if (uris.length === 0) {
        return 0;
      }
      const saves = this.savesDir();
      this.ensureDir(saves);
      for (const uri of uris) {
        const path = this.folderPathOf(uri);
        const name = this.baseName(uri, path);
        const lower = name.toLowerCase();
        if (lower.endsWith('.zip')) {
          this.removePath(tmpDir);
          const outDir = this.joinPath(tmpDir, 'out');
          this.ensureDir(outDir);
          const zipPath = this.joinPath(tmpDir, 'import.zip');
          this.copyGrantedFile(uri, path, zipPath);
          await zlib.decompressFile(zipPath, outDir);
          for (const rel of this.collectSaveFiles(outDir)) {
            const target = this.saveRelPath(rel);
            if (target.length === 0) {
              continue;
            }
            const dst = this.joinPath(saves, target);
            this.ensureDir(this.parentDirOf(dst));
            this.copyLocalFile(this.joinPath(outDir, rel), dst);
            imported++;
          }
          this.removePath(outDir);
        } else if (lower.endsWith('.sav')) {
          this.copyGrantedFile(uri, path, this.joinPath(saves, name));
          imported++;
        }
      }
    } catch (e) {
      const err = e as BusinessError;
      const code = err.code !== undefined ? '[' + err.code + '] ' : '';
      const message = err.message !== undefined ? err.message : String(e);
      hilog.error(DOMAIN, TAG, 'import saves failed: %{public}s%{public}s', code, message);
      this.showToast('导入存档失败：' + code + message);
      return -1;
    } finally {
      this.removePath(tmpDir);
    }
    if (imported === 0) {
      this.showToast('所选文件中没有找到存档（.sav）');
      return -1;
    }
    return 2;
  }

  // ---- paths ----

  private dataDir(): string {
    return `${this.filesDir}/corsix/data`;
  }

  private homeDir(): string {
    return `${this.filesDir}/corsix/user`;
  }

  // CorsixTH auto-discovers the game data at $HOME/HOSP (see app.lua
  // checkInstallFolder -> possible_folders).
  private thDir(): string {
    return `${this.homeDir()}/HOSP`;
  }

  // ---- filesystem helpers ----

  private exists(path: string): boolean {
    try {
      return fs.accessSync(path);
    } catch (e) {
      return false;
    }
  }

  private isDir(target: string): boolean {
    try {
      return fs.statSync(target).isDirectory();
    } catch (e) {
      return false;
    }
  }

  private joinPath(folder: string, name: string): string {
    return folder.endsWith('/') ? folder + name : folder + '/' + name;
  }

  private ensureDir(path: string): void {
    if (!this.isDir(path)) {
      fs.mkdirSync(path, true);
    }
  }

  private removePath(path: string): void {
    if (!this.exists(path)) {
      return;
    }
    try {
      if (this.isDir(path)) {
        // fs.rmdirSync only deletes empty directories; delete recursively.
        const names = this.listNames(path);
        for (const name of names) {
          this.removePath(this.joinPath(path, name));
        }
        fs.rmdirSync(path);
      } else {
        fs.unlinkSync(path);
      }
    } catch (e) {
      hilog.warn(DOMAIN, TAG, 'failed to remove %{public}s', path);
    }
  }

  // ---- bundled assets (CorsixTH.lua / Lua / Bitmap / Campaigns / Levels) ----

  private isExtracted(): boolean {
    const dir = this.dataDir();
    const marker = `${dir}/CorsixTH.lua`;
    const stamp = `${dir}/.asset_version`;
    if (!fs.accessSync(marker) || !fs.accessSync(stamp)) {
      return false;
    }
    try {
      return fs.readTextSync(stamp).trim() === ASSET_VERSION;
    } catch (e) {
      return false;
    }
  }

  private prepareAssets(): void {
    if (this.isExtracted()) {
      this.afterAssets();
      return;
    }
    hilog.info(DOMAIN, TAG, 'extracting bundled assets');
    this.extractAssets()
      .then(() => {
        hilog.info(DOMAIN, TAG, 'bundled assets extracted');
        this.afterAssets();
      })
      .catch((e: BusinessError) => {
        this.view = 'extract';
        this.status = `游戏资源解压失败: ${e.message}`;
        hilog.error(DOMAIN, TAG, 'extract failed: %{public}s', JSON.stringify(e));
      });
  }

  private async extractAssets(): Promise<void> {
    const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
    const dataDir = this.dataDir();
    const zipPath = `${context.cacheDir}/corsix-data.zip`;
    const raw = context.resourceManager.getRawFileContentSync('corsix-data.zip');
    const file = fs.openSync(zipPath, fs.OpenMode.CREATE | fs.OpenMode.READ_WRITE | fs.OpenMode.TRUNC);
    try {
      fs.writeSync(file.fd, raw.buffer);
    } finally {
      fs.closeSync(file);
    }
    this.removePath(dataDir);
    this.ensureDir(dataDir);
    await zlib.decompressFile(zipPath, dataDir);
    const stamp = fs.openSync(`${dataDir}/.asset_version`,
      fs.OpenMode.CREATE | fs.OpenMode.READ_WRITE | fs.OpenMode.TRUNC);
    try {
      fs.writeSync(stamp.fd, ASSET_VERSION);
    } finally {
      fs.closeSync(stamp);
    }
    fs.unlinkSync(zipPath);
  }

  private afterAssets(): void {
    this.status = '';
    this.view = this.hasThData() ? 'game' : 'import';
  }

  // ---- Theme Hospital data detection / import ----

  private hasThData(): boolean {
    const dir = this.thDir();
    if (!this.isDir(dir)) {
      return false;
    }
    let names: string[] = [];
    try {
      names = fs.listFileSync(dir);
    } catch (e) {
      return false;
    }
    const wanted: string[] = ['data', 'levels', 'qdata'];
    let found = 0;
    for (const wantedName of wanted) {
      let hit = false;
      for (const name of names) {
        if (name.toLowerCase() === wantedName && this.isDir(this.joinPath(dir, name))) {
          hit = true;
          break;
        }
      }
      if (hit) {
        found++;
      }
    }
    return found === 3;
  }

  // ---- document picker helpers (folder URIs, same approach as PvZPortableH) ----

  private folderPathOf(folderUri: string): string {
    try {
      return new fileUri.FileUri(folderUri).path;
    } catch (e) {
      return '';
    }
  }

  private listNames(folder: string): string[] {
    const options: ListFileOptions = { recursion: false };
    return fs.listFileSync(folder, options);
  }

  private listableFolderPath(path: string): string {
    const candidates: string[] = [];
    if (path.length > 0) {
      candidates.push(path);
      try {
        const decoded = decodeURIComponent(path);
        if (decoded !== path) {
          candidates.push(decoded);
        }
      } catch (e) {
        hilog.warn(DOMAIN, TAG, 'failed to decode folder path');
      }
    }
    for (const candidate of candidates) {
      try {
        this.listNames(candidate);
        return candidate;
      } catch (e) {
        hilog.warn(DOMAIN, TAG, 'cannot list folder path');
      }
    }
    return path;
  }

  private listFolder(uri: string, path: string): string[] {
    let firstError: Error | undefined = undefined;
    if (path.length > 0) {
      try {
        return this.listNames(path);
      } catch (e) {
        firstError = e as Error;
      }
    }
    try {
      return this.listNames(uri);
    } catch (e) {
      throw firstError !== undefined ? firstError : (e as Error);
    }
  }

  private copyGrantedFile(srcUri: string, srcPath: string, dst: string): void {
    let src: fs.File | undefined = undefined;
    let firstError: Error | undefined = undefined;
    if (srcUri.startsWith('file://')) {
      try {
        src = fs.openSync(srcUri, fs.OpenMode.READ_ONLY);
      } catch (e) {
        firstError = e as Error;
      }
    }
    if (src === undefined && srcPath.length > 0) {
      try {
        src = fs.openSync(srcPath, fs.OpenMode.READ_ONLY);
      } catch (e) {
        if (firstError === undefined) {
          firstError = e as Error;
        }
      }
    }
    if (src === undefined) {
      throw firstError !== undefined ? firstError : new Error('无法读取 ' + srcUri);
    }
    try {
      if (this.exists(dst)) {
        fs.unlinkSync(dst);
      }
      fs.copyFileSync(src.fd, dst);
    } finally {
      fs.closeSync(src);
    }
  }

  private copyGrantedTree(uriDir: string, pathDir: string, dstDir: string): void {
    this.ensureDir(dstDir);
    const names = this.listFolder(uriDir, pathDir);
    for (const name of names) {
      if (name.length === 0 || name.startsWith('.')) {
        continue;
      }
      const srcUri = this.joinPath(uriDir, name);
      const srcPath = pathDir.length > 0 ? this.joinPath(pathDir, name) : '';
      const base = srcPath.length > 0 ? srcPath : srcUri;
      const dst = this.joinPath(dstDir, name);
      if (this.isDir(base)) {
        this.copyGrantedTree(srcUri, srcPath, dst);
      } else {
        this.copyGrantedFile(srcUri, srcPath, dst);
      }
    }
  }

  private isThRoot(base: string): boolean {
    let names: string[] = [];
    try {
      names = fs.listFileSync(base);
    } catch (e) {
      return false;
    }
    const wanted: string[] = ['data', 'levels', 'qdata'];
    let found = 0;
    for (const wantedName of wanted) {
      for (const name of names) {
        if (name.toLowerCase() === wantedName && this.isDir(this.joinPath(base, name))) {
          found++;
          break;
        }
      }
    }
    return found === 3;
  }

  private findThRoot(uri: string, path: string, depth: number = 0): string[] {
    const base = path.length > 0 ? path : uri;
    if (this.isThRoot(base)) {
      return [uri, path];
    }
    if (depth >= 4) {
      return [];
    }
    let names: string[] = [];
    try {
      names = this.listFolder(uri, path);
    } catch (e) {
      return [];
    }
    for (const name of names) {
      if (name.length === 0 || name.startsWith('.')) {
        continue;
      }
      const subUri = this.joinPath(uri, name);
      const subPath = path.length > 0 ? this.joinPath(path, name) : '';
      const subBase = subPath.length > 0 ? subPath : subUri;
      if (this.isDir(subBase)) {
        const found = this.findThRoot(subUri, subPath, depth + 1);
        if (found.length > 0) {
          return found;
        }
      }
    }
    return [];
  }

  private reportError(stage: string, e: Object): void {
    const err = e as BusinessError;
    const code = err.code !== undefined ? '[' + err.code + '] ' : '';
    const message = err.message !== undefined ? err.message : String(e);
    hilog.error(DOMAIN, TAG, 'import failed (%{public}s): %{public}s%{public}s', stage, code, message);
    this.status = '导入失败（' + stage + '）：' + code + message;
  }

  private async importFolder(uri: string): Promise<void> {
    this.busy = true;
    let stage = '读取所选文件夹';
    try {
      this.status = '正在读取所选文件夹…';
      const folderPath = this.listableFolderPath(this.folderPathOf(uri));
      stage = '查找主题医院数据';
      this.status = '正在查找主题医院数据…';
      const root = this.findThRoot(uri, folderPath);
      if (root.length === 0) {
        throw new Error('所选文件夹内未找到主题医院数据（需包含 Data、Levels、QData 文件夹）');
      }
      const rootUri = root[0];
      const rootPath = root[1];
      stage = '复制游戏数据';
      this.status = '正在复制游戏数据…';
      const dst = this.thDir();
      this.removePath(dst);
      this.ensureDir(dst);
      this.copyGrantedTree(rootUri, rootPath, dst);
      this.status = '';
      this.view = 'game';
    } catch (e) {
      this.reportError(stage, e);
    } finally {
      this.busy = false;
    }
  }

  private async pickFolder(): Promise<void> {
    const context = this.getUIContext().getHostContext();
    if (context === undefined) {
      return;
    }
    try {
      const options = new picker.DocumentSelectOptions();
      options.maxSelectNumber = 1;
      options.selectMode = picker.DocumentSelectMode.FOLDER;
      options.defaultFilePathUri = PICKER_START_URI;
      const documentPicker = new picker.DocumentViewPicker(context);
      const uris = await documentPicker.select(options);
      if (uris.length > 0) {
        await this.importFolder(uris[0]);
      }
    } catch (e) {
      this.reportError('选择文件夹', e);
    }
  }

  @Builder
  private ImportView() {
    Column() {
      Text('HCorsixTH')
        .fontSize(34)
        .fontWeight(FontWeight.Bold)
        .fontColor('#1565C0')
      Text('首次运行需要导入《主题医院》游戏数据')
        .fontSize(20)
        .fontColor('#333333')
        .margin({ top: 20 })
      Text('HCorsixTH 需要原版《主题医院》（或官方演示版）的数据文件才能运行。\n' +
        '请选择包含 Data、Levels、QData 子文件夹的游戏安装目录，数据将被复制到应用私有目录。')
        .fontSize(14)
        .fontColor('#808080')
        .textAlign(TextAlign.Center)
        .margin({ top: 12 })
        .padding({ left: 32, right: 32 })
      Button('选择主题医院数据文件夹')
        .width(300)
        .height(46)
        .margin({ top: 36 })
        .enabled(!this.busy)
        .onClick(() => {
          this.pickFolder();
        })
      if (this.busy) {
        LoadingProgress()
          .width(36)
          .height(36)
          .margin({ top: 24 })
      }
      if (this.status.length > 0) {
        Text(this.status)
          .fontSize(13)
          .fontColor('#C03030')
          .textAlign(TextAlign.Center)
          .margin({ top: 16 })
          .padding({ left: 24, right: 24 })
      }
    }
    .width('100%')
    .height('100%')
    .justifyContent(FlexAlign.Center)
    .backgroundColor('#F5F5F0')
  }

  build() {
    Stack() {
      if (this.view === 'game') {
        XComponent({ id: 'SDL_XComponent', type: XComponentType.SURFACE, libraryname: 'SDL3' })
          .id('SDL_XComponent')
          .width('100%')
          .height('100%')
          .focusable(true)
          .defaultFocus(true)
          .focusOnTouch(true)
          .onAppear(() => {
            setTimeout(() => {
              try {
                this.getUIContext().getFocusController().requestFocus('SDL_XComponent');
              } catch (e) {
              }
            }, 50);
          })
          .onHover(() => {
            this.pollCursor();
          })
      } else if (this.view === 'import') {
        this.ImportView()
      } else {
        Column() {
          Text(this.status)
            .fontSize(18)
            .fontColor(Color.White)
        }
        .justifyContent(FlexAlign.Center)
        .width('100%')
        .height('100%')
      }
    }
    .width('100%')
    .height('100%')
    .backgroundColor(Color.Black)
    .keyboardShortcut(FunctionKey.ESC, [], () => {
      this.onEscapeShortcut();
    })
  }
}

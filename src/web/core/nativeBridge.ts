/**
 * Native C++20 / Qt 6 QWebChannel Bridge
 *
 * Transparently activates when Folio runs inside the standalone Qt 6 QWebEngineView
 * desktop shell (folio://app/), providing atomic QSaveFile disk persistence,
 * binary asset storage on disk, native KDE file dialogs, and Breeze theme sync.
 *
 * When running in a standard web browser, every function gracefully returns null/false
 * so IndexedDB and standard web storage remain active with zero overhead.
 */

export interface QtNativePlatformInfo {
  runtime: 'qt6-webengine';
  appVersion: string;
  os: string;
  desktop: string;
  workspaceDir: string;
  syncFolder: string;
}

interface QtSignal<T> {
  connect: (cb: (arg: T) => void) => void;
  disconnect?: (cb: (arg: T) => void) => void;
}

export interface RawFolioNativeObject {
  getPlatformInfo: (cb: (json: string) => void) => void;
  getWorkspaceDir: (cb: (path: string) => void) => void;
  loadWorkspaceJson: (cb: (json: string) => void) => void;
  saveWorkspaceJson: (json: string, cb: (ok: boolean) => void) => void;
  saveAssetBase64: (
    assetId: string,
    mimeType: string,
    base64Data: string,
    cb: (uri: string) => void
  ) => void;
  loadAssetDataUrl: (assetId: string, cb: (dataUrl: string) => void) => void;
  deleteAsset?: (assetId: string, cb: (ok: boolean) => void) => void;
  chooseSyncFolder: (cb: (folderPath: string) => void) => void;
  getSavedSyncFolder: (cb: (folderPath: string) => void) => void;
  mirrorMarkdownFiles: (
    folderPath: string,
    filesJson: string,
    workspaceSnapshotJson: string,
    cb: (ok: boolean) => void
  ) => void;
  exportTextFile: (
    suggestedName: string,
    content: string,
    filter: string,
    cb: (ok: boolean) => void
  ) => void;
  notifyThemeChanged: (isDark: boolean) => void;
  systemThemeChanged?: QtSignal<boolean>;
}

declare global {
  interface Window {
    __FOLIO_QT_DESKTOP__?: boolean;
    __folioNativeReady?: Promise<RawFolioNativeObject | null>;
    folioNative?: RawFolioNativeObject | null;
  }
}

let resolvedNullBridge = false;

export function isQtDesktopEnvironment(): boolean {
  if (typeof window === 'undefined' || resolvedNullBridge) return false;
  if (window.folioNative) return true;
  return Boolean(window.__FOLIO_QT_DESKTOP__ || window.__folioNativeReady);
}

export async function waitForQtNativeBridge(timeoutMs = 2000): Promise<RawFolioNativeObject | null> {
  if (typeof window === 'undefined' || resolvedNullBridge) return null;
  if (window.folioNative) return window.folioNative;
  if (!window.__folioNativeReady) return null;

  try {
    const result = await Promise.race<RawFolioNativeObject | null>([
      window.__folioNativeReady,
      new Promise<null>((resolve) => window.setTimeout(() => resolve(null), timeoutMs)),
    ]);
    const bridge = result ?? window.folioNative ?? null;
    if (!bridge) resolvedNullBridge = true;
    return bridge;
  } catch {
    resolvedNullBridge = true;
    return null;
  }
}

export function parsePlatformInfoJson(rawJson: string): QtNativePlatformInfo | null {
  if (!rawJson) return null;
  try {
    const parsed = JSON.parse(rawJson) as Partial<QtNativePlatformInfo>;
    if (parsed.runtime !== 'qt6-webengine') return null;
    return {
      runtime: 'qt6-webengine',
      appVersion: parsed.appVersion ?? '1.0.0',
      os: parsed.os ?? 'Linux',
      desktop: parsed.desktop ?? 'KDE',
      workspaceDir: parsed.workspaceDir ?? '',
      syncFolder: parsed.syncFolder ?? '',
    };
  } catch {
    return null;
  }
}

export async function qtGetPlatformInfo(): Promise<QtNativePlatformInfo | null> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return null;
  return new Promise((resolve) => {
    bridge.getPlatformInfo((raw) => resolve(parsePlatformInfoJson(raw)));
  });
}

export async function qtLoadWorkspaceJson(): Promise<string | null> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return null;
  return new Promise((resolve) => {
    bridge.loadWorkspaceJson((json) => resolve(json || null));
  });
}

export async function qtSaveWorkspaceJson(json: string): Promise<boolean> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return false;
  return new Promise((resolve) => {
    bridge.saveWorkspaceJson(json, (ok) => resolve(Boolean(ok)));
  });
}

export async function qtSaveAssetBlob(assetId: string, blob: Blob): Promise<string | null> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return null;

  const base64 = await new Promise<string>((resolve, reject) => {
    const reader = new FileReader();
    reader.onload = () => {
      const str = typeof reader.result === 'string' ? reader.result : '';
      const commaIdx = str.indexOf(',');
      resolve(commaIdx >= 0 ? str.slice(commaIdx + 1) : str);
    };
    reader.onerror = () => reject(reader.error ?? new Error('Failed to encode asset blob'));
    reader.readAsDataURL(blob);
  });

  return new Promise((resolve) => {
    bridge.saveAssetBase64(assetId, blob.type || 'application/octet-stream', base64, (uri) => {
      resolve(uri || null);
    });
  });
}

export async function qtLoadAssetDataUrl(assetId: string): Promise<string | null> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return null;
  return new Promise((resolve) => {
    bridge.loadAssetDataUrl(assetId, (dataUrl) => resolve(dataUrl || null));
  });
}

export async function qtDeleteAsset(assetId: string): Promise<boolean> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge?.deleteAsset) return false;
  return new Promise((resolve) => {
    bridge.deleteAsset?.(assetId, (ok) => resolve(Boolean(ok)));
  });
}

export async function qtChooseSyncFolder(): Promise<string | null> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return null;
  return new Promise((resolve) => {
    bridge.chooseSyncFolder((folderPath) => resolve(folderPath || null));
  });
}

export async function qtGetSavedSyncFolder(): Promise<string | null> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return null;
  return new Promise((resolve) => {
    bridge.getSavedSyncFolder((folderPath) => resolve(folderPath || null));
  });
}

export async function qtMirrorMarkdownFiles(
  folderPath: string,
  filesMap: Record<string, string>,
  workspaceSnapshotJson: string
): Promise<boolean> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return false;
  return new Promise((resolve) => {
    bridge.mirrorMarkdownFiles(
      folderPath,
      JSON.stringify(filesMap),
      workspaceSnapshotJson,
      (ok) => resolve(Boolean(ok))
    );
  });
}

export async function qtExportTextFile(
  suggestedName: string,
  content: string,
  filter = 'All Files (*)'
): Promise<boolean> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return false;
  return new Promise((resolve) => {
    bridge.exportTextFile(suggestedName, content, filter, (ok) => resolve(Boolean(ok)));
  });
}

export async function qtNotifyThemeChanged(isDark: boolean): Promise<void> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge) return;
  try {
    bridge.notifyThemeChanged(isDark);
  } catch {
    // ignore if bridge closed
  }
}

export async function qtSubscribeSystemTheme(
  callback: (isDark: boolean) => void
): Promise<() => void> {
  const bridge = await waitForQtNativeBridge();
  if (!bridge?.systemThemeChanged) return () => {};
  bridge.systemThemeChanged.connect(callback);
  return () => {
    bridge.systemThemeChanged?.disconnect?.(callback);
  };
}

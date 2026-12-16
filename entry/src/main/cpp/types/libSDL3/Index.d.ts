import { abilityAccessCtrl, UIAbility } from '@kit.AbilityKit';

export const provideArkTSObjects: (
  ability: UIAbility,
  atManager: abilityAccessCtrl.AtManager,
  locale: intl.Locale,
  setPointerVisibleSync: (visible: boolean) => void,
  imeController: Object
) => void;

// 0: nothing pending, otherwise (width << 16) | height in pixels.
export const consumeWindowSizeRequest: () => number;

// 0: nothing pending, 1: fullscreen, 2: windowed.
export const consumeWindowModeRequest: () => number;

// 0: nothing pending, -1: hide the pointer, otherwise SDL_SystemCursor + 1.
export const consumeCursorRequest: () => number;

export interface PointerLocation {
  valid: boolean;
  displayId: number;
  // Screen coordinates in px, only meaningful when valid is true.
  x: number;
  y: number;
}

// Current pointer position on the screen; valid is false while this app is
// not focused or no mouse pointer is available.
export const getPointerLocation: () => PointerLocation;

// 0: nothing pending, 1: export the saves, 2: import saves.
export const consumeSaveTransferRequest: () => number;

// Result of a save transfer: 0 cancelled, 1 exported, 2 imported, negative failed.
export const reportSaveTransferResult: (result: number) => void;

// Injects an ESC key press into SDL for the game's own ESC handling.
export const sendEscape: () => void;

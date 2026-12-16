import { abilityAccessCtrl, AbilityConstant, UIAbility, Want } from '@kit.AbilityKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { i18n } from '@kit.LocalizationKit';
import { inputMethod } from '@kit.IMEKit';
import pointer from '@ohos.multimodalInput.pointer';
import sdl from 'libSDL3.so';

const DOMAIN = 0x0000;

export default class EntryAbility extends UIAbility {
  onCreate(want: Want, launchParam: AbilityConstant.LaunchParam): void {
    hilog.info(DOMAIN, 'HCorsixTH/STARTUP', '%{public}s', 'Handing control from ArkTS to native SDL.');
    try {
      // SDL takes over this ability's lifecycle (onWindowStageCreate loads
      // pages/Index itself) and keeps references to the ArkTS objects for
      // locale, clipboard, on-screen keyboard, pointer visibility etc.
      sdl.provideArkTSObjects(this, abilityAccessCtrl.createAtManager(), i18n.System,
        pointer.setPointerVisibleSync, inputMethod.getController());
    } catch (e) {
      hilog.error(DOMAIN, 'HCorsixTH/STARTUP', 'provideArkTSObjects failed: %{public}s', JSON.stringify(e));
    }
  }
}

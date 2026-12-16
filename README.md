<p align="center"><img src="store/icon_1024.png" width="120" alt="HCorsixTH"></p>

# HCorsixTH

把 [CorsixTH](https://github.com/CorsixTH/CorsixTH)（《主题医院》开源重制版）移植到 HarmonyOS / OpenHarmony 2in1 的原生应用。

- 目标平台：HarmonyOS 2in1（已在 MateBook Pro HAD-W24 / HarmonyOS 7.0.0 / API 26 上运行），`arm64-v8a`
- 上游版本：CorsixTH 0.70.3（SDL3 版本，Lua 5.4）
- 平台层：ArkTS（XComponent / 文件选择器 / 资源解压 / 保存导出导入）+ C++（SDL3、SDL3_mixer、FreeType、libpng、Lua、LPeg、LuaFileSystem 静态链接）
- 本地化：默认简体中文，补全原版缺失翻译（含广播字幕、提示、信件、房间/员工描述等），设置中可切换其他语言
- 不包含任何原版游戏数据，运行时由用户导入合法拥有的《主题医院》游戏文件

## 截图

| 主菜单 | 场景游戏 | 游戏内 |
| :---: | :---: | :---: |
| ![主菜单](store/promo/pc_01_mainmenu.png) | ![场景游戏](store/promo/pc_02_scenario.png) | ![游戏内](store/promo/pc_03_gameplay.png) |

截图为 HarmonyOS 2in1 实机运行画面（导入用户自有游戏数据后截取），仅用于展示说明。

## 仓库结构

| 路径 | 内容 |
| --- | --- |
| `entry/` | 鸿蒙应用（ArkTS 页面与 EntryAbility、native 层 `src/main/cpp/`、资源 `src/main/resources/rawfile/`） |
| `entry/src/main/cpp/third_party/` | 第三方源码：SDL3 3.5.0（OpenHarmony 后端）、SDL3_mixer 3.2.4、FreeType 2.13.3、libpng 1.6.50、Lua 5.4.7、LPeg 1.1.0、LuaFileSystem 1.9.0 |
| `CorsixTH-0.70.3/` | 上游 CorsixTH 0.70.3 源码树及 HarmonyOS 适配改动（SDL3 迁移、汉化补全、许可证对话框等） |
| `third_party/fonts/` | 字体说明、SHA-256 与许可（`OFL.txt`）；TTF 本体不随仓库提交 |
| `entry/src/main/resources/rawfile/` | `corsix-data.zip`（构建生成，不提交）与随包许可文本（`LICENSE.txt`、`CorsixTH-LICENSE.txt`、`THIRD_PARTY_NOTICES.txt`、`THIRD_PARTY_LICENSES.txt`、`OFL-GoNotoKurrent.txt`） |
| `tools/make_data_zip.py` | 打包 `corsix-data.zip`（上游 Lua/Bitmap/Campaigns/Levels + 字体） |
| `tools/make_app_icon.py`、`tools/make_promo.py`、`tools/promo_src/` | 生成应用图标与宣传图（构建期脚本，不随应用分发） |
| `AppScope/`、`build-profile.sample.json5` | 应用配置与本地签名配置模板 |
| `store/` | GitHub 用图标与宣传图 |
| `移植方案.md` | 移植方案与改动记录 |

以下文件只保留在本地、不入库（见 `.gitignore`）：`build-profile.json5`（含本机证书路径与签名口令）、`local.properties`、签名材料（`*.p12`、`*.cer`、`*.p7b` 等）、构建产物（`build/`、`.hvigor/`、`oh_modules/`、`entry/.cxx/`）、生成资源 `entry/src/main/resources/rawfile/*.zip`、下载字体 `third_party/fonts/*.ttf`。

## 构建

前置：DevEco Studio 6.0+ 或命令行 SDK（`targetSdkVersion 26.0.1`、`compatibleSdkVersion 26.0.0`、`runtimeOS HarmonyOS`，含 OHOS NDK）、Python 3。第三方 C/C++ 源码已随仓库提供，无需另外下载。

```sh
# 0. 本地配置（首次）：复制签名模板，并在 DevEco Studio 中为 default 产品生成或选择签名
cp build-profile.sample.json5 build-profile.json5

# 1. 字体：下载 GoNotoKurrent-Regular.ttf（v7.0）放到 third_party/fonts/
#    https://github.com/satbyy/go-noto-universal/releases/tag/v7.0
#    SHA-256: 2f2cee5fbb2403df352ca2005247f6c4faa70f3086ebd31b6c62308b5f2f9865

# 2. 生成内置资源包 entry/src/main/resources/rawfile/corsix-data.zip
python3 tools/make_data_zip.py

# 3. 构建 HAP（产物：entry/build/default/outputs/default/entry-default-signed.hap）
hvigorw assembleHap --no-daemon --mode module -p product=default -p module=entry@default -p buildMode=release
```

- 命令行使用独立 SDK 时，需先把 `DEVECO_SDK_HOME` 指向 SDK 目录、把 `NODE_HOME` 指向其 Node 目录（本机环境还需 `NODE_OPTIONS=--jitless`），再用其自带的 `hvigorw` 执行第 3 步。
- 原生构建由 hvigor 按 `entry/build-profile.json5` 的 `externalNativeOptions` 调用 NDK CMake/Ninja（`-DCMAKE_PLATFORM_NO_VERSIONED_SONAME=1`，保证 `libmain.so` 依赖 `libSDL3.so` 而非带版本号后缀），目前仅编译 `arm64-v8a`。
- 修改了 `corsix-data.zip` 的内容后，需同步递增 `entry/src/main/ets/pages/Index.ets` 中的 `ASSET_VERSION`，应用启动时才会重新解压内置资源（不影响 `user/` 下的存档与配置）。
- 重新生成图标/宣传图（可选）：`python3 tools/make_app_icon.py`、`python3 tools/make_promo.py`，依赖 Pillow、NumPy、OpenCV、Shapely、fontTools 及系统字体 HarmonyOS Sans SC。

## 运行与数据导入

1. 安装：DevEco Studio Run，或 `hdc install entry-default-signed.hap`。
2. 首次启动：应用自动解压内置资源（Lua 脚本、基础位图、字体）到应用私有目录，随后进入数据导入页。
3. 导入《主题医院》数据：准备原版游戏安装目录（GOG / EA / 光盘版或官方演示版，需包含 `Data`、`Levels`、`QData` 文件夹；安装目录为 `HOSP/Data…` 结构同样支持），点击「选择主题医院数据文件夹」选中即可。数据会复制到应用私有目录，不依赖外部路径授权；数据就绪后启动游戏。也可先跳过，稍后再导入。
4. 存档迁移：设置 → 「捕获鼠标」下方提供「导入存档」「导出存档」，通过系统文件选择器复制 `.sav` / `.zip` 存档。
5. 许可证：主菜单「地图编辑」下方「许可证」可查看作者、上游与本项目地址、MIT 许可及第三方组件摘要；完整许可文本随应用打包（`THIRD_PARTY_LICENSES.txt` 等）。
6. 应用私有目录 `filesDir/corsix/`：`data/` 为内置与汉化资源，`user/` 为游戏主目录（配置在 `.config/CorsixTH/`，存档在 `Saves/` 等），`user/HOSP/` 为导入的游戏数据。

## 已知限制

- 仅针对 HarmonyOS 2in1 桌面形态与 `arm64-v8a`，不支持手机/平板等其他设备类型。
- 需要用户自备原版《主题医院》游戏数据；仓库、Release 与安装包均不包含。
- 上游基于 FFmpeg 的过场视频、在线功能（libcurl）等未启用；音频使用 SDL3_mixer 内置解码器（WAV/AIFF/VOC/AU、dr_mp3、stb_vorbis）与 TiMidity MIDI，TiMidity 音色库未随包提供，未配置时 MIDI 音乐可能无声，其余音效与 MP3/OGG 音乐正常。
- 第三方库源码树内的示例、测试与文档（如 SDL `test/`、Lua `doc/`）随源码保留，不参与构建。

## 许可与致谢

本项目以 **MIT** 许可证发布，全文见 [LICENSE](LICENSE)。第三方组件与素材的来源、版权和许可摘要见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)，全部许可证全文与版权声明见 [THIRD_PARTY_LICENSES.txt](entry/src/main/resources/rawfile/THIRD_PARTY_LICENSES.txt)（随 HAP 打包，游戏内「许可证」窗口显示摘要）。

- CorsixTH 0.70.3：Copyright (C) 2009-2016 Peter "Corsix" Cawley、Edvin "Lego3" Linge、Manuel "Roujin" Wolf 及 CorsixTH 贡献者（MIT）；完整上游版权清单见 [CorsixTH-0.70.3/LICENSE.txt](CorsixTH-0.70.3/LICENSE.txt)
- SDL3 3.5.0、SDL3_mixer 3.2.4（含 dr_mp3、stb_vorbis、TiMidity）：zlib / Unlicense / MIT-0 / MIT / Artistic-1.0，Copyright (C) 1997-2026 Sam Lantinga 等
- FreeType 2.13.3（FTL，Copyright 1996-2002, 2006 David Turner, Robert Wilhelm, and Werner Lemberg）；Portions of this software are copyright © 2026 The FreeType Project (www.freetype.org). All rights reserved.
- libpng 1.6.50（PNG Reference Library License v2）、zlib 1.3.1（zlib）、Lua 5.4.7（MIT）、LPeg 1.1.0（MIT）、LuaFileSystem 1.9.0（MIT）
- GoNotoKurrent-Regular.ttf（Copyright 2022 The Noto Project Authors，SIL OFL 1.1；许可见 [third_party/fonts/OFL.txt](third_party/fonts/OFL.txt)）
- libc++_shared.so（Apache-2.0 WITH LLVM-exception，随 HarmonyOS NDK 分发）

《主题医院》（Theme Hospital）的名称、游戏数据与素材版权归其各自权利人（Electronic Arts 等）所有，不在本项目许可范围内。本项目与 Electronic Arts Inc. 无隶属关系，也未获其认可或授权；README 与宣传图中的游戏画面截取自本移植运行画面，仅用于展示说明。

作者：李晨（[IChuJianI](https://github.com/IChuJianI)）  
项目地址：https://github.com/IChuJianI/HCorsixTH  
联系邮箱：3093376617@qq.com

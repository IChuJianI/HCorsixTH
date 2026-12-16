# 第三方软件声明

HCorsixTH 以 MIT 许可证发布，全文见 [LICENSE](LICENSE)。应用主菜单「许可证」对话框显示作者、上游与第三方组件摘要；本文件补充各组件的来源、版权与许可信息，全部许可证全文汇总在 [entry/src/main/resources/rawfile/THIRD_PARTY_LICENSES.txt](entry/src/main/resources/rawfile/THIRD_PARTY_LICENSES.txt)（随 HAP 打包，安装包内为 `THIRD_PARTY_LICENSES.txt`，游戏内许可证窗口所述「随软件发行包一并提供」即指该文件）。

## CorsixTH 0.70.3（游戏引擎与 Lua 脚本）

- 来源：https://github.com/CorsixTH/CorsixTH（v0.70.3）
- 许可证：MIT（[CorsixTH-0.70.3/LICENSE.txt](CorsixTH-0.70.3/LICENSE.txt)，随应用打包为 `CorsixTH-LICENSE.txt`）
- 版权：Copyright (C) 2009-2016 Peter "Corsix" Cawley；Copyright (C) 2009-2016 Edvin "Lego3" Linge；Copyright (C) 2009-2013 Manuel "Roujin" Wolf 及 CorsixTH 贡献者（完整清单见上游 LICENSE.txt）
- 说明：本仓库 `CorsixTH-0.70.3/` 为上游 0.70.3 源码树及 HarmonyOS 适配改动（SDL3 迁移、简体中文补全、许可证对话框等），源文件保留原有版权头。`entry/src/main/resources/rawfile/corsix-data.zip` 由 `tools/make_data_zip.py` 打包上游 `CorsixTH.lua`、`Lua/`、`Bitmap/`、`Campaigns/`、`Levels/` 与 GoNotoKurrent 字体生成。上游 LICENSE.txt 中列出的 FFmpeg、mpg123、FluidSynth、Fluid (R3) 等可选组件未参与本项目编译。

## SDL3 3.5.0

- 来源：https://github.com/libsdl-org/SDL（3.5.0，含 SDL 官方 HarmonyOS / OpenHarmony 后端，`docs/README-harmonyos.md`）
- 许可证：zlib（[entry/src/main/cpp/third_party/SDL/LICENSE.txt](entry/src/main/cpp/third_party/SDL/LICENSE.txt)）
- 版权：Copyright (C) 1997-2026 Sam Lantinga `<slouken@libsdl.org>`
- 说明：编译为 `libSDL3.so` 随 HAP 分发。SDL 源码树内含 hidapi（三许可可选 GPL-3.0 / BSD-3-Clause / 原始许可，见 `SDL/src/hidapi/LICENSE*`）、wayland-protocols（仅 Wayland 后端使用）等内置组件，按各目录许可文件分发；OpenHarmony 构建不使用 Wayland 后端与 hidapi。源码树内 `test/` 等示例媒体不属于构建产物。

## SDL3_mixer 3.2.4 及内置解码器

- 来源：https://github.com/libsdl-org/SDL_mixer（3.2.4）
- 许可证：zlib（[entry/src/main/cpp/third_party/SDL_mixer/LICENSE.txt](entry/src/main/cpp/third_party/SDL_mixer/LICENSE.txt)）
- 版权：Copyright (C) 1997-2026 Sam Lantinga `<slouken@libsdl.org>`
- 说明：静态链入 `libmain.so`。本构建仅启用自包含解码器与 TiMidity MIDI，FLAC / GME / MOD / MPG123 / FluidSynth / Opus / WavPack 等选项关闭：
  - **dr_mp3 v0.7.4**（`SDL_mixer/src/dr_libs/`）：公有领域（Unlicense）或 MIT No Attribution 双许可任选，Copyright 2020 David Reid，见 `dr_libs/LICENSE`。
  - **stb_vorbis 1.22**（`SDL_mixer/src/stb_vorbis/stb_vorbis.h`）：MIT 或公有领域双许可任选，Copyright (c) 2017 Sean Barrett，见源码文件末尾许可块。
  - **TiMidity**（`SDL_mixer/src/timidity/`）：Artistic License，Copyright (C) 1995 Tuukka Toivonen，见 `timidity/COPYING`。

## FreeType 2.13.3

- 来源：https://freetype.org（https://gitlab.freedesktop.org/freetype/freetype）
- 许可证：FreeType License（FTL，[entry/src/main/cpp/third_party/freetype/docs/FTL.TXT](entry/src/main/cpp/third_party/freetype/docs/FTL.TXT)）或 GPLv2 双许可，本项目按 FTL 使用；说明见 [LICENSE.TXT](entry/src/main/cpp/third_party/freetype/LICENSE.TXT)
- 版权：Copyright 1996-2002, 2006 by David Turner, Robert Wilhelm, and Werner Lemberg
- 说明：静态链入 `libmain.so`，用于渲染界面字体。FTL 要求的致谢声明：Portions of this software are copyright © 2026 The FreeType Project (www.freetype.org). All rights reserved.

## libpng 1.6.50

- 来源：http://www.libpng.org/pub/png/libpng.html
- 许可证：PNG Reference Library License version 2（[entry/src/main/cpp/third_party/libpng/LICENSE](entry/src/main/cpp/third_party/libpng/LICENSE)）
- 版权：Copyright (c) 1995-2025 The PNG Reference Library Authors；Copyright (c) 2018-2025 Cosmin Truta 等
- 说明：静态链入 `libmain.so`，用于截图 PNG 写入。

## Lua 5.4.7

- 来源：https://www.lua.org
- 许可证：MIT（[entry/src/main/cpp/third_party/lua/doc/readme.html](entry/src/main/cpp/third_party/lua/doc/readme.html)）
- 版权：Copyright © 1994-2024 Lua.org, PUC-Rio

## LPeg 1.1.0

- 来源：https://www.inf.puc-rio.br/~roberto/lpeg/
- 许可证：MIT（[entry/src/main/cpp/third_party/lpeg/lpeg.html](entry/src/main/cpp/third_party/lpeg/lpeg.html) 末尾）
- 版权：Copyright © 2007-2023 Lua.org, PUC-Rio

## LuaFileSystem 1.9.0

- 来源：https://lunarmodules.github.io/luafilesystem/
- 许可证：MIT（[entry/src/main/cpp/third_party/luafilesystem/LICENSE](entry/src/main/cpp/third_party/luafilesystem/LICENSE)）
- 版权：Copyright © 2003-2010 Kepler Project；Copyright © 2010-2022 The LuaFileSystem authors

## zlib 1.3.1

- 来源：https://zlib.net
- 许可证：zlib（静态链入 `libmain.so`，不单独分发文件）
- 版权：Copyright (C) 1995-2024 Jean-loup Gailly and Mark Adler

## C++ 运行库（libc++_shared.so）

- 来源：https://libcxx.llvm.org（随 HarmonyOS NDK 提供）
- 许可证：Apache-2.0 WITH LLVM-exception
- 版权：Copyright (c) 2009-2026 LLVM Project
- 说明：随 HAP 以 `libc++_shared.so` 分发，许可全文见 NDK 附带的 NOTICE 与 `THIRD_PARTY_LICENSES.txt`。

## GoNotoKurrent 字体（CorsixTHUnicode.ttf）

- 来源：https://github.com/satbyy/go-noto-universal（v7.0，`GoNotoKurrent-Regular.ttf`）
- 许可证：SIL Open Font License 1.1（[third_party/fonts/OFL.txt](third_party/fonts/OFL.txt)，随应用打包为 `OFL-GoNotoKurrent.txt`）
- 版权：Copyright 2022 The Noto Project Authors (https://github.com/notofonts/latin-greek-cyrillic)
- 说明：作为默认 Unicode 字体随 `corsix-data.zip` 打包，安装包内文件名为 `CorsixTHUnicode.ttf`；TTF 原文件不提交到仓库（见 [third_party/fonts/README.txt](third_party/fonts/README.txt)）。

## 构建期工具（不随应用分发）

`tools/make_app_icon.py`、`tools/make_promo.py` 仅用于生成图标与宣传图，依赖 Pillow、NumPy、OpenCV、Shapely、fontTools 及系统字体 HarmonyOS Sans SC，均为构建期工具，不包含在 HAP 中。

## 游戏素材与商标

- 《主题医院》（Theme Hospital）的名称、游戏数据与素材的权利归其各自权利人（Electronic Arts 等）所有。
- 应用安装包与本仓库不包含任何原版游戏数据；运行时需由用户自行提供合法拥有的游戏副本（GOG / EA / 光盘版或官方演示版）。
- README 与宣传图展示的游戏画面截取自本移植运行画面（导入用户自有游戏数据后截取），相关素材版权归其权利人所有，仅用于展示说明。
- 本项目与 Electronic Arts Inc. 无隶属关系，也未获其认可或授权；"Theme Hospital" 与 "CorsixTH" 为其各自权利人的商标或项目名称。

## 其他说明

- 第三方库源码树内自带示例与测试媒体（如 SDL `test/`、Lua `doc/`），版权归各项目，按其目录内许可文件分发，不参与应用构建。
- 仓库中 `entry/src/main/cpp/third_party/` 各组件源码取自其上游发行版（SDL3 为 3.5.0）；除 SDL 自带示例工程 `openharmony-project` 的 `deviceTypes` 调整为 `2in1` 外，未作修改。

/*
Copyright (c) 2009 Peter "Corsix" Cawley

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "lua.hpp"
#include "th_lua.h"
#ifdef CORSIX_TH_USE_WIN32_SDK
#include <SDL3/SDL_syswm.h>
#include <windows.h>

#include "../resource.h"
#endif
#include <SDL3/SDL_mouse.h>

#include <array>

#ifdef __OHOS__
extern "C" void SDL_OHOS_RequestCursor(int cursor);
extern "C" void SDL_OHOS_RequestSaveTransfer(int mode);
extern "C" int SDL_OHOS_TakeSaveTransferResult(void);
#endif

namespace {

int l_set_icon_win32(lua_State* L) {
  // Hack to set the window icon from the EXE resource under Windows.
  // Does nothing (and returns false) on other platforms.

  lua_pushboolean(L, 0);
#if 0
    // XXX: Doesn't work any more, since window is inside renderer. Move to renderer.
    SDL_SysWMinfo oWindowInfo;
    oWindowInfo.version.major = SDL_MAJOR_VERSION;
    oWindowInfo.version.minor = SDL_MINOR_VERSION;
    oWindowInfo.version.patch = SDL_PATCHLEVEL;
    if(SDL_GetWindowWMInfo(window,&oWindowInfo) == 1)
    {
        HWND hWindow = oWindowInfo.info.win.window;
        HICON hIcon = LoadIcon((HINSTANCE)GetModuleHandle(nullptr), (LPCTSTR)IDI_CORSIXTH);
        SetClassLongPtr(hWindow, GCLP_HICON, (LONG_PTR)hIcon);
        SetClassLongPtr(hWindow, GCLP_HICONSM, (LONG_PTR)hIcon);
        lua_pushboolean(L, 1);
    }
#endif
  return 1;
}

int l_show_cursor(lua_State* L) {
  if (lua_toboolean(L, 1)) {
    SDL_ShowCursor();
#ifdef __OHOS__
    SDL_OHOS_RequestCursor(1);
#endif
  } else {
    SDL_HideCursor();
#ifdef __OHOS__
    SDL_OHOS_RequestCursor(-1);
#endif
  }
  return 0;
}

int l_get_video_driver(lua_State* L) {
  const char* driver = SDL_GetCurrentVideoDriver();
  lua_pushstring(L, driver != nullptr ? driver : "");
  return 1;
}

// Asks the HarmonyOS shell to export (1) or import (2) the save data with the
// system document picker. The result is collected via takeSaveTransferResult.
int l_request_save_transfer(lua_State* L) {
  const int mode = static_cast<int>(luaL_optinteger(L, 1, 0));
#ifdef __OHOS__
  SDL_OHOS_RequestSaveTransfer(mode);
#endif
  return 0;
}

// Returns the finished transfer result once: 0 nothing/cancelled, 1 exported,
// 2 imported, negative failed.
int l_take_save_transfer_result(lua_State* L) {
  int result = 0;
#ifdef __OHOS__
  result = SDL_OHOS_TakeSaveTransferResult();
#endif
  lua_pushinteger(L, result);
  return 1;
}

constexpr std::array<struct luaL_Reg, 6> sdl_wmlib{
    {{"setIconWin32", l_set_icon_win32},
     {"showCursor", l_show_cursor},
     {"getVideoDriver", l_get_video_driver},
     {"requestSaveTransfer", l_request_save_transfer},
     {"takeSaveTransferResult", l_take_save_transfer_result},
     {nullptr, nullptr}}};

}  // namespace

int luaopen_sdl_wm(lua_State* L) {
  lua_newtable(L);
  luaT_setfuncs(L, sdl_wmlib.data());

  return 1;
}

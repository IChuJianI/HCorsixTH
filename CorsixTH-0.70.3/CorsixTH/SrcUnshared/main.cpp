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

#include "../Src/main.h"

#include "config.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_main.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "../Src/bootstrap.h"
#include "../Src/lua.hpp"
#include "../Src/sdl_core.h"
#include "../Src/th_lua.h"
#ifdef __OHOS__
#include <SDL3/SDL_system.h>
#include <hilog/log.h>
#define HCLOG(msg) OH_LOG_Print(LOG_APP, LOG_INFO, 0x0000, "HCorsixTH", "%{public}s", msg)
#define HCLOGF(fmt, ...) OH_LOG_Print(LOG_APP, LOG_INFO, 0x0000, "HCorsixTH", fmt, ##__VA_ARGS__)

#include "../Src/th_sound.h"
#endif
#ifdef WITH_UPDATE_CHECK
#include <curl/curl.h>
#endif
#ifdef WITH_TRACY
#include <tracy/Tracy.hpp>
#include <tracy/TracyLua.hpp>
#endif

// Template magic for checking type equality
template <typename T1, typename T2>
struct types_equal {
  enum {
    result = -1,
  };
};

template <typename T1>
struct types_equal<T1, T1> {
  enum {
    result = 1,
  };
};

#ifdef WITH_TRACY

/// Replacement Lua Hook for Tracy Lua instrumentation
/**
 * As of this implementation the lua hook included in Tracy does not handle
 * errors caught by pcall, so we implement our own hook that does. See:
 * https://github.com/wolfpld/tracy/issues/1320
 */
void l_tracy_hook(lua_State* L, lua_Debug* ar) {
  using namespace tracy;
  static int depth = 0;
  if (ar->event == LUA_HOOKCALL) {
    lua_getinfo(L, "Snl", ar);
    depth++;

    char src[256];
    detail::LuaShortenSrc(src, ar->short_src);

    const auto srcloc = Profiler::AllocSourceLocation(
        ar->currentline, src, ar->name ? ar->name : ar->short_src);
    TracyQueuePrepare(QueueType::ZoneBeginAllocSrcLoc);
    MemWrite(&item->zoneBegin.time, Profiler::GetTime());
    MemWrite(&item->zoneBegin.srcloc, srcloc);
    TracyQueueCommit(zoneBeginThread);
  } else if (ar->event == LUA_HOOKRET) {
    do {
      depth--;
      TracyQueuePrepare(QueueType::ZoneEnd);
      MemWrite(&item->zoneEnd.time, Profiler::GetTime());
      TracyQueueCommit(zoneEndThread);
    } while (lua_getstack(L, depth, ar) == 0);
  }
}

#endif

//! Program entry point
/*!
    Prepares a Lua state for, and catches errors from, lua_init(). By
    executing in Lua mode as soon as possible, errors can be nicely caught
    sooner, hence this function does as little as possible and leaves the rest
    for lua_init().
*/
int main(int argc, char** argv) {
#ifdef __OHOS__
  HCLOG("enter SDL_main");
  // SDL's OpenHarmony entry point calls SDL_main with argc=0/argv=NULL.
  // Point CorsixTH at the data files extracted into the app's files dir and
  // give the game a private HOME so its config and saves stay inside the app
  // sandbox.
  HCLOG("calling SDL_GetOpenHarmonyInternalStoragePath");
  const char* storage = SDL_GetOpenHarmonyInternalStoragePath();
  HCLOG(storage != nullptr ? "storage path ok" : "storage path NULL");
  if (storage != nullptr) {
    HCLOG("creating dirs");
    const std::filesystem::path corsix_dir =
        std::filesystem::path(storage) / "corsix";
    const std::filesystem::path home_dir = corsix_dir / "user";
    const std::filesystem::path interpreter =
        corsix_dir / "data" / "CorsixTH.lua";
    std::error_code ec;
    std::filesystem::create_directories(home_dir, ec);
    HCLOG("dirs created");
    std::filesystem::current_path(corsix_dir, ec);
    setenv("HOME", home_dir.c_str(), 1);
    unsetenv("XDG_CONFIG_HOME");
    HCLOG("env set");
    static std::vector<std::string> ohos_args{
        "corsix-th", "--interpreter=" + interpreter.string()};
    static std::vector<char*> ohos_argv;
    if (ohos_argv.empty()) {
      for (auto& arg : ohos_args) {
        ohos_argv.push_back(const_cast<char*>(arg.c_str()));
      }
    }
    argc = static_cast<int>(ohos_argv.size());
    argv = ohos_argv.data();
    HCLOG("args built");
  }
#endif
  HCLOG("prologue done");

  struct compile_time_lua_check {
    // Lua 5.1, not 5.0, is required
    int lua_5_point_1_required[LUA_VERSION_NUM >= 501 ? 1 : -1];

    // Lua numbers must be doubles so that the mantissa has at least
    // 32 bits (floats only have 24 bits)
    int number_is_double[types_equal<lua_Number, double>::result];
  };

#ifdef WITH_UPDATE_CHECK
  curl_global_init(CURL_GLOBAL_DEFAULT);
#endif

  bool bRun = true;

  while (bRun) {
    HCLOG("creating lua state");
    lua_state_unique_ptr L(luaL_newstate());
    if (L == nullptr) {
      std::fprintf(stderr,
                   "Fatal error starting CorsixTH: "
                   "Cannot open Lua state.\n");
      return 0;
    }
#ifdef WITH_TRACY
    tracy::LuaRegister(L.get());
#endif
#ifdef TRACY_ENABLE
    lua_sethook(L.get(), l_tracy_hook, LUA_MASKCALL | LUA_MASKRET, 0);
#endif
    lua_atpanic(L.get(), lua_panic);
    luaL_openlibs(L.get());
    lua_settop(L.get(), 0);
    lua_pushcfunction(L.get(), lua_stacktrace);
    lua_pushcfunction(L.get(), lua_init);

    // Move command line parameters onto the Lua stack
    lua_checkstack(L.get(), argc);
    for (int i = 0; i < argc; ++i) {
      lua_pushstring(L.get(), argv[i]);
    }

    HCLOG("calling lua_init");
    try {
      if (lua_pcall(L.get(), argc, 0, 1) != 0) {
        const char* err = lua_tostring(L.get(), -1);
        if (err != nullptr) {
          HCLOGF("lua_init error: %{public}s", err);
        } else {
          HCLOG("An error has occurred in CorsixTH: Uncaught non-string Lua error");
        }
        lua_pushcfunction(L.get(), bootstrap_lua_error_report);
        lua_insert(L.get(), -2);
        if (lua_pcall(L.get(), 1, 0, 0) != 0) {
          HCLOGF("bootstrap error: %{public}s", lua_tostring(L.get(), -1));
        }
      }
      lua_getglobal(L.get(), "TheApp");
      bool has_app = lua_istable(L.get(), -1);
      lua_pop(L.get(), 1);
      if (has_app) {
        HCLOG("entering mainloop");
        mainloop(L.get());
        HCLOG("mainloop returned");
      } else {
        HCLOG("no TheApp (bootstrap error screen was shown); stopping");
        bRun = false;
      }
    } catch (const std::exception& e) {
      HCLOGF("C++ exception: %{public}s", e.what());
      bRun = false;
    } catch (...) {
      HCLOG("unknown C++ exception");
      bRun = false;
    }

    lua_getfield(L.get(), LUA_REGISTRYINDEX, "_RESTART");
    bRun = lua_toboolean(L.get(), -1) != 0;

    // Destroy the lua_State before SDL so that any SDL resource owned by
    // Lua can be freed first.
    L.reset(nullptr);
#ifdef __OHOS__
    th_audio::destroy_mixer();
#endif
    MIX_Quit();
    SDL_Quit();

    if (bRun) {
      std::printf("\n\nRestarting...\n\n\n");
    }
  }
#ifdef WITH_UPDATE_CHECK
  curl_global_cleanup();
#endif
  return 0;
}

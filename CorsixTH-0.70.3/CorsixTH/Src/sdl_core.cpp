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

#include "sdl_core.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#ifdef TRACY_ENABLE
#include <tracy/Tracy.hpp>
#endif

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string_view>

#include "lua.hpp"
#include "lua_sdl.h"
#include "th_gfx_sdl.h"
#include "th_lua.h"

namespace {

int l_init(lua_State* L) {
  Uint32 flags = 0;
  int i;
  int argc = lua_gettop(L);
  for (i = 1; i <= argc; ++i) {
    const char* s = luaL_checkstring(L, i);
    if (std::strcmp(s, "video") == 0)
      flags |= SDL_INIT_VIDEO;
    else if (std::strcmp(s, "audio") == 0)
      flags |= SDL_INIT_AUDIO;
    else if (std::strcmp(s, "timer") == 0)
      flags |= 0;  // Timers are always available in SDL3.
    else if (std::strcmp(s, "*") == 0)
      flags |= SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS;
    else
      luaL_argerror(L, i, "Expected SDL part name");
  }
  if (!SDL_Init(flags)) {
    std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
    lua_pushboolean(L, 0);
    return 1;
  }
  if (!MIX_Init()) {
    std::fprintf(stderr, "MIX_Init failed: %s\n", SDL_GetError());
    lua_pushboolean(L, 0);
    return 1;
  }

  lua_pushboolean(L, 1);
  return 1;
}

Uint32 timer_frame_callback(void* userdata, SDL_TimerID timer_id,
                            Uint32 interval) {
  SDL_Event e;
  e.type = SDL_USEREVENT_TICK;
  SDL_PushEvent(&e);
  return interval;
}

class fps_ctrl {
 public:
  bool limit_fps{true};
  bool track_fps{true};

  size_t q_front{0};
  size_t q_back{0};
  int frame_count{0};
  std::array<Uint32, 4096> frame_time{};

  void init() {
    limit_fps = true;
    track_fps = true;
    q_front = 0;
    q_back = 0;
    frame_count = 0;
  }

  void count_frame() {
    Uint32 now = SDL_GetTicks();
    frame_time[q_front] = now;
    q_front = (q_front + 1) % frame_time.size();
    if (q_front == q_back) {
      q_back = (q_back + 1) % frame_time.size();
    } else {
      ++frame_count;
    }

    if (now < 1000) {
      now = 0;
    } else {
      now -= 1000;
    }

    while (frame_time[q_back] < now) {
      --frame_count;
      q_back = (q_back + 1) % frame_time.size();
    }
  }
};

fps_ctrl fps;
constexpr uint32_t infinite_loop_limit{100};
uint32_t infinite_loop_counter{0};

void l_infinite_loop_hook(lua_State* L, lua_Debug*) {
  infinite_loop_counter++;
  if (infinite_loop_counter >= infinite_loop_limit) {
    luaL_error(L, "Suspected infinite loop");
  }
}

void l_push_modifiers_table(lua_State* L, SDL_Keymod mod) {
  lua_newtable(L);
  if ((mod & SDL_KMOD_SHIFT) != 0) {
    luaT_pushtablebool(L, "shift", true);
  }
  if ((mod & SDL_KMOD_ALT) != 0) {
    luaT_pushtablebool(L, "alt", true);
  }
  if ((mod & SDL_KMOD_CTRL) != 0) {
    luaT_pushtablebool(L, "ctrl", true);
  }
  if ((mod & SDL_KMOD_GUI) != 0) {
    luaT_pushtablebool(L, "gui", true);
  }
  if ((mod & SDL_KMOD_NUM) != 0) {
    luaT_pushtablebool(L, "numlockactive", true);
  }
}

int l_get_key_modifiers(lua_State* L) {
  l_push_modifiers_table(L, SDL_GetModState());
  return 1;
}

int l_quit(lua_State*) {
  SDL_Event e;
  e.type = SDL_EVENT_QUIT;
  SDL_PushEvent(&e);
  return 0;
}

static void log_lua_error_text(const char* event, const char* text) {
  const char* ev = event != nullptr ? event : "?";
  char line[512];
  int pos = std::snprintf(line, sizeof line, "HCLUA[%s]: ", ev);
  if (pos < 0) pos = 0;
  if (static_cast<size_t>(pos) >= sizeof line) pos = sizeof line - 1;
  const char* p = text != nullptr ? text : "(null)";
  for (; *p != '\0'; ++p) {
    if (*p == '\n') {
      line[pos] = '\0';
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", line);
      pos = std::snprintf(line, sizeof line, "HCLUA[%s]: ", ev);
      if (pos < 0) pos = 0;
      if (static_cast<size_t>(pos) >= sizeof line) pos = sizeof line - 1;
    } else if (*p != '\r') {
      if (static_cast<size_t>(pos) + 1 < sizeof line) {
        line[pos++] = *p;
      }
    }
  }
  if (pos > 0) {
    line[pos] = '\0';
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", line);
  }
}

/// Lua CFunction error handler for dispatch calls
/**
 * Calls TheApp:errorHandler with the dispatch type and stacktrace of the
 * error.
 */
int l_error_handler(lua_State* L) {
  lua_getglobal(L, "debug");
  lua_getfield(L, -1, "traceback");
  int traceArgs = 1;
  if (lua_type(L, 1) == LUA_TSTRING) {
    traceArgs = 2;
    lua_pushvalue(L, 1);
  }
  lua_pushinteger(L, 2);  // skip this level of the traceback
  int err = lua_pcall(L, traceArgs, 1, 0);
  if (err != LUA_OK) {
    return err;
  }
  if (lua_type(L, -1) == LUA_TSTRING) {
    log_lua_error_text(lua_tostring(L, lua_upvalueindex(1)),
                       lua_tostring(L, -1));
  } else {
    log_lua_error_text(lua_tostring(L, lua_upvalueindex(1)),
                       "(traceback failed)");
  }

  lua_getglobal(L, "TheApp");
  lua_getfield(L, -1, "errorHandler");
  lua_pushvalue(L, -2);  // TheApp
  lua_pushvalue(L, lua_upvalueindex(1));
  lua_pushvalue(L, -5);  // The traceback result

  err = lua_pcall(L, 3, 0, 0);
  lua_pushinteger(L, err);
  return 1;
}

/// Add dispatch call to the stack
/**
 * The resulting lua stack becomes:
 * L(-4) - error handler function
 * L(-3) - dispatch function
 * L(-2) - TheApp global (first argument)
 * L(-1) - dispatch type string
 *
 * Further arguments can be added before calling with lua_pcall
 */
void push_app_dispatch(lua_State* L, std::string_view dispatch_event) {
  lua_pushlstring(L, dispatch_event.data(), dispatch_event.size());
  lua_pushcclosure(L, &l_error_handler, 1);
  lua_getglobal(L, "TheApp");
  lua_getfield(L, -1, "dispatch");
  lua_pushvalue(L, -2);
  lua_pushlstring(L, dispatch_event.data(), dispatch_event.size());

  lua_remove(L, -4);  // TheApp global
}

int l_track_fps(lua_State* L) {
  fps.track_fps = lua_isnone(L, 1) ? true : (lua_toboolean(L, 1) != 0);
  return 0;
}

int l_limit_fps(lua_State* L) {
  fps.limit_fps = lua_isnone(L, 1) ? true : (lua_toboolean(L, 1) != 0);
  return 0;
}

int l_get_fps(lua_State* L) {
  if (fps.track_fps) {
    lua_pushinteger(L, fps.frame_count);
  } else {
    lua_pushnil(L);
  }
  return 1;
}

int l_get_ticks(lua_State* L) {
  lua_pushinteger(L, static_cast<lua_Integer>(SDL_GetTicks()));
  return 1;
}

constexpr std::array<luaL_Reg, 8> sdllib{
    {{"init", l_init},
     {"quit", l_quit},
     {"getTicks", l_get_ticks},
     {"getKeyModifiers", l_get_key_modifiers},
     {"getFPS", l_get_fps},
     {"trackFPS", l_track_fps},
     {"limitFPS", l_limit_fps},
     {nullptr, nullptr}}};

void load_extra(lua_State* L, const char* name, lua_CFunction fn) {
  luaT_pushcfunction(L, fn);
  lua_call(L, 0, 1);
  lua_setfield(L, -2, name);
}

// The window manager can close the window (SDL_EVENT_QUIT) without Lua's
// App:exit() running, which would drop settings changed since the last save.
void save_config_on_quit(lua_State* L) {
  if (L == nullptr) {
    return;
  }
  const int top = lua_gettop(L);
  lua_getglobal(L, "TheApp");
  if (lua_istable(L, -1)) {
    for (const char* method : {"saveConfig", "saveHotkeys"}) {
      lua_getfield(L, -1, method);
      if (lua_isfunction(L, -1)) {
        lua_pushvalue(L, -2);  // TheApp as self
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
          log_lua_error_text("quit", lua_tostring(L, -1));
          lua_pop(L, 1);  // error message; TheApp stays on the stack
        }
      } else {
        lua_pop(L, 1);
      }
    }
  }
  lua_settop(L, top);
}

}  // namespace

constexpr std::string_view dispatch_keydown("keydown");
constexpr std::string_view dispatch_keyup("keyup");
constexpr std::string_view dispatch_textinput("textinput");
constexpr std::string_view dispatch_textediting("textediting");
constexpr std::string_view dispatch_buttondown("buttondown");
constexpr std::string_view dispatch_buttonup("buttonup");
constexpr std::string_view dispatch_mousewheel("mousewheel");
constexpr std::string_view dispatch_motion("motion");
constexpr std::string_view dispatch_multigesture("multigesture");
constexpr std::string_view dispatch_active("active");
constexpr std::string_view dispatch_music_over("music_over");
constexpr std::string_view dispatch_movie_over("movie_over");
constexpr std::string_view dispatch_sound_over("sound_over");
constexpr std::string_view dispatch_timer("timer");
constexpr std::string_view dispatch_callback("callback");
constexpr std::string_view dispatch_window_resize("window_resize");
constexpr std::string_view dispatch_frame("frame");

void mainloop(lua_State* L) {
  SDL_TimerID timer =
      SDL_AddTimer(usertick_period_ms, timer_frame_callback, nullptr);
  SDL_Event e;

#ifndef TRACY_ENABLE
  lua_Hook hookFn = lua_gethook(L);
  if (!hookFn) {
    lua_sethook(L, l_infinite_loop_hook, LUA_MASKCOUNT, 1e7);
  } else {
    std::printf(
        "Warning: Infinite loop detection disabled due to existing Lua hook\n");
  }
#endif

  // The renderer is needed to convert mouse event coordinates into the
  // logical render coordinate space (SDL3 dropped the automatic scaling SDL2
  // applied when a logical size was configured).
  SDL_Renderer* renderer = nullptr;
  lua_getglobal(L, "TheApp");
  if (!lua_istable(L, -1)) {
    lua_pop(L, 1);
    SDL_RemoveTimer(timer);
    return;
  }
  lua_getfield(L, -1, "video");
  if (lua_isuserdata(L, -1)) {
    auto* video = static_cast<render_target*>(lua_touserdata(L, -1));
    if (video != nullptr) renderer = video->get_renderer();
  }
  lua_pop(L, 1);
  lua_pop(L, 1);

  std::string_view last_dispatch;
  bool wait_error = false;

  while ((wait_error = SDL_WaitEvent(&e))) {
    bool do_frame = false;
    bool do_timer = false;
    do {
      if (renderer != nullptr) {
        SDL_ConvertEventToRenderCoordinates(renderer, &e);
      }
      int nargs;
      switch (e.type) {
        case SDL_EVENT_QUIT:
          save_config_on_quit(L);
          goto leave_loop;
        case SDL_EVENT_KEY_DOWN:
          last_dispatch = dispatch_keydown;
          push_app_dispatch(L, last_dispatch);
          lua_pushstring(L, SDL_GetKeyName(e.key.key));
          l_push_modifiers_table(L, e.key.mod);
          lua_pushboolean(L, e.key.repeat != 0);
          nargs = 4;
          break;
        case SDL_EVENT_KEY_UP:
          last_dispatch = dispatch_keyup;
          push_app_dispatch(L, last_dispatch);
          lua_pushstring(L, SDL_GetKeyName(e.key.key));
          l_push_modifiers_table(L, e.key.mod);
          nargs = 3;
          break;
        case SDL_EVENT_TEXT_INPUT:
          last_dispatch = dispatch_textinput;
          push_app_dispatch(L, last_dispatch);
          lua_pushstring(L, e.text.text);
          nargs = 2;
          break;
        case SDL_EVENT_TEXT_EDITING:
          last_dispatch = dispatch_textediting;
          push_app_dispatch(L, dispatch_textediting);
          lua_pushstring(L, e.edit.text);
          lua_pushinteger(L, e.edit.start);
          lua_pushinteger(L, e.edit.length);
          nargs = 4;
          break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
          last_dispatch = dispatch_buttondown;
          push_app_dispatch(L, last_dispatch);
          lua_pushinteger(L, e.button.button);
          lua_pushinteger(L, std::lround(e.button.x));
          lua_pushinteger(L, std::lround(e.button.y));
          nargs = 4;
          break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
          last_dispatch = dispatch_buttonup;
          push_app_dispatch(L, dispatch_buttonup);
          lua_pushinteger(L, e.button.button);
          lua_pushinteger(L, std::lround(e.button.x));
          lua_pushinteger(L, std::lround(e.button.y));
          nargs = 4;
          break;
        case SDL_EVENT_MOUSE_WHEEL:
          last_dispatch = dispatch_mousewheel;
          push_app_dispatch(L, last_dispatch);
          lua_pushnumber(L, e.wheel.x);
          lua_pushnumber(L, e.wheel.y);
          nargs = 3;
          break;
        case SDL_EVENT_MOUSE_MOTION:
          last_dispatch = dispatch_motion;
          push_app_dispatch(L, last_dispatch);
          // SDL3 reports render-space coordinates as floats; the Lua UI and
          // TH.cursor.setPosition expect integer pixel coordinates.
          lua_pushinteger(L, std::lround(e.motion.x));
          lua_pushinteger(L, std::lround(e.motion.y));
          lua_pushinteger(L, std::lround(e.motion.xrel));
          lua_pushinteger(L, std::lround(e.motion.yrel));
          nargs = 5;
          break;
        case SDL_EVENT_PINCH_UPDATE:
          // SDL3 replaced SDL_MULTIGESTURE with pinch events; map the scale
          // change onto the multigesture dispatch the Lua side understands.
          last_dispatch = dispatch_multigesture;
          push_app_dispatch(L, last_dispatch);
          lua_pushinteger(L, 2);  // numFingers
          lua_pushnumber(L, 0);   // dTheta
          lua_pushnumber(L, static_cast<lua_Number>(e.pinch.scale - 1.0f));
          lua_pushnumber(L, e.pinch.focus_x);
          lua_pushnumber(L, e.pinch.focus_y);
          nargs = 6;
          break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
          last_dispatch = dispatch_active;
          push_app_dispatch(L, last_dispatch);
          lua_pushinteger(L, 1);
          nargs = 2;
          break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
          last_dispatch = dispatch_active;
          push_app_dispatch(L, last_dispatch);
          lua_pushinteger(L, 0);
          nargs = 2;
          break;
        case SDL_EVENT_WINDOW_RESIZED:
          last_dispatch = dispatch_window_resize;
          push_app_dispatch(L, last_dispatch);
          lua_pushinteger(L, e.window.data1);
          lua_pushinteger(L, e.window.data2);
          nargs = 3;
          break;
        case SDL_USEREVENT_MUSIC_OVER:
          last_dispatch = dispatch_music_over;
          push_app_dispatch(L, last_dispatch);
          nargs = 1;
          break;
        case SDL_USEREVENT_MUSIC_LOADED:
          last_dispatch = dispatch_callback;
          lua_pushlstring(L, last_dispatch.data(), last_dispatch.size());
          lua_pushcclosure(L, &l_error_handler, 1);
          lua_pushcfunction(L, &l_load_music_async_callback);
          lua_pushlightuserdata(L, e.user.data1);
          if (lua_pcall(L, 1, 0, -3) != LUA_OK) {
            SDL_RemoveTimer(timer);
          }
          lua_pop(L, 1);  // Remove l_error_handler
          nargs = 0;
          break;
        case SDL_USEREVENT_TICK:
          do_timer = true;
          nargs = 0;
          break;
        case SDL_USEREVENT_MOVIE_OVER:
          last_dispatch = dispatch_movie_over;
          push_app_dispatch(L, last_dispatch);
          nargs = 1;
          break;
        case SDL_USEREVENT_SOUND_OVER:
          last_dispatch = dispatch_sound_over;
          push_app_dispatch(L, last_dispatch);
          lua_pushinteger(L, *(static_cast<int*>(e.user.data1)));
          nargs = 2;
          break;
        default:
          nargs = 0;
          break;
      }
      if (nargs != 0) {
        int res = lua_pcall(L, nargs + 1, 1, -3 - nargs);
        if (res != LUA_OK) {
          const char* err_type = lua_typename(L, lua_type(L, -1));
          const char* err_msg = lua_tostring(L, -1);
          char msg[512];
          std::snprintf(msg, sizeof msg, "Error in %.*s (%s): %s",
                        static_cast<int>(last_dispatch.size()),
                        last_dispatch.data(), err_type,
                        err_msg != nullptr ? err_msg : "<non-string>");
          SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", msg);
          luaL_traceback(L, L, err_msg, 1);
          if (lua_type(L, -1) == LUA_TSTRING) {
            log_lua_error_text("dispatch", lua_tostring(L, -1));
          }
          lua_pop(L, 1);
        }
        do_frame = do_frame || (lua_toboolean(L, -1) != 0);
        lua_pop(L, 2);
      }
    } while (SDL_PollEvent(&e));
    if (do_timer) {
      last_dispatch = dispatch_timer;
      push_app_dispatch(L, last_dispatch);
      int res = lua_pcall(L, 2, 1, -4);
      if (res != LUA_OK) {
        const char* err_type = lua_typename(L, lua_type(L, -1));
        const char* err_msg = lua_tostring(L, -1);
        char msg[512];
        std::snprintf(msg, sizeof msg, "Error in timer callback (%s): %s",
                      err_type, err_msg != nullptr ? err_msg : "<non-string>");
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", msg);
        luaL_traceback(L, L, err_msg, 1);
        if (lua_type(L, -1) == LUA_TSTRING) {
          log_lua_error_text("timer", lua_tostring(L, -1));
        }
        lua_pop(L, 1);
      }
      do_frame = do_frame || (lua_toboolean(L, -1) != 0);
      lua_pop(L, 2);
    }
    if (do_frame || !fps.limit_fps) {
      last_dispatch = dispatch_frame;
      do {
        if (fps.track_fps) {
          fps.count_frame();
        }
        push_app_dispatch(L, last_dispatch);
        int res = lua_pcall(L, 2, 1, -4);
        if (res != LUA_OK) {
          const char* err_type = lua_typename(L, lua_type(L, -1));
          const char* err_msg = lua_tostring(L, -1);
          char msg[512];
          std::snprintf(msg, sizeof msg, "Error in frame callback (%s): %s",
                        err_type, err_msg != nullptr ? err_msg : "<non-string>");
          SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", msg);
          luaL_traceback(L, L, err_msg, 1);
          if (lua_type(L, -1) == LUA_TSTRING) {
            log_lua_error_text("frame", lua_tostring(L, -1));
          }
          lua_pop(L, 1);
        } else {
          do_frame = do_frame || (lua_toboolean(L, -1) != 0);
          lua_pop(L, 2);
        }
        infinite_loop_counter = 0;
      } while (fps.limit_fps == false && !SDL_PollEvent(nullptr));
    }

    // No events pending - a good time to do a bit of garbage collection
    lua_gc(L, LUA_GCSTEP, 2);
    infinite_loop_counter = 0;
  }

  if (!wait_error) {
    std::fprintf(stderr, "%s\n", SDL_GetError());
  }

leave_loop:
  SDL_RemoveTimer(timer);
}

int luaopen_sdl(lua_State* L) {
  fps.init();
  luaT_register(L, "sdl", sdllib);
  load_extra(L, "audio", luaopen_sdl_audio);
  load_extra(L, "wm", luaopen_sdl_wm);

  return 1;
}

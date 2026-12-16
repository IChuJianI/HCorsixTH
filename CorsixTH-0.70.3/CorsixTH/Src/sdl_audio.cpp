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

#include "config.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "lua.hpp"
#include "lua_sdl.h"
#include "th_lua.h"
#include "th_sound.h"
#include "xmi2mid.h"

class music {
 public:
  MIX_Audio* pMusic{nullptr};

  music() = default;

  ~music() {
    if (pMusic) {
      MIX_DestroyAudio(pMusic);
      pMusic = nullptr;
    }
  }
};

namespace {

MIX_Track* g_music_track = nullptr;
std::string g_sound_font;

constexpr const char* mix_prop_soundfont_path_string =
    "SDL_mixer.decoder.fluidsynth.soundfont_path";

void audio_music_over_callback(void* userdata, MIX_Track* track) {
  SDL_Event e;
  e.type = SDL_USEREVENT_MUSIC_OVER;
  SDL_PushEvent(&e);
}

int l_init(lua_State* L) {
  size_t soundfont_path_len;
  const char* sound_font = luaL_optlstring(L, 4, nullptr, &soundfont_path_len);
  int freq = static_cast<int>(luaL_optinteger(L, 1, 22050));
  int channels = static_cast<int>(luaL_optinteger(L, 2, 2));

  if (sound_font != nullptr) {
    g_sound_font = sound_font;
  } else {
    g_sound_font.clear();
  }

  MIX_Mixer* mixer = th_audio::mixer(freq, channels);
  if (mixer == nullptr) {
    lua_pushboolean(L, 0);
    lua_pushstring(L, SDL_GetError());
    return 2;
  }
  if (g_music_track == nullptr) {
    g_music_track = MIX_CreateTrack(mixer);
    if (g_music_track == nullptr) {
      lua_pushboolean(L, 0);
      lua_pushstring(L, SDL_GetError());
      return 2;
    }
  }
  MIX_SetTrackStoppedCallback(g_music_track, audio_music_over_callback,
                              nullptr);
  lua_pushboolean(L, 1);
  return 1;
}

int l_destroy(lua_State* L) {
  g_music_track = nullptr;
  th_audio::destroy_mixer();
  return 0;
}

struct load_music_async_data {
  lua_State* L;
  MIX_Audio* music;
  SDL_IOStream* rwop;
  char* err;
  SDL_Thread* thread;
};

MIX_Audio* createMusicAudio(SDL_IOStream* stream, MIX_Mixer* mixer) {
  if (g_sound_font.empty()) {
    return MIX_LoadAudio_IO(mixer, stream, true, true);
  }
  SDL_PropertiesID audioProps = SDL_CreateProperties();
  SDL_SetPointerProperty(audioProps, MIX_PROP_AUDIO_LOAD_IOSTREAM_POINTER,
                         stream);
  SDL_SetBooleanProperty(audioProps, MIX_PROP_AUDIO_LOAD_CLOSEIO_BOOLEAN,
                         true);
  SDL_SetBooleanProperty(audioProps, MIX_PROP_AUDIO_LOAD_PREDECODE_BOOLEAN,
                         true);
  if (mixer != nullptr) {
    SDL_SetPointerProperty(audioProps,
                           MIX_PROP_AUDIO_LOAD_PREFERRED_MIXER_POINTER, mixer);
  }
  SDL_SetStringProperty(audioProps, mix_prop_soundfont_path_string,
                        g_sound_font.c_str());
  MIX_Audio* audio = MIX_LoadAudioWithProperties(audioProps);
  SDL_DestroyProperties(audioProps);
  return audio;
}

int load_music_async_thread(void* arg) {
  load_music_async_data* async = (load_music_async_data*)arg;

  async->music =
      createMusicAudio(async->rwop, th_audio::mixer(0, 0));
  async->rwop = nullptr;
  if (async->music == nullptr) {
    size_t iLen = std::strlen(SDL_GetError()) + 1;
    async->err = (char*)malloc(iLen);
    std::memcpy(async->err, SDL_GetError(), iLen);
  }
  SDL_Event e;
  e.type = SDL_USEREVENT_MUSIC_LOADED;
  e.user.data1 = arg;
  SDL_PushEvent(&e);
  return 0;
}

int l_load_music_async(lua_State* L) {
  size_t iLength;
  const uint8_t* pData = luaT_checkfile(L, 1, &iLength);
  luaL_checktype(L, 2, LUA_TFUNCTION);
  SDL_IOStream* rwop = SDL_IOFromConstMem(pData, (int)iLength);
  lua_settop(L, 2);

  load_music_async_data* async = luaT_new<load_music_async_data>(L);
  lua_pushlightuserdata(L, async);
  lua_pushvalue(L, -2);
  lua_settable(L, LUA_REGISTRYINDEX);
  async->L = L;
  async->music = nullptr;
  async->rwop = rwop;
  async->err = nullptr;
  lua_createtable(L, 2, 0);
  lua_pushvalue(L, 2);
  lua_rawseti(L, -2, 1);
  luaT_stdnew<music>(L, luaT_environindex, true);
  lua_pushvalue(L, 1);
  luaT_setenvfield(L, -2, "data");
  lua_rawseti(L, -2, 2);
  lua_settable(L, LUA_REGISTRYINDEX);

  /*
      In registry:
        [light userdata async] -> [full userdata async]
        [full userdata async] -> {
          [1] = callback_function,
          [2] = empty music_t userdata,
        }

      New thread will load music, and inform the main loop, which will then
      call the callback and remove the new entries from the registry.
  */

  async->thread =
      SDL_CreateThread(load_music_async_thread, "music_thread", async);

  return 0;
}

int l_load_music(lua_State* L) {
  size_t iLength;
  const uint8_t* pData = luaT_checkfile(L, 1, &iLength);
  SDL_IOStream* rwop = SDL_IOFromConstMem(pData, (int)iLength);
  MIX_Audio* pMusic = createMusicAudio(rwop, th_audio::mixer(0, 0));
  if (pMusic == nullptr) {
    lua_pushnil(L);
    lua_pushstring(L, SDL_GetError());
    return 2;
  }
  music* pLMusic = luaT_stdnew<music>(L, luaT_environindex, true);
  pLMusic->pMusic = pMusic;
  lua_pushvalue(L, 1);
  luaT_setenvfield(L, -2, "data");
  return 1;
}

int l_music_volume(lua_State* L) {
  lua_Number fValue = luaL_checknumber(L, 1);
  if (fValue < 0) fValue = 0;
  if (fValue > 1) fValue = 1;
  if (g_music_track != nullptr) {
    MIX_SetTrackGain(g_music_track, static_cast<float>(fValue));
  }
  return 0;
}

int l_play_music(lua_State* L) {
  music* pLMusic = luaT_testuserdata<music>(L, -1);
  int loops = static_cast<int>(luaL_optinteger(L, 2, 1));

  if (g_music_track == nullptr) {
    lua_pushnil(L);
    lua_pushstring(L, "audio system is not initialized");
    return 2;
  }
  if (!MIX_SetTrackAudio(g_music_track, pLMusic->pMusic)) {
    lua_pushnil(L);
    lua_pushstring(L, SDL_GetError());
    return 2;
  }
  SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetNumberProperty(props, MIX_PROP_PLAY_LOOPS_NUMBER, loops);
  bool started = MIX_PlayTrack(g_music_track, props);
  SDL_DestroyProperties(props);
  if (!started) {
    lua_pushnil(L);
    lua_pushstring(L, SDL_GetError());
    return 2;
  }
  lua_pushboolean(L, 1);
  return 1;
}

int l_pause_music(lua_State* L) {
  bool paused = false;
  if (g_music_track != nullptr) {
    MIX_PauseTrack(g_music_track);
    paused = MIX_TrackPaused(g_music_track);
  }
  lua_pushboolean(L, paused ? 1 : 0);
  return 1;
}

int l_resume_music(lua_State* L) {
  bool paused = false;
  if (g_music_track != nullptr) {
    MIX_ResumeTrack(g_music_track);
    paused = MIX_TrackPaused(g_music_track);
  }
  lua_pushboolean(L, paused ? 0 : 1);
  return 1;
}

int l_stop_music(lua_State* L) {
  if (g_music_track != nullptr) {
    MIX_StopTrack(g_music_track, 0);
  }
  return 0;
}

int l_transcode_xmi(lua_State* L) {
  size_t iLength;
  const uint8_t* pData = luaT_checkfile(L, 1, &iLength);

  try {
    size_t iMidLength;
    uint8_t* pMidData = transcode_xmi_to_midi(pData, iLength, &iMidLength);
    if (pMidData == nullptr) {
      lua_pushnil(L);
      lua_pushliteral(L, "Unable to transcode XMI to MIDI");
      return 2;
    }
    lua_pushlstring(L, reinterpret_cast<char*>(pMidData), iMidLength);
    delete[] pMidData;
  } catch (const std::exception& e) {
    luaL_error(L, "transcode_xmi exception: %s", e.what());
  }

  return 1;
}

constexpr std::array<struct luaL_Reg, 4> sdl_audiolib{
    {{"init", l_init},
     {"transcodeXmiToMid", l_transcode_xmi},
     {"destroy", l_destroy},
     {nullptr, nullptr}}};

constexpr std::array<struct luaL_Reg, 8> sdl_musiclib{
    {{"loadMusic", l_load_music},
     {"loadMusicAsync", l_load_music_async},
     {"playMusic", l_play_music},
     {"stopMusic", l_stop_music},
     {"pauseMusic", l_pause_music},
     {"resumeMusic", l_resume_music},
     {"setMusicVolume", l_music_volume},
     {nullptr, nullptr}}};

}  // namespace

int l_load_music_async_callback(lua_State* L) {
  load_music_async_data* async = (load_music_async_data*)lua_touserdata(L, 1);

  // Frees resources allocated to the thread
  SDL_WaitThread(async->thread, nullptr);

  // Replace light UD with full UD
  lua_pushvalue(L, 1);
  lua_gettable(L, LUA_REGISTRYINDEX);
  lua_insert(L, 1);
  lua_pushnil(L);
  lua_settable(L, LUA_REGISTRYINDEX);

  // Get CB function
  lua_pushvalue(L, 1);
  lua_gettable(L, LUA_REGISTRYINDEX);
  lua_rawgeti(L, -1, 1);

  // Push CB arguments
  int nargs = 1;
  if (async->music == nullptr) {
    lua_pushnil(L);
    if (async->err) {
      if (*async->err) {
        lua_pushstring(L, async->err);
        nargs = 2;
      }
      free(async->err);
    }
  } else {
    lua_rawgeti(L, 2, 2);
    music* pLMusic = (music*)lua_touserdata(L, -1);
    pLMusic->pMusic = async->music;
    async->music = nullptr;
  }

  // Finish cleanup
  lua_pushvalue(L, 1);
  lua_pushnil(L);
  lua_settable(L, LUA_REGISTRYINDEX);

  // Callback
  lua_call(L, nargs, 0);

  return 0;
}

int luaopen_sdl_audio(lua_State* L) {
  lua_newtable(L);
  luaT_setfuncs(L, sdl_audiolib.data());
  lua_pushboolean(L, 1);
  lua_setfield(L, -2, "loaded");

  lua_createtable(L, 0, 2);
  lua_pushvalue(L, -1);
  lua_replace(L, luaT_environindex);
  lua_pushvalue(L, luaT_environindex);
  luaT_pushcclosure(L, luaT_stdgc<music, luaT_environindex>, 1);
  lua_setfield(L, -2, "__gc");
  lua_pushvalue(L, 1);
  lua_setfield(L, -2, "__index");
  lua_pop(L, 1);
  luaT_setfuncs(L, sdl_musiclib.data());

  return 1;
}

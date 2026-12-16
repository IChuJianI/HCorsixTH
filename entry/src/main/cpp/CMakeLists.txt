cmake_minimum_required(VERSION 3.16)

project(hcorsixth LANGUAGES C CXX)

if(DEFINED PACKAGE_FIND_FILE)
    include(${PACKAGE_FIND_FILE})
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(THIRD_PARTY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
set(CORSIX_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../../CorsixTH-0.70.3)
set(CORSIX_SRC ${CORSIX_ROOT}/CorsixTH/Src)

get_filename_component(PROJ_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../.. ABSOLUTE)
add_compile_options(-ffile-prefix-map=${PROJ_ROOT}=.)
if(DEFINED ENV{DEVECO_SDK_HOME})
    add_compile_options(-ffile-prefix-map=$ENV{DEVECO_SDK_HOME}=hmos-sdk)
endif()
set(CMAKE_SKIP_BUILD_RPATH ON)

if(NOT EXISTS ${CORSIX_SRC}/main.cpp)
    message(FATAL_ERROR "CorsixTH sources not found at ${CORSIX_SRC}")
endif()

find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

# ---------------------------------------------------------------------------
# SDL3 (OpenHarmony backend, built as shared libSDL3.so for the XComponent)
# ---------------------------------------------------------------------------
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_OPENGLES ON CACHE BOOL "" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
add_subdirectory(${THIRD_PARTY_DIR}/SDL ${CMAKE_CURRENT_BINARY_DIR}/SDL EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# SDL3_mixer (static; WAV/AIFF/VOC/AU/MP3/Vorbis + timidity MIDI)
# ---------------------------------------------------------------------------
set(BUILD_SHARED_LIBS OFF)
set(SDLMIXER_VENDORED OFF CACHE BOOL "" FORCE)
set(SDLMIXER_TESTS OFF CACHE BOOL "" FORCE)
set(SDLMIXER_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDLMIXER_INSTALL OFF CACHE BOOL "" FORCE)
set(SDLMIXER_FLAC OFF CACHE BOOL "" FORCE)
set(SDLMIXER_GME OFF CACHE BOOL "" FORCE)
set(SDLMIXER_MOD OFF CACHE BOOL "" FORCE)
set(SDLMIXER_MP3 ON CACHE BOOL "" FORCE)
set(SDLMIXER_MP3_DRMP3 ON CACHE BOOL "" FORCE)
set(SDLMIXER_MP3_MPG123 OFF CACHE BOOL "" FORCE)
set(SDLMIXER_MIDI ON CACHE BOOL "" FORCE)
set(SDLMIXER_MIDI_FLUIDSYNTH OFF CACHE BOOL "" FORCE)
set(SDLMIXER_MIDI_TIMIDITY ON CACHE BOOL "" FORCE)
set(SDLMIXER_OPUS OFF CACHE BOOL "" FORCE)
set(SDLMIXER_VORBIS_STB ON CACHE BOOL "" FORCE)
set(SDLMIXER_VORBIS_VORBISFILE OFF CACHE BOOL "" FORCE)
set(SDLMIXER_VORBIS_TREMOR OFF CACHE BOOL "" FORCE)
set(SDLMIXER_WAVPACK OFF CACHE BOOL "" FORCE)
add_subdirectory(${THIRD_PARTY_DIR}/SDL_mixer ${CMAKE_CURRENT_BINARY_DIR}/SDL_mixer EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# libpng (static; only used for screenshots)
# ---------------------------------------------------------------------------
set(PNG_SHARED OFF CACHE BOOL "" FORCE)
set(PNG_STATIC ON CACHE BOOL "" FORCE)
set(PNG_TESTS OFF CACHE BOOL "" FORCE)
set(PNG_TOOLS OFF CACHE BOOL "" FORCE)
set(PNG_EXECUTABLES OFF CACHE BOOL "" FORCE)
set(PNG_HARDWARE_OPTIMIZATIONS OFF CACHE BOOL "" FORCE)
add_subdirectory(${THIRD_PARTY_DIR}/libpng ${CMAKE_CURRENT_BINARY_DIR}/libpng EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# FreeType (static; font rendering for CorsixTH)
# ---------------------------------------------------------------------------
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_ENABLE_Testing OFF CACHE BOOL "" FORCE)
add_subdirectory(${THIRD_PARTY_DIR}/freetype ${CMAKE_CURRENT_BINARY_DIR}/freetype EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Lua 5.4.7 (static)
# ---------------------------------------------------------------------------
set(LUA_CORE_SOURCES
    lapi.c lcode.c lctype.c ldebug.c ldo.c ldump.c lfunc.c lgc.c llex.c lmem.c
    lobject.c lopcodes.c lparser.c lstate.c lstring.c ltable.c ltm.c lundump.c
    lvm.c lzio.c lauxlib.c lbaselib.c lcorolib.c ldblib.c liolib.c lmathlib.c
    loadlib.c loslib.c lstrlib.c ltablib.c lutf8lib.c linit.c
)
list(TRANSFORM LUA_CORE_SOURCES PREPEND ${THIRD_PARTY_DIR}/lua/src/)
add_library(lua_static STATIC ${LUA_CORE_SOURCES})
target_include_directories(lua_static PUBLIC ${THIRD_PARTY_DIR}/lua/src)
target_compile_definitions(lua_static PRIVATE LUA_USE_POSIX)

# ---------------------------------------------------------------------------
# CorsixTH game (libmain.so, entry point SDL_main called by libSDL3.so)
# ---------------------------------------------------------------------------
set(CORSIX_SOURCES
    ${CORSIX_SRC}/random.c
    ${CORSIX_SRC}/bootstrap.cpp
    ${CORSIX_SRC}/iso_fs.cpp
    ${CORSIX_SRC}/lua_rnc.cpp
    ${CORSIX_SRC}/midi_player.cpp
    ${CORSIX_SRC}/persist_lua.cpp
    ${CORSIX_SRC}/run_length_encoder.cpp
    ${CORSIX_SRC}/sdl_audio.cpp
    ${CORSIX_SRC}/sdl_core.cpp
    ${CORSIX_SRC}/sdl_wm.cpp
    ${CORSIX_SRC}/th.cpp
    ${CORSIX_SRC}/th_gfx.cpp
    ${CORSIX_SRC}/th_gfx_font.cpp
    ${CORSIX_SRC}/th_gfx_sdl.cpp
    ${CORSIX_SRC}/th_lua.cpp
    ${CORSIX_SRC}/th_lua_anims.cpp
    ${CORSIX_SRC}/th_lua_gfx.cpp
    ${CORSIX_SRC}/th_lua_iso.cpp
    ${CORSIX_SRC}/th_lua_lfs_ext.cpp
    ${CORSIX_SRC}/th_lua_map.cpp
    ${CORSIX_SRC}/th_lua_midi.cpp
    ${CORSIX_SRC}/th_lua_movie.cpp
    ${CORSIX_SRC}/th_lua_sound.cpp
    ${CORSIX_SRC}/th_lua_strings.cpp
    ${CORSIX_SRC}/th_lua_ui.cpp
    ${CORSIX_SRC}/th_map.cpp
    ${CORSIX_SRC}/th_map_overlays.cpp
    ${CORSIX_SRC}/th_movie.cpp
    ${CORSIX_SRC}/th_pathfind.cpp
    ${CORSIX_SRC}/th_sound.cpp
    ${CORSIX_SRC}/th_strings.cpp
    ${CORSIX_SRC}/xmi2mid.cpp
    ${CORSIX_ROOT}/libs/rnc/rnc.cpp
    ${CORSIX_SRC}/main.cpp
    ${CORSIX_ROOT}/CorsixTH/SrcUnshared/main.cpp
    # Lua modules compiled in and preloaded by main.cpp (CORSIX_TH_LINK_LUA_MODULES)
    ${THIRD_PARTY_DIR}/luafilesystem/lfs.c
    ${THIRD_PARTY_DIR}/lpeg/lpcap.c
    ${THIRD_PARTY_DIR}/lpeg/lpcode.c
    ${THIRD_PARTY_DIR}/lpeg/lpcset.c
    ${THIRD_PARTY_DIR}/lpeg/lpprint.c
    ${THIRD_PARTY_DIR}/lpeg/lptree.c
    ${THIRD_PARTY_DIR}/lpeg/lpvm.c
)

add_library(main SHARED ${CORSIX_SOURCES})
set_target_properties(main PROPERTIES
    OUTPUT_NAME "main"
)
target_include_directories(main PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/corsix
    ${CORSIX_SRC}
    ${CORSIX_ROOT}/libs
    ${CORSIX_ROOT}/libs/rnc
    ${THIRD_PARTY_DIR}/lpeg
    ${THIRD_PARTY_DIR}/luafilesystem
)
target_link_libraries(main PRIVATE
    SDL3::SDL3
    SDL3_mixer::SDL3_mixer
    png_static
    freetype
    lua_static
    ZLIB::ZLIB
    Threads::Threads
    hilog_ndk.z
    m
    dl
)

#include <stdio.h>
#include <stdlib.h>

#if defined(_WIN32) || defined(_WIN64)
    #define PLATFORM_WIN 1
#endif

#if defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_IPHONE || TARGET_OS_SIMULATOR
        #define PLATFORM_IOS 1
    #elif TARGET_OS_MAC
        #define PLATFORM_MAC 1
    #endif
#endif

#if defined(__ANDROID__)
    #define PLATFORM_ANDROID 1
#elif defined(__linux__)
    #define PLATFORM_LINUX 1
#endif

#if defined(__NX__)
    #define PLATFORM_SWITCH 1
#endif

#if defined(__ORBIS__)
    #define PLATFORM_PS4 1
#endif

#if defined(__PROSPERO__)
    #define PLATFORM_PS5 1
#endif

#if defined(_GAMING_XBOX) || defined(_DURANGO)
    #define PLATFORM_XBOX 1
#endif

#if defined(PLATFORM_WIN)
#  include <windows.h>
#endif

#define FONTSTASH_IMPLEMENTATION
#define FONS_VERTEX_COUNT 			24000
#if defined(_MSC_VER)
#  pragma warning(disable : 4996) // strncpy use in fontstash.h
#endif
#if defined(__GNUC__) || defined(__clang__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wsign-conversion"
#  pragma GCC diagnostic ignored "-Wincompatible-pointer-types-discards-qualifiers"
#  pragma GCC diagnostic ignored "-Wincompatible-pointer-types"
#  pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../libs/fontstash/fontstash.h"
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif

#include "fmod.h"
#include "fmod_errors.h"
#include "fmod_studio.h"

#if !defined(WEIRD_BACKEND_SDL3)
#if defined(PLATFORM_WIN)
#  define SOKOL_D3D11
#elif defined(PLATFORM_MAC) || defined(PLATFORM_IOS)
#  define SOKOL_METAL
#endif

#define SOKOL_NO_ENTRY
#define SOKOL_IMPL

#if defined(PLATFORM_WIN)
#  define SOKOL_LOG(s) OutputDebugStringA(s)
#endif

/* this is only needed for the debug-inspection headers */
// #define SOKOL_TRACE_HOOKS
/* sokol 3D-API defines are provided by build options */
#include "sokol_app.h"
#include "sokol_log.h"
#include "sokol_gfx.h"
#include "sokol_time.h"
#include "sokol_audio.h"
#include "sokol_fetch.h"
#include "sokol_glue.h"
#include "sokol_gl.h"

#define SOKOL_FONTSTASH_IMPL
#include "../libs/sokol/util/sokol_fontstash.h"
#include "../libs/dcimgui/src-docking/cimgui.h"
#include "../libs/sokol/util/sokol_imgui.h"
#define SOKOL_GFX_IMGUI_IMPL
#include "sokol_gfx_imgui.h"
#else
#include "../libs/dcimgui/src-docking/cimgui.h"
#endif

#include "spine/spine.h"

#define DIR_IMPLEMENTATION
#ifdef PLATFORM_WIN
#  define DIR_WINDOWS
#else
#  define DIR_POSIX
#endif
#include "../libs/mgustavsson/dir.h"

#define STB_IMAGE_IMPLEMENTATION
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wunused-function"
#endif
#include "../libs/stb/stb_image.h"
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wunused-function"
#  pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
#include "../libs/stb/stb_image_write.h"
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif

#include "../libs/onig/src/oniguruma.h"

#ifdef PLATFORM_WIN
#  include "os_win.h"
#else
#  include "os_posix.h"
#endif
#include "core.h"
#include "backend.h"
#if defined(WEIRD_BACKEND_SDL3)
#include "backend_sdl3_font.h"
#include "backend_sdl3_window.h"
#else
#include "backend_sokol_font.h"
#include "backend_sokol_window.h"
#endif
#include "pool.h"
#include "arena.h"
#include "btea.h"
#include "state.h"
#if defined(WEIRD_BACKEND_SDL3)
#include "backend_sdl3_screenshot.h"
#else
#include "backend_sokol_screenshot.h"
#endif
static ng_value_t vm_call_root_closure_a(dink_func_closure_t *closure, uint8_t expect_return, const ng_value_t *args, int n);
static ng_value_t vm_call_root_func_a(ng_string_t name, uint8_t expect_return, const ng_value_t *args, int n);
static ng_value_t vm_call_table_func_a(ng_value_t table, ng_string_t name, const ng_value_t *args, int n);

#define vm_call_root_closure(closure, expect_return, ...)                         \
	vm_call_root_closure_a((closure), (expect_return), (ng_value_t[]){__VA_ARGS__}, \
						   (int)(sizeof((ng_value_t[]){__VA_ARGS__}) / sizeof(ng_value_t)))

#define vm_call_table_closure(table, closure, expect_return, ...)                           \
	vm_call_table_closure_a((table), (closure), (expect_return), (ng_value_t[]){__VA_ARGS__}, \
						   (int)(sizeof((ng_value_t[]){__VA_ARGS__}) / sizeof(ng_value_t)))

#define vm_call_root_func(name, ...)                         \
	vm_call_root_func_a((name), 1, (ng_value_t[]){__VA_ARGS__}, \
						(int)(sizeof((ng_value_t[]){__VA_ARGS__}) / sizeof(ng_value_t)))

#define vm_call_table_func(table, name, ...)                           \
	vm_call_table_func_a((table), (name), (ng_value_t[]){__VA_ARGS__}, \
						 (int)(sizeof((ng_value_t[]){__VA_ARGS__}) / sizeof(ng_value_t)))

#include "str.h"
#include "rnd.h"
#include "rect.h"
#define NG_DS_IMPLEMENTATION
#include "nghashmap.h"
#include "gc.h"
#include "ngobject.h"
#define STB_SPRINTF_IMPLEMENTATION
#ifndef MIN
#define MIN NG_MIN
#define NG_UNDEF_STB_MIN
#endif
#include "../libs/stb/stb_sprintf.h"
#ifdef NG_UNDEF_STB_MIN
#undef MIN
#undef NG_UNDEF_STB_MIN
#endif
#include "keyboard.h"
#if defined(WEIRD_BACKEND_SDL3)
#include "backend_sdl3_keyboard.h"
#else
#include "backend_sokol_keyboard.h"
#endif
#include "rwdict.h"
#include "prefs.h"
#include "keys.h"
#include "clipper_c.h"
#include "ngpath.h"
#include "ngpack.h"
#include "audio.h"
#include "achievements.h"
#include "motor.h"
#include "camera.h"
#include "color.h"
#include "courier_prime_ttf.h"
#include "font.h"
#include "stream.h"
#include "ngdink.h"
#include "yack.h"
#include "spritesheet.h"
#include "tsv.h"
#include "deform.h"
#include "stan.h"
#include "spine.h"
#include "anim.h"
#include "entity.h"
#include "vm.h"
#include "gfx.h"
#include "walkbox.h"
#include "room.h"
#include "button.h"
#include "scene.h"
#include "corelib.h"
#include "sayline.h"
#include "dialog.h"
#include "packwriter.h"
#include "savegame.h"
#include "gamelib.h"
#include "ngstdlib.h"
#include "roomlib.h"
#include "entitylib.h"
#include "soundlib.h"
#include "imagelib.h"
#include "vmlib.h"
#include "particle_sys.h"
#include "lexer.h"
#include "parser.h"
#include "compiler.h"
#include "settings.h"

#if defined(__GNUC__) || defined(__clang__)
#  pragma GCC diagnostic push
#  pragma clang diagnostic ignored "-Wincompatible-pointer-types"
#endif
#include "debug.h"
#if defined(__GNUC__) || defined(__clang__)
#  pragma GCC diagnostic pop
#endif

#include "app.h"
#if defined(WEIRD_BACKEND_SDL3)
#include "backend_sdl3_app.h"
#else
#include "backend_sokol_app.h"
#endif

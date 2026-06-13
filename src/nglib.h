#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FONTSTASH_IMPLEMENTATION
#if defined(_MSC_VER )
#pragma warning(disable:4996)   // strncpy use in fontstash.h
#endif
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wincompatible-pointer-types-discards-qualifiers"
#pragma GCC diagnostic ignored "-Wincompatible-pointer-types"
#endif
#include "../libs/fontstash/fontstash.h"

#include "core.h"
#include "arena.h"
#include "btea.h"
#include "keys.h"
#define STB_DS_IMPLEMENTATION
#define STBDS_NO_SHORT_NAMES
#include "stb_ds.h"
#include "motor.h"
#define CSTR_IMPLEMENTATION
#include "../libs/mgustavsson/cstr.h"
#define DIR_IMPLEMENTATION
#ifdef WIN32
#define DIR_WINDOWS
#else
#define DIR_POSIX
#endif
#include "../libs/mgustavsson/dir.h"

#define SOKOL_NO_ENTRY
#define SOKOL_IMPL
#if defined(_WIN32)
#define SOKOL_LOG(s) OutputDebugStringA(s)
#endif
/* this is only needed for the debug-inspection headers */
#define SOKOL_TRACE_HOOKS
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

#define STB_IMAGE_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include "../libs/stb/stb_image.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "spine/spine.h"
#define SOKOL_SPINE_IMPL
#include "../libs/sokol/util/sokol_spine.h"

#include "../libs/pico-match/picomatch.c"

#include "ngobject.h"
#include "color.h"
#include "str.h"
#include "ngpath.h"
#include "ngpack.h"
#include "font.h"
#include "ngdink.h"
#include "yack.h"
#include "yack_to_str.h"
#include "ktx.h"
#include "spritesheet.h"
#include "tsv.h"
#include "entity.h"
#include "vm.h"
#include "gfx.h"
#include "app.h"
#include "room.h"
#include "button.h"
#include "scene.h"
#include "corelib.h"
#include "rnd.h"
#include "gamelib.h"
#include "stdlib.h"
#include "roomlib.h"
#include "entitylib.h"
#include "soundlib.h"
#include "imagelib.h"
#include "vmlib.h"
#include "rwdict.h"
#include "debug.h"

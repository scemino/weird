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
#endif
#include "libs/fontstash/fontstash.h"

#include "core.h"
#include "arena.h"
#include "keys.c"
#include "keys.h"
#define STB_DS_IMPLEMENTATION
#define STBDS_NO_SHORT_NAMES
#include "stb_ds.h"
#include "ngobject.h"
#include "ngobject.c"
#define CSTR_IMPLEMENTATION
#include "cstr.h"
#define DIR_IMPLEMENTATION
#ifdef WIN32
#define DIR_WINDOWS
#else
#define DIR_POSIX
#endif
#include "dir.h"

#define SOKOL_NO_ENTRY
#include "sokol.c"
#define SOKOL_FONTSTASH_IMPL
#include "libs/sokol/util/sokol_fontstash.h"

#define STB_IMAGE_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include "libs/stb/stb_image.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "vec.h"
#include "vec.c"
#include "ngpath.h"
#include "ngpath.c"
#include "ngpack.h"
#include "ngpack.c"
#include "font.c"
#include "ngdink.h"
#include "ngdink.c"
#include "yack.h"
#include "yack.c"
#include "yack_to_str.h"
#include "yack_to_str.c"
#include "ktx.h"
#include "spritesheet.h"
#include "spritesheet.c"
#include "motor.h"
#include "motor.c"
#include "entity.h"
#include "room.h"
#include "gfx.h"
#include "scene.h"
#include "scene.c"
#include "vm.h"
#include "vm.c"
#include "entity.c"
#include "corelib.h"
#include "corelib.c"
#include "picomatch.h"
#include "libs/pico-match/picomatch.c"
#include "rnd.h"
#include "rnd.c"
#include "stdlib.h"
#include "gamelib.h"
#include "gamelib.c"
#include "stdlib.c"
#include "roomlib.h"
#include "roomlib.c"
#include "entitylib.h"
#include "entitylib.c"
#include "soundlib.h"
#include "soundlib.c"
#include "imagelib.h"
#include "imagelib.c"
#include "vmlib.h"
#include "vmlib.c"
#include "gfx.c"
#include "room.c"

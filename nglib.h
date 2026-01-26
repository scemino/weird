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
#include "libs/fontstash/fontstash.h"

#include "core.h"
#include "arena.h"
#include "keys.h"
#define STB_DS_IMPLEMENTATION
#define STBDS_NO_SHORT_NAMES
#include "stb_ds.h"
#include "motor.h"
#include "ngobject.h"
#define CSTR_IMPLEMENTATION
#include "libs/mgustavsson/cstr.h"
#define DIR_IMPLEMENTATION
#ifdef WIN32
#define DIR_WINDOWS
#else
#define DIR_POSIX
#endif
#include "libs/mgustavsson/dir.h"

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
#include "libs/sokol/util/sokol_fontstash.h"
#include "libs/dcimgui/src-docking/cimgui.h"
#include "libs/sokol/util/sokol_imgui.h"

#define STB_IMAGE_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include "libs/stb/stb_image.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "spine/spine.h"
#define SOKOL_SPINE_IMPL
#include "libs/sokol/util/sokol_spine.h"

#include "libs/pico-match/picomatch.c"

#include "str.h"
#include "ngpath.h"
#include "ngpack.h"
#include "font.h"
#include "ngdink.h"
#include "yack.h"
#include "yack_to_str.h"
#include "ktx.h"
#include "spritesheet.h"
#include "entity.h"
#include "vm.h"
#include "room.h"
#include "button.h"
#include "scene.h"
#include "corelib.h"
#include "rnd.h"
#include "tsv.h"
#include "gamelib.h"
#include "stdlib.h"
#include "roomlib.h"
#include "entitylib.h"
#include "soundlib.h"
#include "imagelib.h"
#include "vmlib.h"
#include "gfx.h"
#include "debug.h"

#include "libs/spine-c/spine-c/src/spine/VertexEffect.c"
#include "libs/spine-c/spine-c/src/spine/Animation.c"
#include "libs/spine-c/spine-c/src/spine/AnimationState.c"
#include "libs/spine-c/spine-c/src/spine/AnimationStateData.c"
#include "libs/spine-c/spine-c/src/spine/Array.c"
#include "libs/spine-c/spine-c/src/spine/Atlas.c"
#include "libs/spine-c/spine-c/src/spine/AtlasAttachmentLoader.c"
#include "libs/spine-c/spine-c/src/spine/Attachment.c"
#include "libs/spine-c/spine-c/src/spine/AttachmentLoader.c"
#include "libs/spine-c/spine-c/src/spine/Bone.c"
#include "libs/spine-c/spine-c/src/spine/BoneData.c"
#include "libs/spine-c/spine-c/src/spine/BoundingBoxAttachment.c"
#include "libs/spine-c/spine-c/src/spine/ClippingAttachment.c"
#include "libs/spine-c/spine-c/src/spine/Color.c"
#include "libs/spine-c/spine-c/src/spine/Event.c"
#include "libs/spine-c/spine-c/src/spine/EventData.c"
#include "libs/spine-c/spine-c/src/spine/extension.c"
#include "libs/spine-c/spine-c/src/spine/IkConstraint.c"
#include "libs/spine-c/spine-c/src/spine/IkConstraintData.c"
#include "libs/spine-c/spine-c/src/spine/Json.c"
#include "libs/spine-c/spine-c/src/spine/Json.h"
#include "libs/spine-c/spine-c/src/spine/MeshAttachment.c"
#include "libs/spine-c/spine-c/src/spine/PathAttachment.c"
#include "libs/spine-c/spine-c/src/spine/PathConstraint.c"
#include "libs/spine-c/spine-c/src/spine/PathConstraintData.c"
#include "libs/spine-c/spine-c/src/spine/PointAttachment.c"
#include "libs/spine-c/spine-c/src/spine/RegionAttachment.c"
#include "libs/spine-c/spine-c/src/spine/Skeleton.c"
#include "libs/spine-c/spine-c/src/spine/SkeletonBinary.c"
#include "libs/spine-c/spine-c/src/spine/SkeletonBounds.c"
#include "libs/spine-c/spine-c/src/spine/SkeletonClipping.c"
#include "libs/spine-c/spine-c/src/spine/SkeletonData.c"
#include "libs/spine-c/spine-c/src/spine/SkeletonJson.c"
#include "libs/spine-c/spine-c/src/spine/Skin.c"
#include "libs/spine-c/spine-c/src/spine/Slot.c"
#include "libs/spine-c/spine-c/src/spine/SlotData.c"
#include "libs/spine-c/spine-c/src/spine/TransformConstraint.c"
#include "libs/spine-c/spine-c/src/spine/TransformConstraintData.c"
#include "libs/spine-c/spine-c/src/spine/Triangulator.c"
#include "libs/spine-c/spine-c/src/spine/VertexAttachment.c"

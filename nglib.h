#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "arena.h"
#include "keys.c"
#include "keys.h"
#include "map.c"
#include "map.h"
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
#include "ngpath.h"
#include "ngpath.c"
#include "ngpack.h"
#include "ngpack.c"
#include "ngdink.h"
#include "ngdink.c"
#include "yack.h"
#include "yack.c"
#include "yack_to_str.h"
#include "yack_to_str.c"
#include "vm.h"
#include "vm.c"

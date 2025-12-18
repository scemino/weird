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

static void dump(ng_value_t *value) {
  switch (value->type) {
  case NGNull:
    printf("null");
    break;
  case NGInteger:
    printf("%d", value->value.integer);
    break;
  case NGString:
    printf("%.*s", value->value.string.size, value->value.string.data);
    break;
  case NGFloat:
    printf("%f", value->value.fvalue);
    break;
  case NGArray: {
    ng_array_t *arr = ng_arr(value);
    printf("[");
    for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
      ng_value_t *elem = ng_arr_v(arr, i);
      dump(elem);
      if (elem->type == NGDictionary || elem->type == NGArray) {
        printf("\n");
      }
      if (i < ng_arr_count(arr) - 1) {
        printf(", ");
      }
    }
    printf("]");
    break;
  }
  case NGDictionary: {
    ng_dictionary_t *dict = ng_dict(value);
    printf("{\n");
    ng_dict_iter_t iter = ng_dict_iter(dict);
    const char *key;
    while ((key = ng_dict_next(&iter))) {
      ng_value_t *val = ng_dict_get(dict, key);
      printf("  \"%s\": ", key);
      dump(val);
      printf(",\n");
    }
    printf("}");
    break;
  }
  default:
    printf("(unknown type)");
    break;
  }
}

static void ng_pack_list(ng_pack* pack) {
    map_iter_t iter = map_iter(pack->files);
    const char *key;
    while ((key = map_next(&pack->files, &iter))) {
        ng_pack_file_info* info = (ng_pack_file_info*)map_get(&pack->files,
        key); printf("%s -> (%u, %u)\n", key, info->offset, info->len);
    }
}

int main(int argc, char **argv) {
  arena_t *arena = arena_init(MB(6));

  if(argc < 2) {
      printf("Usage: %s <path to ggpack files>\n", argv[0]);
      return 1;
  }
  ng_packs *packs = ng_packs_init(arena, argv[1]);
//   ng_pack_data data = ng_packs_read(arena, packs, "Defines.dinky");
  // ng_pack_data data = ng_packs_read_yack(arena, packs, "BarPirates.yack");
  // if(data.size == 0) {
  //     printf("Failed to read BarPirates.yack from ggpack files in %s\n", argv[1]);
  //     return 1;
  // }
  // yack_t yack={0};
  // yack_parse(data, &yack);
  // const char* yack_content = yack_to_str(&yack);
  // printf("%s", yack_content);

  ng_pack_data data = ng_packs_read(arena, packs, "Weird.dink");
  dink_t* dink = dink_parse(arena, data);
  for(uint32_t i=0; i<dink->funcs.count; i++) {
    dink_func_t* func = &dink->funcs.data[i];
      printf("%s", cstr_format("%s: %s (%s)", func->script_name, func->name, func->uid));
      printf("%s", dink_func_tostr(i, dink));
  }

  return 0;
}

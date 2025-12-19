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

static void ng_pack_list(ng_pack* pack) {
    map_iter_t iter = map_iter(pack->files);
    const char *key;
    while ((key = map_next(&pack->files, &iter))) {
        ng_pack_file_info* info = (ng_pack_file_info*)map_get(&pack->files,
        key); printf("%s -> (%u, %u)\n", key, info->offset, info->len);
    }
}

dink_inst_t opcode(enum dink_opcode_t op, uint32_t operand1, uint32_t operand2) {
  return (dink_inst_t){op, operand1, operand2};
}

int main(int argc, char **argv) {
  // if(argc < 2) {
  //     printf("Usage: %s <path to ggpack files>\n", argv[0]);
  //     return 1;
  // }
  // ng_packs *packs = ng_packs_init(arena, argv[1]);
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

  // ng_pack_data data = ng_packs_read(arena, packs, "Weird.dink");
  // dink_t* dink = dink_parse(arena, data);
  // for(uint32_t i=0; i<dink->funcs.count; i++) {
  //   dink_func_t* func = &dink->funcs.data[i];
  //     printf("%s", cstr_format("%s: %s (%s)", func->script_name, func->name, func->uid));
  //     printf("%s", dink_func_tostr(i, dink));
  // }

  arena_t *arena = arena_init(MB(6));
  // declare strings
  dink_strings_t strings;
  strings.data[0] = (dink_string_t){(uint8_t*)"Running boot.dinky...", 20};
  strings.data[1] = (dink_string_t){(uint8_t*)"print", 5};
  strings.data[2] = (dink_string_t){(uint8_t*)"Hello ", 6};
  strings.data[3] = (dink_string_t){(uint8_t*)"world!", 6};
  strings.count = 4;
  line_infos_t line_infos = {0};
  // declares constants
  dink_consts_t consts;
  consts.count = 4;
  consts.data[0] = (dink_const_t){0x204, 0}; // Running boot.dinky...
  consts.data[1] = (dink_const_t){0x204, 1}; // print
  consts.data[2] = (dink_const_t){0x204, 2}; // Hello 
  consts.data[3] = (dink_const_t){0x204, 3}; // world!
  // declare opcodes
  dink_inst_t opcodes[] = {
    opcode(OP_PUSH_CONST, 0, 0), opcode(OP_PUSH_VAR, 1, 0), opcode(OP_CALL, 1, 0), 
    opcode(OP_PUSH_CONST, 3, 0), opcode(OP_PUSH_CONST, 2, 0), opcode(OP_PUSH_VAR, 1, 0), opcode(OP_CALL, 2, 0)};
  // and instructions
  dink_insts_t insts;
  memcpy(insts.data, opcodes, sizeof(opcodes));
  insts.count = sizeof(opcodes) / sizeof(opcodes[0]);
  // declare function
  dink_func_t func = (dink_func_t){"WTWJOQFQEYBKUFVB","main","Boot.dinky",0,0,0,0,consts.count,strings,line_infos,consts,insts};
  
  dink_vm_t vm={0};
  vm_run_function(arena, &vm, &func);
  
  return 0;
}

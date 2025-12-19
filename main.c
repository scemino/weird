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
  arena_t *arena = arena_init(MB(6));
  // declare strings
  dink_strings_t strings;
  strings.data[0] = (dink_string_t){(uint8_t*)"Running boot.dinky...", 20};
  strings.data[1] = (dink_string_t){(uint8_t*)"print", 5};
  strings.data[2] = (dink_string_t){(uint8_t*)"Hello ", 6};
  strings.data[3] = (dink_string_t){(uint8_t*)"world!", 6};
  strings.count = 4;
  line_infos_t line_infos;
  line_infos.count = 2;
  line_infos.data[0].from = 0;
  line_infos.data[0].to = 2;
  line_infos.data[0].line = 1;
  line_infos.data[1].from = 2;
  line_infos.data[1].to = 7;
  line_infos.data[1].line = 2;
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
  dink_func_t func = (dink_func_t){"WTWJOQFQEYBKUFVB","main","Boot.dinky",0,0,0,0,strings,line_infos,consts,insts};
  
  dink_vm_t vm={0};
  vm_run_function(arena, &vm, &func);
  
  return 0;
}

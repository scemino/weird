#include "nglib.h"

dink_inst_t opcode(enum dink_opcode_t op, uint32_t operand1, uint32_t operand2,
                   uint32_t operand3) {
  return (dink_inst_t){op, operand1, operand2, operand3};
}

dink_func_t *dink_get_func(dink_t *dink, const char *filename, const char *name,
                           const char *uid) {
  for (uint32_t i = 0; i < dink->funcs.count; i++) {
    if (!strcmp(dink->funcs.data[i].script_name, filename) &&
        (name == 0 || !strcmp(dink->funcs.data[i].name, name)) &&
        (uid == 0 || !strcmp(dink->funcs.data[i].uid, uid))) {
      return &dink->funcs.data[i];
    }
  }
  return 0;
}

static void ng_pack_list(ng_pack *pack) {
  map_iter_t iter = map_iter(pack->files);
  const char *key;
  while ((key = map_next(&pack->files, &iter))) {
    ng_pack_file_info *info = (ng_pack_file_info *)map_get(&pack->files, key);
    printf("'%s' -> (%u, %u)\n", key, info->offset, info->len);
  }
}

int main(int argc, char **argv) {
  arena_t *arena = arena_init(MB(6));
  if (argc == 2) {
    // execute $root$ function from LogoScreen.dinky
    ng_packs *packs = ng_packs_init(arena, argv[1]);
    ng_pack_data data = ng_packs_read(arena, packs, "Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    // for (size_t i = 0; i < packs->num_packs; i++) {
    //   ng_pack_list(&packs->packs[i]);
    // }

    // ng_value_t* wimpy_json = ng_packs_read_dict(arena, packs, "LogoScreen0-hd.json");
    // dump(wimpy_json);
    // dink_func_t *func = dink_get_func(dink, "LogoScreen.dinky", 0, "JTABEBMVKITXKIAT");
    dink_func_t *func = dink_get_func(dink, "LogoScreen.dinky", "show", 0);
    if (!func) {
      fprintf(stderr, "Function not found\n");
      return 1;
    }
    dink_func_t *func2 = dink_get_func(dink, "LogoScreen.dinky", 0, "JTABEBMVKITXKIAT");
    if (!func2) {
      fprintf(stderr, "Function not found\n");
      return 1;
    }
    dink_vm_t *vm = vm_init(arena);
    stdlib_init(vm);
    corelib_init(vm);
    gamelib_init(vm);
    vm_run_function(arena, vm, func);
    vm_run_function(arena, vm, func2);
    return 0;
  }

  // execute function from hardcoded opcodes

  // declare strings
  ng_pack_data strings;
  strings.data =
      "LogoScreen\0_music_pool\0monkeyisland\0cliff\02\0_no_save\01\0_no_"
      "jump\0show\0YBMNLVVLTDSITYQX\0enter\0DLBVSDONHHPLKWZX\0exit\0RJVQTZLRQMM"
      "EAKBH\0logoTerribleToybox\0logoLucasfilm\0logoDevolver\0logoFMOD\0_"
      "defineRoom\0";
  strings.size = 198;
  line_infos_t line_infos;
  line_infos.count = 0;
  // declares constants
  dink_consts_t consts;
  consts.count = 18;
  consts.data[0] = (dink_const_t){0x204, 0};    // LogoScreen
  consts.data[1] = (dink_const_t){0x204, 11};   // _music_pool
  consts.data[2] = (dink_const_t){0x204, 23};   // monkeyisland
  consts.data[3] = (dink_const_t){0x204, 36};   // cliff
  consts.data[4] = (dink_const_t){0x102, 2};    // 2
  consts.data[5] = (dink_const_t){0x204, 53};   // _no_save
  consts.data[6] = (dink_const_t){0x102, 1};    // 1
  consts.data[7] = (dink_const_t){0x204, 64};   // _no_jump
  consts.data[8] = (dink_const_t){0x204, 72};   // show
  consts.data[9] = (dink_const_t){0x204, 77};   // YBMNLVVLTDSITYQX
  consts.data[10] = (dink_const_t){0x204, 92};  // enter
  consts.data[11] = (dink_const_t){0x204, 98};  // DLBVSDONHHPLKWZX
  consts.data[12] = (dink_const_t){0x204, 114}; // exit
  consts.data[13] = (dink_const_t){0x204, 119}; // RJVQTZLRQMMEAKBH
  consts.data[14] = (dink_const_t){0x204, 150}; // logoLucasfilm
  consts.data[15] = (dink_const_t){0x204, 163}; // logoDevolver
  consts.data[16] = (dink_const_t){0x204, 176}; // logoFMOD
  consts.data[17] = (dink_const_t){0x204, 184}; // _defineRoom
  // declare opcodes
  dink_inst_t opcodes[] = {
      opcode(OP_PUSH_CONST, 0, 0, 0), opcode(OP_NEW_TABLE, 0, 0, 0),
      opcode(OP_DUP_TOP, 0, 0, 0),    opcode(OP_PUSH_CONST, 0, 0, 2),
      opcode(OP_PUSH_CONST, 0, 0, 3), opcode(OP_NEW_ARRAY, 0, 0, 4),
      opcode(OP_NEW_SLOT, 0, 0, 1),   opcode(OP_NEW_TABLE, 1, 0, 0),
      opcode(OP_PUSH_VAR, 0, 0, 17),  opcode(OP_CALL, 0, 0, 2),
      opcode(OP_RETURN, 0, 0, 0)};
  // and instructions
  dink_insts_t insts;
  memcpy(insts.data, opcodes, sizeof(opcodes));
  insts.count = sizeof(opcodes) / sizeof(opcodes[0]);
  // declare function
  dink_func_t func = (dink_func_t){"UZFSRDNZUXWEBLEQ",
                                   "$root$",
                                   "LogoScreen.dinky",
                                   0,
                                   0,
                                   1,
                                   0,
                                   strings,
                                   line_infos,
                                   consts,
                                   insts};

  dink_vm_t vm = {0};
  vm_run_function(arena, &vm, &func);

  return 0;
}

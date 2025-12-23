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
    // execute $root$ and show functions from LogoScreen.dinky
    ng_packs *packs = ng_packs_init(arena, argv[1]);
    ng_pack_data data = ng_packs_read(arena, packs, "Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    dink_func_t *roomhelpers_defineRoom = dink_get_func(dink, "RoomHelpers.dinky", "_defineRoom", 0);
    dink_func_t *logo_root = dink_get_func(dink, "LogoScreen.dinky", "$root$", 0);
    dink_func_t *logo_show = dink_get_func(dink, "LogoScreen.dinky", 0, "YBMNLVVLTDSITYQX");
    dink_func_t *logo_thread_lambda = dink_get_func(dink, "LogoScreen.dinky", 0, "JTABEBMVKITXKIAT");
    dink_func_t *logo_enter = dink_get_func(dink, "LogoScreen.dinky", 0, "DLBVSDONHHPLKWZX");
    dink_func_t *logo_exit = dink_get_func(dink, "LogoScreen.dinky", 0, "RJVQTZLRQMMEAKBH");
    if (!roomhelpers_defineRoom || !logo_root || !logo_show || !logo_thread_lambda || !logo_enter || !logo_exit) {
      fprintf(stderr, "Function not found\n");
      return 1;
    }
    ng_value_t *_r_master_room_list = ng_array(arena);
    dink_vm_t *vm = vm_init(arena);
    stdlib_init(vm);
    corelib_init(vm);
    roomlib_init(vm);
    gamelib_init(vm);
    vmlib_init(vm);
    ng_dict_set(arena, ng_dict(vm->root_table), "_defineRoom", ng_function(vm->arena, roomhelpers_defineRoom));
    ng_dict_set(arena, ng_dict(vm->root_table), "YBMNLVVLTDSITYQX", ng_function(vm->arena, logo_show));
    ng_dict_set(arena, ng_dict(vm->root_table), "DLBVSDONHHPLKWZX", ng_function(vm->arena, logo_enter));
    ng_dict_set(arena, ng_dict(vm->root_table), "RJVQTZLRQMMEAKBH", ng_function(vm->arena, logo_exit));
    ng_dict_set(arena, ng_dict(vm->root_table), "JTABEBMVKITXKIAT", ng_function(vm->arena, logo_thread_lambda));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_master_room_list", _r_master_room_list);
    vm_run_function(arena, vm, logo_root);
    vm_run_function(arena, vm, logo_show);
    return 0;
  }

  // execute function from hardcoded opcodes

  // declare strings
  ng_pack_data strings;
  strings.size = 0;
  line_infos_t line_infos;
  line_infos.count = 0;
  // declares constants
  dink_consts_t consts;
  consts.count = 18;
  consts.data[0] = NG_STR(arena, "LogoScreen");
  consts.data[1] = NG_STR(arena, "_music_pool");
  consts.data[2] = NG_STR(arena, "monkeyisland");
  consts.data[3] = NG_STR(arena, "cliff");
  consts.data[4] = ng_integer(arena, 2);
  consts.data[5] = NG_STR(arena, "_no_save");
  consts.data[6] = ng_integer(arena, 1);
  consts.data[7] = NG_STR(arena, "_no_jump");
  consts.data[8] = NG_STR(arena, "show");
  consts.data[9] = NG_STR(arena, "YBMNLVVLTDSITYQX");
  consts.data[10] = NG_STR(arena, "enter");
  consts.data[11] = NG_STR(arena, "DLBVSDONHHPLKWZX");
  consts.data[12] = NG_STR(arena, "exit");
  consts.data[13] = NG_STR(arena, "RJVQTZLRQMMEAKBH");
  consts.data[14] = NG_STR(arena, "logoTerribleToybox");
  consts.data[15] = NG_STR(arena, "logoLucasfilm");
  consts.data[16] = NG_STR(arena, "logoFMOD");
  consts.data[17] = NG_STR(arena, "_defineRoom");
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

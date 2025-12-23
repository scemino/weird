#include "nglib.h"

dink_inst_t opcode(enum dink_opcode_t op, uint32_t operand1, uint32_t operand2,
                   uint32_t operand3) {
  return (dink_inst_t){op, operand1, operand2, operand3};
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
    dink_func_t *logo_show = dink_get_func(dink, "LogoScreen.dinky", "show", 0);
    ng_value_t *_r_master_room_list = ng_array(arena);
    dink_vm_t *vm = vm_init(arena, dink);
    stdlib_init(vm);
    corelib_init(vm);
    roomlib_init(vm);
    gamelib_init(vm);
    vmlib_init(vm);
    ng_dict_set(arena, ng_dict(vm->root_table), "_defineRoom", ng_function(vm->arena, roomhelpers_defineRoom));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_master_room_list", _r_master_room_list);
    vm_run_function(arena, vm, logo_root);
    vm_run_function(arena, vm, logo_show);
    return 0;
  }
  fprintf(stderr, "Usage: %s <packfile>\n", argv[0]);

  return 1;
}

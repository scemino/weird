static int32_t cmdDefineRoom(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdDefineRoom
  ng_dictionary_t *room = ng_dict(_vm_get(vm, -1));
  NG_ASSERT(room && "Table used in defineRoom(room_table) is invalid.");
  ng_value_t *sheet = ng_dict_get(room, "_sheet");
  NG_ASSERT(sheet && "Room table missing valid '_sheet' value.");
  ng_room_read(vm->arena, vm->packs, ng_str(sheet));
  return 0;
}

static int32_t cmdEnterRoom(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdEnterRoom
  ng_dictionary_t *room = ng_dict(_vm_get(vm, -1));
  ng_dict_iter_t iter = ng_dict_iter(room);
  const char *key;
  while ((key = ng_dict_next(&iter))) {
    ng_value_t *val = ng_dict_get(room, key);
    printf("  \"%s\": ", key);
    dump(val);
    printf(",\n");
  }
  return 0;
}

void roomlib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "defineRoom", 1, cmdDefineRoom);
    vm_add_native_func(vm, "enterRoom", 0, cmdEnterRoom);
}
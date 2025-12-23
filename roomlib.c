static int32_t cmdDefineRoom(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *table = vm_get(vm, -1);
  ng_value_t *sheet = ng_dict_get(ng_dict(table), "_sheet");
  NG_ASSERT(sheet && "Room table missing valid '_sheet' value.");
  ng_room* room  = ng_room_read(vm->arena, vm->packs, ng_str(sheet));
  room->table = table;
  ng_id *room_id = ng_room_next_id();
  ng_dict_set(vm->arena, ng_dict(table), "_id", ng_integer(vm->arena, room_id->next_id));
  room_id->next_id++; 
  return 0;
}

static int32_t cmdEnterRoom(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdEnterRoom
  ng_room *room = vm_get_room(vm, -1);
  
  return 0;
}

void roomlib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "defineRoom", 1, cmdDefineRoom);
    vm_add_native_func(vm, "enterRoom", 0, cmdEnterRoom);
}
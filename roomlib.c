static int32_t cmdDefineRoom(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *table = vm_get(thread, -1);
  ng_value_t *sheet = ng_dict_get(ng_dict(table), "_sheet");
  NG_ASSERT(sheet && "Room table missing valid '_sheet' value.");
  ng_room* room  = ng_room_read(thread->vm->arena, ng_str(sheet));
  room->table = table;

  // set id
  ng_id *room_id = ng_room_next_id();
  ng_dict_set(thread->vm->arena, ng_dict(table), "_id", ng_integer(thread->vm->arena, room_id->next_id));
  room->id = room_id->next_id;
  room_id->next_id++;

  // set key
  ng_dict_set(thread->vm->arena, ng_dict(table), "_key", ng_string(thread->vm->arena, room->key.data, room->key.size));

  ng_room_create_objects(room);
  return 0;
}

static int32_t cmdEnterRoom(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdEnterRoom
  ng_room *room = vm_get_room(thread, -1);
  ng_room_enter(thread->vm->arena, room);
  return 0;
}

void roomlib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "defineRoom", 1, cmdDefineRoom);
    vm_add_native_func(vm, "enterRoom", 0, cmdEnterRoom);
}
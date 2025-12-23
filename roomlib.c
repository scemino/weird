static int32_t cmdEnterRoom(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdEnterRoom
  return 0;
}

void roomlib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "enterRoom", 0, cmdEnterRoom);
}
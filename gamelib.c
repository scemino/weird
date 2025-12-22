static int32_t cmdInCutscene(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdInCutscene
  vm_push(vm, ng_integer(vm->arena, 0));
  return 1;
}

static int32_t cmdInYack(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdInYack
  vm_push(vm, ng_integer(vm->arena, 0));
  return 1;
}

void gamelib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "inCutscene", 0, cmdInCutscene);
    vm_add_native_func(vm, "inYack", 0, cmdInYack);
}
static int32_t cmdInCutscene(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdInCutscene
  vm_push(thread, ng_integer(thread->vm->arena, 0));
  return 1;
}

static int32_t cmdInYack(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdInYack
  vm_push(thread, ng_integer(thread->vm->arena, 0));
  return 1;
}

void gamelib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "inCutscene", 0, cmdInCutscene);
    vm_add_native_func(vm, "inYack", 0, cmdInYack);
}
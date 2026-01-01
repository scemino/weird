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

static int32_t cmdGetLanguage(dink_thread_t *thread, uint32_t num_params) {
  // TODO:
  vm_push(thread, NG_STR(thread->vm->arena, "en"));
  return 1;
}

void gamelib_init() {
    vm_add_native_func("inCutscene", 0, 0, cmdInCutscene);
    vm_add_native_func("inYack", 0, 0, cmdInYack);
    vm_add_native_func("getLanguage", 0, 0, cmdGetLanguage);
}
static int32_t cmdDefineSound(dink_thread_t *thread, uint32_t num_params) {
// TODO: cmdDefineSound
  vm_push_null(thread);
  return 1;
}

static int32_t cmdPlaySound(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdPlaySound
  return 0;
}

void soundlib_init() {
    vm_add_native_func("defineSound", 1, 1, cmdDefineSound);
    vm_add_native_func("playSound", 1, 1, cmdPlaySound);
}
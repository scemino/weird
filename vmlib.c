static int32_t cmdStartThread(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdStartThread
  return 0;
}

void vmlib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "startthread", 0x63, cmdStartThread);
}
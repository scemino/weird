static int32_t cmdObjectAlpha(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *table = vm_get(thread, -1);
  ng_value_t *alpha = vm_get(thread, -2);
  return 0;
}

static int32_t cmdObjectAlphaFromTo(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *table = vm_get(thread, -1);
  ng_value_t *alpha = vm_get(thread, -2);
  return 0;
}

void entitylib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "objectAlpha", 2, cmdObjectAlpha);
    vm_add_native_func(vm, "objectAlphaFromTo", 2, cmdObjectAlphaFromTo);
}
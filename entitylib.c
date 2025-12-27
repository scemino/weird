static int32_t cmdObjectAlpha(dink_thread_t *thread, uint32_t num_params) {
  entity_t *entity = vm_get_entity(thread, 0);
  float alpha = ng_flt(vm_get(thread, 1));
  entity->color.a = alpha;
  return 0;
}

static int32_t cmdObjectAlphaFromTo(dink_thread_t *thread, uint32_t num_params) {
  entity_t *entity = vm_get_entity(thread, 0);
  // TODO: use method
  int method = ng_int(vm_get(thread, 1));
  float time = ng_flt(vm_get(thread, 2));
  float from = ng_flt(vm_get(thread, 3));
  float to = ng_flt(vm_get(thread, 4));
  ng_motor_alpha_from_to(&entity->alpha_motor, from, to, time);
  return 0;
}

void entitylib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "objectAlpha", 2, cmdObjectAlpha);
    vm_add_native_func(vm, "objectAlphaFromTo", 5, cmdObjectAlphaFromTo);
}
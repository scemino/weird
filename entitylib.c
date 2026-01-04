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

static int32_t cmdSayLine(dink_thread_t *thread, uint32_t num_params) {
  // TODO: say line
  return 0;
}

static int32_t cmdObjectState(dink_thread_t *thread, uint32_t num_params) {
  // TODO: object state
  return 0;
}

static int32_t cmdObjectTouchable(dink_thread_t *thread, uint32_t num_params) {
  // TODO: object touchable
  vm_push_null(thread);
  return 1;
}

static int32_t cmdObjectHidden(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdObjectHidden
  if(num_params == 1) {
    vm_push(thread, ng_integer(thread->vm->arena, 1));
    return 1;
  }
  return 0;
}

void entitylib_init() {
    vm_add_native_func("objectAlpha", 2, 2, cmdObjectAlpha);
    vm_add_native_func("objectAlphaFromTo", 5, 5, cmdObjectAlphaFromTo);
    vm_add_native_func("objectAlphaFromTo", 5, 5, cmdObjectAlphaFromTo);
    vm_add_native_func("objectState", 1, 3, cmdObjectState);
    vm_add_native_func("objectTouchable", 1, 2, cmdObjectTouchable);
    vm_add_native_func("objectHidden", 1, 2, cmdObjectHidden);
}
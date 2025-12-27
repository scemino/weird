static int32_t cmdStartThread(dink_thread_t *thread, uint32_t num_params) {
  dink_thread_t *new_thread = vm_new_thread(thread->vm);
  new_thread->vm = thread->vm;
  ng_value_t *v_func = vm_get(thread, 0);
  dink_func_t * func = ng_func(v_func);
  vm_run_function(thread->vm->arena, new_thread, func);
  return 0;
}

static int32_t cmdBreakTime(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *time = vm_get(thread, 0);
  thread->state = PAUSED;
  thread->break_time = ng_flt(time);
  return 0;
}

void vmlib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "startthread", 0x63, cmdStartThread);
    vm_add_native_func(vm, "breaktime", 1, cmdBreakTime);
}
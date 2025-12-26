static int32_t cmdIsString(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, -1);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGString)?1:0));
  return 1;
}

static int32_t cmdIsTable(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, -1);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGDictionary)?1:0));
  return 1;
}

static int32_t cmdIsArray(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, -1);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGArray)?1:0));
  return 1;
}

static int32_t cmdIsFunction(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, -1);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGFunction)?1:0));
  return 1;
}

static int32_t cmdGametime(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGametime
  vm_push(thread, ng_integer(thread->vm->arena, 0));
  return 1;
}

static int32_t cmdArrayAppend(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *v_arr = vm_get(thread, -2);
  ng_value_t *v = vm_get(thread, -1);
  ng_array_t *arr = ng_arr(v_arr);
  ng_arr_append(thread->vm->arena, arr, v);
  return 0;
}

void stdlib_init(dink_vm_t *vm) {
    vm_add_native_func(vm, "is_string", 1, cmdIsString);
    vm_add_native_func(vm, "is_table", 1, cmdIsTable);
    vm_add_native_func(vm, "is_array", 1, cmdIsArray);
    vm_add_native_func(vm, "is_function", 1, cmdIsFunction);
    vm_add_native_func(vm, "gametime", 0, cmdGametime);
    vm_add_native_func(vm, "arrayappend", 0, cmdArrayAppend);
}
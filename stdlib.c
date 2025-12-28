static int32_t cmdIsString(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGString)?1:0));
  return 1;
}

static int32_t cmdIsTable(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGDictionary)?1:0));
  return 1;
}

static int32_t cmdIsArray(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGArray)?1:0));
  return 1;
}

static int32_t cmdIsFunction(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  if(num_params==1) {
    vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGFunction)?1:0));
  } else if(num_params==2) {
    int num_params_to_test = ng_int(vm_get(thread, 1));
    vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGFunction && p->value.function->param_count == num_params_to_test)?1:0));
  } else {
    NG_ASSERT(0 && "Invalid number of parameters");
  }
  return 1;
}

static int32_t cmdGametime(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGametime
  vm_push(thread, ng_integer(thread->vm->arena, 0));
  return 1;
}

static int32_t cmdArrayAppend(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *v_arr = vm_get(thread, 0);
  ng_value_t *v = vm_get(thread, 1);
  ng_array_t *arr = ng_arr(v_arr);
  ng_arr_append(thread->vm->arena, arr, v);
  return 0;
}

void stdlib_init() {
    vm_add_native_func("is_string", 1, 1, cmdIsString);
    vm_add_native_func("is_table", 1, 1, cmdIsTable);
    vm_add_native_func("is_array", 1, 1, cmdIsArray);
    vm_add_native_func("is_function", 1, 2, cmdIsFunction);
    vm_add_native_func("gametime", 0, 0, cmdGametime);
    vm_add_native_func("arrayappend", 2, 2, cmdArrayAppend);
}
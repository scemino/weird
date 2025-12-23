static int32_t cmdIsString(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *p = _vm_get(vm, -1);
  vm_push(vm, ng_integer(vm->arena, (p->type == NGString)?1:0));
  return 1;
}

static int32_t cmdIsTable(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *p = _vm_get(vm, -1);
  vm_push(vm, ng_integer(vm->arena, (p->type == NGDictionary)?1:0));
  return 1;
}

static int32_t cmdIsArray(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *p = _vm_get(vm, -1);
  vm_push(vm, ng_integer(vm->arena, (p->type == NGArray)?1:0));
  return 1;
}

static int32_t cmdIsFunction(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *p = _vm_get(vm, -1);
  vm_push(vm, ng_integer(vm->arena, (p->type == NGFunction)?1:0));
  return 1;
}

static int32_t cmdGametime(dink_vm_t *vm, uint32_t num_params) {
  // TODO: cmdGametime
  vm_push(vm, ng_integer(vm->arena, 0));
  return 1;
}

static int32_t cmdArrayAppend(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *v_arr = _vm_get(vm, -2);
  ng_value_t *v = _vm_get(vm, -1);
  ng_array_t *arr = ng_arr(v_arr);
  ng_arr_append(vm->arena, arr, v);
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
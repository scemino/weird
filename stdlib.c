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

static int32_t cmdIsPoint(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  vm_push(thread, ng_integer(thread->vm->arena, (p->type == NGPoint)?1:0));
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

static int32_t cmdArray(dink_thread_t *thread, uint32_t num_params) {
  int size = ng_int(vm_get(thread, 0));
  ng_value_t *array = ng_array_with_size(thread->vm->arena, size);
  vm_push(thread, array);
  return 1;
}

static int32_t cmdArrayAppend(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *v_arr = vm_get(thread, 0);
  ng_value_t *v = vm_get(thread, 1);
  ng_array_t *arr = ng_arr(v_arr);
  ng_arr_append(thread->vm->arena, arr, v);
  return 0;
}

static int32_t cmdGetUserPref(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGetUserPref
  vm_push_null(thread);
  return 1;
}

static int32_t cmdSetUserPref(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSetUserPref
  return 0;
}

static int32_t cmdHasUserPref(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdHasUserPref
  vm_push_null(thread);
  return 1;
}

static int32_t cmdStrFind(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t s1 = ng_str(vm_get(thread, 0));
  ng_string_t s2 = ng_str(vm_get(thread, 1));
  if(s1.size == 0 || s2.size == 0) {
    vm_push_null(thread);
  } else {
    uint8_t* p = strstr(s1.data, s2.data);
    if(!p) {
      vm_push_null(thread);
    } else {
      vm_push(thread->vm->arena, ng_integer(thread->vm->arena, p - s1.data));
    }
  }
  return 1;
}

static int32_t cmdAsFloat(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t* v = vm_get(thread, 0);
  switch(v->type) {
    case NGFloat:
    vm_push(thread, v);
    break;
    case NGInteger:
    vm_push(thread, ng_float(thread->vm->arena, (float)ng_int(v)));
    break;
    default:
    vm_push_null(thread);
    break;
  }
  return 1;
}

static int32_t cmdAsInt(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t* v = vm_get(thread, 0);
  switch(v->type) {
    case NGFloat:
    vm_push(thread, v);
    break;
    case NGInteger:
    vm_push(thread, ng_float(thread->vm->arena, (float)ng_int(v)));
    break;
    case NGString:
    vm_push(thread, ng_float(thread->vm->arena, (float)strtof(ng_str(v).data, 0)));
    break;
    default:
    vm_push_null(thread);
    break;
  }
  return 1;
}

static int32_t cmdGetPrivatePref(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGetPrivatePref
  vm_push_null(thread);
  return 1;
}

static int32_t cmdRegexCompile(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t pattern = ng_str(vm_get(thread, 0));
  char* c_pattern = to_cstr(pattern);
  re_t re = re_compile(c_pattern);
  vm_push(thread, ng_pointer(thread->vm->arena, re));
  return 1;
}

static int32_t cmdRegexCapture(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t* a = vm_get(thread, 0);
  ng_string_t s = ng_str(vm_get(thread, 1));
  char* text = to_cstr(s);
  re_t re = ng_ptr(a);
  // TODO:
  vm_push_null(thread);
  return 1;
}

static int32_t cmdRegexFree(dink_thread_t *thread, uint32_t num_params) {
  re_t re = ng_ptr(vm_get(thread, 0));
  return 0;
}

void stdlib_init() {
    vm_add_native_func("is_string", 1, 1, cmdIsString);
    vm_add_native_func("is_table", 1, 1, cmdIsTable);
    vm_add_native_func("is_array", 1, 1, cmdIsArray);
    vm_add_native_func("is_point", 1, 1, cmdIsPoint);
    vm_add_native_func("is_function", 1, 2, cmdIsFunction);
    vm_add_native_func("gametime", 0, 0, cmdGametime);
    vm_add_native_func("array", 1, 2, cmdArray);
    vm_add_native_func("arrayappend", 2, 2, cmdArrayAppend);
    vm_add_native_func("getuserpref", 1, 2, cmdGetUserPref);
    vm_add_native_func("setuserpref", 2, 2, cmdSetUserPref);
    vm_add_native_func("hasuserpref", 1, 1, cmdHasUserPref);
    vm_add_native_func("strfind", 2, 2, cmdStrFind);
    vm_add_native_func("as_float", 1, 1, cmdAsFloat);
    vm_add_native_func("as_int", 1, 1, cmdAsInt);
    vm_add_native_func("getprivatepref", 1, 2, cmdGetPrivatePref);
    vm_add_native_func("regexcompile", 1, 1, cmdRegexCompile);
    vm_add_native_func("regexcapture", 2, 2, cmdRegexCapture);
    vm_add_native_func("regexfree", 1, 1, cmdRegexFree);
}
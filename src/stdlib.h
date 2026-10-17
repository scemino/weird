static void rwd_sync_prefs(void);
static ng_value_t _default_func = {0};

static int32_t cmdIsString(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  vm_push(thread, ng_integer((p.type == NGString)?1:0));
  return 1;
}

static int32_t cmdIsNumber(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  vm_push(thread, ng_integer((p.type == NGInteger || p.type == NGFloat)?1:0));
  return 1;
}

static int32_t cmdIsTable(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  vm_push(thread, ng_integer((p.type == NGDictionary)?1:0));
  return 1;
}

static int32_t cmdIsArray(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  vm_push(thread, ng_integer((p.type == NGArray)?1:0));
  return 1;
}

static int32_t cmdIsPoint(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  vm_push(thread, ng_integer((p.type == NGPoint)?1:0));
  return 1;
}

static int32_t cmdIsInt(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  vm_push(thread, ng_integer((p.type == NGInteger)?1:0));
  return 1;
}

static int32_t cmdIsFloat(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  vm_push(thread, ng_integer((p.type == NGFloat)?1:0));
  return 1;
}

static int32_t cmdIsFunction(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  if(num_params==1) {
    vm_push(thread, ng_integer((p.type == NGClosure)?1:0));
  } else if(num_params==2) {
    int num_params_to_test = ng_int(vm_get(thread, 1));
    vm_push(thread, ng_integer((p.type == NGClosure && p.value.function->func->param_count == num_params_to_test)?1:0));
  } else {
    NG_ASSERT(0 && "Invalid number of parameters");
  }
  return 1;
}

static int32_t cmdGametime(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, ng_float(state->game.game_time));
  return 1;
}

static int32_t cmdFrametime(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, ng_float(state->game.frame_time));
  return 1;
}

static int32_t cmdArrayAppend(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v_arr = vm_get(thread, 0);
  ng_value_t v = vm_get(thread, 1);
  if(v_arr.type != NGArray) {
    NG_ASSERT(0 && "First parameter must be an array");
  }
  ng_array_t *arr = ng_arr(v_arr);
  ng_arr_append(thread->vm->arena, arr, v);
  return 0;
}

static void swap_value(ng_value_t **a, ng_value_t **b) { ng_value_t* tmp = *a; *a = *b; *b = tmp; }

static int32_t cmdArrayShuffle(dink_thread_t *thread, uint32_t num_params) {
  ng_log( "cmdArrayshuffle called\n");
  ng_value_t v_arr = vm_get(thread, 0);
  ng_array_t *arr = ng_arr(v_arr);
  ng_value_t v_new_arr = ng_array_with_size(thread->vm->arena, ng_arr_count(arr), ng_null());
  ng_array_t *new_arr = ng_arr(v_new_arr);
  if (ng_arr_count(arr) > 1) {
		for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
			uint32_t j = rnd_random(ng_arr_count(arr) - 1);
			swap_value(&arr->data[j], &arr->data[i]);
      new_arr->data[i] = arr->data[i];
		}
	}
  vm_push(thread, v_new_arr);
  return 1;
}

static void arr_remove_at(ng_array_t *arr, uint32_t index) {
  if(index < ng_arr_count(arr)) {
    memmove(&arr->data[index], &arr->data[index + 1], (ng_arr_count(arr) - index - 1) * sizeof(ng_value_t ));
    arr->size--;
  }
}

static int32_t cmdArrayRemoveFirst(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v_arr = vm_get(thread, 0);
  ng_array_t *arr = ng_arr(v_arr);
  uint32_t count = ng_arr_count(arr);
  if(count==0) {
    vm_push_null(thread);
    return 1;
  }
  ng_value_t v = ng_arr_v(arr, 0);
  arr_remove_at(arr, 0);
  vm_push(thread, v);
  return 1;
}

static int32_t cmdArrayRemoveLast(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v_arr = vm_get(thread, 0);
  ng_array_t *arr = ng_arr(v_arr);
  uint32_t count = ng_arr_count(arr);
  if(count==0) {
    vm_push_null(thread);
    return 1;
  }
  ng_value_t v = ng_arr_v(arr, count - 1);
  arr_remove_at(arr, count - 1);
  vm_push(thread, v);
  return 1;
}

static int32_t cmdArrayRemoveIndex(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v_arr = vm_get(thread, 0);
  ng_array_t *arr = ng_arr(v_arr);
  uint32_t index = ng_int(vm_get(thread, 1));
  uint32_t count = ng_arr_count(arr);
  if(index < count) {
    ng_value_t v = ng_arr_v(arr, index);
    arr_remove_at(arr, index);
    vm_push(thread, v);
  }
  return 0;
}

static int32_t cmdArrayFindRemove(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v_arr = vm_get(thread, 0);
  ng_value_t v = vm_get(thread, 1);
  ng_array_t *arr = ng_arr(v_arr);
  uint32_t count = ng_arr_count(arr);
  for (uint32_t i = 0; i < count; i++) {
    if(ng_equals(ng_arr_v(arr, i), v)) {
      arr_remove_at(arr, i);
      vm_push(thread, ng_integer(1));
      return 1;
    }
  }
  vm_push(thread, ng_integer(0));
  return 1;
}

static int32_t cmdArrayFind(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v_arr = vm_get(thread, 0);
  ng_value_t v = vm_get(thread, 1);
  ng_array_t *arr = ng_arr(v_arr);
  uint32_t count = ng_arr_count(arr);
  for (uint32_t i = 0; i < count; i++) {
    if(ng_equals(ng_arr_v(arr, i), v)) {
      vm_push(thread, ng_integer(i));
      return 1;
    }
  }
  vm_push_null(thread);
  return 1;
}

static int32_t cmdArrayPrepend(dink_thread_t *thread, uint32_t num_params) {
  ng_array_t *arr = ng_arr(vm_get(thread, 0));
  ng_value_t v = vm_get(thread, 1);
  ng_arr_prepend(thread->vm->arena, arr, v);
  return 0;
}

static int ng_arr_sort_func(const void* v1, const void* v2) {
  const ng_value_t* a = (const ng_value_t*)v1;
  const ng_value_t* b = (const ng_value_t*)v2;
  return ng_lower(*a, *b);
}

static int ng_arr_rsort_func(const void* v1, const void* v2) {
  return ng_arr_sort_func(v2, v1);
}

static int ng_arr_sort_func_ex(const void* v1, const void* v2) {
  const ng_value_t* a = (const ng_value_t*)v1;
  const ng_value_t* b = (const ng_value_t*)v2;
  dink_thread_t* t = vm_new_thread();
  dink_func_closure_t* closure = ng_func(_default_func);
  closure->locals.data[0] = state->vm.vm->root_table;
  closure->locals.data[1] = *a;
  vm_push(t, *a);
  vm_call_closure(t, ng_null(), closure, 1, 1);
  ng_value_t a_field = _vm_pop(t);
  closure->locals.data[0] = state->vm.vm->root_table;
  closure->locals.data[1] = *b;
  t->state = THREAD_RUNNING;
  vm_push(t, *b);
  vm_call_closure(t, ng_null(), closure, 1, 1);
  ng_value_t b_field = _vm_pop(t);

  return ng_lower(a_field, b_field);
}

static int ng_arr_rsort_func_ex(const void* v1, const void* v2) {
  return ng_arr_sort_func_ex(v2, v1);
}

static int32_t cmdArraySort(dink_thread_t *thread, uint32_t num_params) {
  if(num_params==1) {
    ng_array_t *arr = ng_arr(vm_get(thread, 0));
    qsort(arr->data, arr->size, sizeof(ng_value_t), ng_arr_sort_func);
  } else {
    ng_array_t *arr = ng_arr(vm_get(thread, 0));
    ng_value_t func = vm_get(thread, 1);
    _default_func = func;
    qsort(arr->data, arr->size, sizeof(ng_value_t), ng_arr_sort_func_ex);
  }
  return 0;
}

static int32_t cmdArrayRSort(dink_thread_t *thread, uint32_t num_params) {
  if(num_params==1) {
    ng_array_t *arr = ng_arr(vm_get(thread, 0));
    qsort(arr->data, arr->size, sizeof(ng_value_t), ng_arr_rsort_func);
  } else {
    ng_array_t *arr = ng_arr(vm_get(thread, 0));
    ng_value_t func = vm_get(thread, 1);
    _default_func = func;
    qsort(arr->data, arr->size, sizeof(ng_value_t), ng_arr_sort_func_ex);
  }
  return 0;
}

static int32_t cmdArrayResize(dink_thread_t *thread, uint32_t num_params) {
  ng_log( "cmdArrayResize called\n");
  ng_value_t v_arr = vm_get(thread, 0);
  int size = ng_int(vm_get(thread, 1));
  ng_value_t v = num_params == 3 ? vm_get(thread, 2) : ng_null();
  ng_value_t v_new_arr = ng_arr_resize(thread->vm->arena, v_arr, size, v);
  vm_push(thread, v_new_arr);
  return 1;
}

static int32_t cmdGetUserPref(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  // ng_log("getuserpref(%.*s) -> ", (int)str.size, str.data);
  if(num_params == 2) {
    ng_value_t default_value = vm_get(thread, 1);
    ng_value_t* v = ng_dict_get_ref(ng_dict(state->default_prefs.data), str);
    if(v) {
      vm_push(thread, *v);
    } else {
      vm_push(thread, default_value);
    }
  } else {
    ng_value_t* v = ng_dict_get_ref(ng_dict(state->default_prefs.data), str);
    if(v) {
      vm_push(thread, *v);
    } else {
      vm_push_null(thread);
    }
  }
  return 1;
}

static int32_t cmdSetUserPref(dink_thread_t *thread, uint32_t num_params) {
  if(num_params == 2) {
    ng_string_t str = ng_str(vm_get(thread, 0));
    ng_value_t value = vm_get(thread, 1);
    ng_dict_set(thread->vm->arena, ng_dict(state->default_prefs.data), str, value);
  } else {
    NG_ASSERT(0 && "Expected key and value in setuserpref");
  }
  return 0;
}

static int32_t cmdHasUserPref(dink_thread_t *thread, uint32_t num_params) {
  if(num_params == 1) {
    ng_string_t str = ng_str(vm_get(thread, 0));
    ng_value_t* v = ng_dict_get_ref(ng_dict(state->default_prefs.data), str);
    vm_push(thread, ng_integer(v ? 1 : 0));
  } else {
    NG_ASSERT(0 && "Expected key in hasuserpref");
  }
  return 1;
}

static int32_t cmdStrFind(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v1 = vm_get(thread, 0);
  NG_ASSERT(v1.type == NGNull || v1.type == NGString);
  ng_string_t s1 = ng_str(v1);
  ng_string_t s2 = ng_str(vm_get(thread, 1));
  ng_log("strfind(\"%.*s\", \"%.*s\") => ", (int)s1.size, s1.data, (int)s2.size, s2.data);
  if(s1.size == 0 || s2.size == 0) {
    ng_log("null\n");
    vm_push_null(thread);
  } else {
    str_find_result_t result = str_find_str(s1, s2);
    if(!result.found) {
      ng_log("null\n");
      vm_push_null(thread);
    } else {
      ng_log("%ld\n", result.index);
      vm_push(thread, ng_integer(result.index));
    }
  }
  return 1;
}

static int32_t cmdAsFloat(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v = vm_get(thread, 0);
  switch(v.type) {
    case NGFloat:
    vm_push(thread, v);
    break;
    case NGInteger:
    vm_push(thread, ng_float(to_float(v)));
    break;
    default:
    vm_push_null(thread);
    break;
  }
  return 1;
}

static int32_t cmdAsInt(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v = vm_get(thread, 0);
  switch(v.type) {
    case NGFloat:
    vm_push(thread, ng_integer(to_int(v)));
    break;
    case NGInteger:
    vm_push(thread, v);
    break;
    case NGString: {
      str_parse_i32_result_t res = str_parse_i32(ng_str(v));
      if(res.success) {
        vm_push(thread, ng_integer(res.value));
      } else {
        vm_push_null(thread);
      }
      break;
    }
    default:
    vm_push_null(thread);
    break;
  }
  return 1;
}

static int32_t cmdAsString(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v = vm_get(thread, 0);
  switch(v.type) {
    case NGString:
    vm_push(thread, v);
    break;
    case NGInteger: {  
      char* tmp = cstr_format("%d", ng_int(v));
      uint8_t* data = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, strlen(tmp));
      memcpy(data, tmp, strlen(tmp));
      vm_push(thread, ng_string(thread->vm->arena, data, strlen(tmp)));
      break;
    }
    case NGFloat: {
      char* tmp_f = cstr_format("%f", ng_flt(v));
      uint8_t* data_f = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, strlen(tmp_f));
      memcpy(data_f, tmp_f, strlen(tmp_f));
      vm_push(thread, ng_string(thread->vm->arena, data_f, strlen(tmp_f)));
      break;
    }
    default:
      vm_push_null(thread);
    break;
  }
  return 1;
}

static int32_t cmdGetPrivatePref(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  // ng_log("getprivatepref(%.*s) -> ", (int)str.size, str.data);
  if(num_params == 2) {
    ng_value_t default_value = vm_get(thread, 1);
    ng_value_t* v = ng_dict_get_ref(ng_dict(state->private_prefs.data), str);
    if(v) {
      vm_push(thread, *v);
    } else {
      vm_push(thread, default_value);
    }
  } else {
    ng_value_t* v = ng_dict_get_ref(ng_dict(state->private_prefs.data), str);
    if(v) {
      vm_push(thread, *v);
    } else {
      vm_push_null(thread);
    }
  }
  return 1;
}

static int32_t cmdRegexCompile(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t pattern = ng_str(vm_get(thread, 0));
  char* c_pattern = to_cstr(pattern);
  const char* err = 0;
  uint32_t compiled_size = (uint32_t)pm_expsize(c_pattern, &err);
  pm_Regex* regex = malloc(compiled_size);  
  if (!pm_compile(regex, compiled_size, c_pattern)) {  
    NG_ASSERT(0 && "Failed to compile");
  }
  ng_log("ptr: 0x%p, pattern: %s\n", regex, c_pattern);
  vm_push(thread, ng_pointer(regex));
  return 1;
}

static int32_t cmdRegexCapture(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  ng_string_t s = ng_str(vm_get(thread, 1));
  pm_Regex* regex = ng_ptr(a);
  
  int num_groups = pm_getgroups(regex);
  pm_Group* capture_groups = malloc(sizeof(pm_Group) * num_groups);  
  NG_ASSERT(capture_groups);
  memset(capture_groups, 0, sizeof(pm_Group) * num_groups);  

  ng_value_t v_array = ng_array(thread->vm->arena);
  ng_array_t* arr = ng_arr(v_array);
  pm_match(regex, (char*)s.data, s.size, capture_groups, num_groups, 0);
  for (int i = 1; i < num_groups; i++) {  
    ng_string_t str = (ng_string_t){s.data + capture_groups[i].start, capture_groups[i].length};
    ng_arr_append(thread->vm->arena, arr, ng_string(thread->vm->arena, str.data, str.size));
  }
  free(capture_groups);
  
  vm_push(thread, v_array);
  return 1;
}

static int32_t cmdRandomSeed(dink_thread_t *thread, uint32_t num_params) {
  if(num_params == 0) {
    rnd_set_seed();
  } else if(num_params == 1) {
    rnd_set_seed1(ng_int(vm_get(thread, 0)));
  } else {
    NG_ASSERT(0 && "Invalid number of parameters for randomseed");
  }
  vm_push(thread, ng_integer(rnd_get_seed()));
  return 1;
}

static int32_t cmdRandom(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  ng_value_t b = vm_get(thread, 1);
  if(a.type == NGInteger && b.type == NGInteger) {
    int ia = ng_int(a);
    int ib = ng_int(b);
    int val = rnd_random_rng(NG_MIN(ia,ib), NG_MAX(ia,ib));
    // ng_log("rnd(%d,%d)=%d\n", i_min, i_max, val);
    vm_push(thread, ng_integer(val));
  } else if(a.type == NGFloat && b.type == NGFloat) {
    float fa = ng_flt(a);
    float fb = ng_flt(b);
    vm_push(thread, ng_float(rnd_random_rngf(NG_MIN(fa,fb), NG_MAX(fa,fb))));
  } else if((a.type|b.type) == (NGFloat|NGInteger)) {
    float fa = to_float(a);
    float fb = to_float(b);
    vm_push(thread, ng_float(rnd_random_rngf(NG_MIN(fa,fb), NG_MAX(fa,fb))));
  } else {
    NG_ASSERT(0 && "Invalid types for random");
  }
  return 1;
}

static int32_t cmdRandomFrom(dink_thread_t *thread, uint32_t num_params) {
  if(num_params==1) {
    ng_value_t v = vm_get(thread, 0);
    switch(v.type) {
      case NGArray: {
        ng_array_t* arr = ng_arr(v);
        uint32_t index = rnd_random(num_params-1);
        vm_push(thread, ng_arr_v(arr, index));
        return 1;
      }
      case NGDictionary: {
        ng_dictionary_t* table = ng_dict(v);
        uint32_t index = rnd_random(num_params-1);
        vm_push(thread, ng_dict_get_i(table, index));
        return 1;
      }
      default:
        NG_ASSERT(0 && "Invalid type for randomfrom");
        return 0;
    }
  } else {
    NG_ASSERT(num_params && "Invalid number of parameters for randomfrom");
    uint32_t index = rnd_random(num_params-1);
    vm_push(thread, vm_get(thread, index));
    return 1;
  }
}

static int32_t cmdStrStartsWith(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  ng_string_t prefix = ng_str(vm_get(thread, 1));
  if (str.size < prefix.size) {
    vm_push(thread, ng_integer(0));
    return 1;
  }
  if (memcmp(str.data, prefix.data, prefix.size) == 0) {
    vm_push(thread, ng_integer(1));
  } else {
    vm_push(thread, ng_integer(0));
  }
  return 1;
}

static int32_t cmdStrEndsWith(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  ng_string_t suffix = ng_str(vm_get(thread, 1));
  if (str.size < suffix.size) {
    vm_push(thread, ng_integer(0));
    return 1;
  }
  if (str_ends_with(str, suffix)) {
    vm_push(thread, ng_integer(1));
  } else {
    vm_push(thread, ng_integer(0));
  }
  return 1;
}

static int32_t cmdStrUpper(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  ng_value_t new_value;;
  new_value.type = NGString;
  new_value.value.string = ARENA_ALLOC(thread->vm->arena, ng_string_t);
  new_value.value.string->data = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, str.size);
  new_value.value.string->size = str.size;
  for (size_t i = 0; i < str.size; i++) {
    new_value.value.string->data[i] = toupper(str.data[i]);
  }
  vm_push(thread, new_value);
  return 1;
}

static int32_t cmdStrSlice(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  int start = ng_int(vm_get(thread, 1));
  if(num_params==2) {
    vm_push(thread, ng_string(thread->vm->arena, str.data + start, str.size - start));
  } else if(num_params==3) { 
    int end = ng_int(vm_get(thread, 2));
    vm_push(thread, ng_string(thread->vm->arena, str.data + start, end - start));
  }
  return 1;
}

static int32_t cmdClamp(dink_thread_t *thread, uint32_t num_params) {
  float a = to_float(vm_get(thread, 0));
  float b = to_float(vm_get(thread, 1));
  float c = to_float(vm_get(thread, 2));
  vm_push(thread, ng_float(NG_CLAMP(a,b,c)));
  return 1;
}

static int32_t cmdAbs(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  if(a.type == NGInteger) {
    vm_push(thread, ng_integer(abs(ng_int(a))));
  } else if(a.type == NGFloat) {
    vm_push(thread, ng_float(fabs(ng_flt(a))));
  } else {
    NG_ASSERT(0 && "Invalid type for abs");
  }
  return 1;
}

static int32_t cmdMin(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  ng_value_t b = vm_get(thread, 1);
  if(a.type == NGFloat || b.type == NGFloat) {
    vm_push(thread, ng_float(NG_MIN(to_float(a), to_float(b))));
  } else if(a.type == NGInteger && b.type == NGInteger) {
    vm_push(thread, ng_float(NG_MIN(ng_int(a), ng_int(b))));
  } else {
    NG_ASSERT(0 && "Invalid type for min");
  }
  return 1;
}

static int32_t cmdMax(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  ng_value_t b = vm_get(thread, 1);
  if(a.type == NGFloat || b.type == NGFloat) {
    vm_push(thread, ng_float(NG_MAX(to_float(a), to_float(b))));
  } else if(a.type == NGInteger && b.type == NGInteger) {
    vm_push(thread, ng_integer(NG_MAX(ng_int(a), ng_int(b))));
  } else {
    NG_ASSERT(0 && "Invalid type for max");
  }
  return 1;
}

static int32_t cmdLerp(dink_thread_t *thread, uint32_t num_params) {
  float a = to_float(vm_get(thread, 0));
  float b = to_float(vm_get(thread, 1));
  float c = to_float(vm_get(thread, 2));
  vm_push(thread, ng_float(lerp_float(a, b, c)));
  return 1;
}

static int32_t cmdSin(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  if(a.type == NGFloat) {
    vm_push(thread, ng_float(sinf(ng_flt(a)*M_PI/180.0f)));
  } else if(a.type == NGInteger) {
    vm_push(thread, ng_float(sinf(((float)ng_int(a))*M_PI/180.0f)));
  } else {
    NG_ASSERT(0 && "Invalid type for sin");
  }
  return 1;
}

static int32_t cmdCos(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  if(a.type == NGFloat) {
    vm_push(thread, ng_float(cosf(ng_flt(a)*M_PI/180.0f)));
  } else if(a.type == NGInteger) {
    vm_push(thread, ng_float(cosf(((float)ng_int(a))*M_PI/180.0f)));
  } else {
    NG_ASSERT(0 && "Invalid type for cos");
  }
  return 1;
}

static int32_t cmdPow(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t a = vm_get(thread, 0);
  ng_value_t b = vm_get(thread, 1);
  if(a.type == NGFloat) {
    vm_push(thread, ng_float(powf(ng_flt(a), ng_flt(b))));
  } else {
    NG_ASSERT(0 && "Invalid type for pow");
  }
  return 1;
}

static int32_t cmdFormat(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t fmt = ng_str(vm_get(thread, 0));
  uint8_t percent = 0;
  char buf[128];
  uint32_t size = 0;
  uint32_t arg = 1;
  for (size_t i = 0; i < fmt.size; i++) {
    uint8_t c = fmt.data[i];
    if(!percent && c == '%') {
      percent = 1;
    } else if (percent) {
      if(c == 's') {
        ng_value_t v = vm_get(thread, arg);
        if(v.type == NGString) {
          ng_string_t s = ng_str(v);
          strncpy(buf+size, (char*)s.data, s.size);
          size += s.size;
        }
      } else if(c == 'd') {
        int d = to_int(vm_get(thread, arg));
        int n = snprintf(buf+size, sizeof(buf)-size, "%d", d);
        size += n;
      } else if(c == 'f') {
        float f = to_float(vm_get(thread, arg));
        int n = snprintf(buf+size, sizeof(buf)-size, "%f", f);
        size += n;
      } else if(c == '%') {
        buf[size++] = '%';
      } else {
        NG_ASSERT(0 && "Invalid format specifier");
      }
      arg++;
      percent = 0;
    } else {
      buf[size++] = c;
    }
  }
  
  vm_push(thread, ng_string(thread->vm->arena, (uint8_t*)buf, size));
  return 1;
}

static int32_t cmdLoadTsv(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t filename = ng_str(vm_get(thread, 0));
  ng_pack_data text_data = ng_packs_read(filename);
  ng_value_t value = load_tsv(thread->vm->arena, text_data);
  vm_push(thread, value);
  return 1;
}

static int32_t cmdSystemTime(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t t = ng_integer((int)time(NULL));
  vm_push(thread, t);
  return 1;
}

static int32_t cmdStrTime(dink_thread_t *thread, uint32_t num_params) {
  const char* format = "%F";
  time_t t = time(0);
  if(num_params == 1) {
    ng_value_t v = vm_get(thread, 0);
    if(v.type == NGInteger) {
      t = ng_int(v);
    } else if(v. type == NGString) {
      format = to_cstr(ng_str(v));
    } else {
      NG_ASSERT(0 && "Invalid type for strtime");
    }
  } else if(num_params == 2) {
    ng_value_t v1 = vm_get(thread, 0);
    ng_value_t v2 = vm_get(thread, 1);
    t = ng_int(v2);
    format = to_cstr(ng_str(v1));
  } else {
    NG_ASSERT(0 && "Invalid number of parameters for strtime");
  }
  //size_t strftime (char* ptr, size_t maxsize, const char* format,                 const struct tm* timeptr );
  char buf[256];
  strftime(buf, sizeof(buf), format, localtime(&t));
  ng_value_t str = NG_STR(thread->vm->arena, buf);
  vm_push(thread, str);
  return 1;
}

static int32_t cmdAppendFile(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v1 = vm_get(thread, 0);
  ng_value_t v2 = vm_get(thread, 1);
  ng_log("cmdAppendFile: %.*s, %.*s\n", (int)ng_str(v1).size, ng_str(v1).data, (int)ng_str(v2).size, ng_str(v2).data);
  return 0;
}

static int32_t cmdArrayCount(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t array = vm_get(thread, 0);
  if(array.type == NGNull) {
    vm_push(thread, ng_integer(0));
  } else if(array.type == NGArray) {
    vm_push(thread, ng_integer(ng_arr_count(ng_arr(array))));
  } else {
    NG_ASSERT(0 && "Invalid type for arraycount");
  }
  return 1;
}

static int32_t cmdNormalize(dink_thread_t *thread, uint32_t num_params) {
  ng_point_t pnt = ng_pt(vm_get(thread, 0));
  float d = sqrt(pnt.x*pnt.x+pnt.y*pnt.y);
  ng_point_t pnt2 = (d > 0.0001f) ? (ng_point_t){pnt.x/d, pnt.y/d} : (ng_point_t){0.f, 0.f};
  vm_push(thread, ng_point(pnt2.x, pnt2.y));
  return 1;
}

static int32_t cmdLoadTsvArray(dink_thread_t *thread, uint32_t num_params) {
  ng_pack_data text_data = ng_packs_read(ng_str(vm_get(thread, 0)));
  vm_push(thread, load_tsv_array_array(thread->vm->arena, text_data));
  return 1;
}

static int32_t cmdLoadArray(dink_thread_t *thread, uint32_t num_params) {
  ng_pack_data text_data = ng_packs_read(ng_str(vm_get(thread, 0)));
  vm_push(thread, load_array(thread->vm->arena, text_data));
  return 1;
}

static int32_t cmdDistance(dink_thread_t *thread, uint32_t num_params) {
  if(num_params == 1) {
    ng_value_t v = vm_get(thread, 0);
    NG_ASSERT(v.type == NGPoint);
    ng_point_t pt = ng_pt(v);
    vm_push(thread, ng_float(sqrt(pt.x*pt.x + pt.y*pt.y)));
    return 1;
  } else if(num_params == 2) {
    // TODO: check this
    ng_value_t v1 = vm_get(thread, 0);
    ng_value_t v2 = vm_get(thread, 1);
    NG_ASSERT(v1.type == NGPoint);
    NG_ASSERT(v2.type == NGPoint);
    ng_point_t p1 = ng_pt(v1);
    ng_point_t p2 = ng_pt(v2);
    vm_push(thread, ng_float(distance(p1, p2)));
    return 1;
  } else {
    NG_ASSERT(0);
  }
  return 0;
}

static int32_t cmdSetprivatepref(dink_thread_t *thread, uint32_t num_params) {
  if(num_params == 2) {
    ng_string_t str = ng_str(vm_get(thread, 0));
    ng_value_t value = vm_get(thread, 1);
    ng_dict_set(thread->vm->arena, ng_dict(state->private_prefs.data), str, value);
  } else {
    NG_ASSERT(0 && "Expected key and value in setprivatepref");
  }
  return 0;
}

static int32_t cmdStrsplit(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  ng_string_t marker = ng_str(vm_get(thread, 1));
  ng_value_t arr = ng_array(thread->vm->arena);
  NG_ASSERT(marker.size == 1);
  str_find_result_t res;
  do {
    res = str_find(str, marker.data[0]);
    if(!res.found) break;
    ng_arr_append(thread->vm->arena, ng_arr(arr), ng_string(thread->vm->arena, str.data, res.index));
    str.data += res.index+1; 
    str.size -= (res.index+1);
  } while(1);
  ng_arr_append(thread->vm->arena, ng_arr(arr), ng_string(thread->vm->arena, str.data, str.size));
  vm_push(thread, arr);
  return 1;
}

static int32_t cmdHash(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t value = vm_get(thread, 0);
  vm_push(thread, ng_integer(ng_hash(value, 0)));
  return 1;
}

static int32_t cmdStrReplace(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  ng_string_t str2 = str;
  ng_string_t find = ng_str(vm_get(thread, 1));
  ng_string_t replace = ng_str(vm_get(thread, 2));
  int count = 0;
  do {
    str_find_result_t res = str_find_str(str, find);
    if(!res.found) break;
    str.data+=res.index+find.size;
    str.size-=res.index+find.size;
    count++;
  } while(1);

  int new_size = str2.size - count*find.size + count*replace.size;
  uint8_t* data = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, new_size);
  ng_string_t s = (ng_string_t){data, new_size};
  do {
    str_find_result_t res = str_find_str(str2, find);
    if(!res.found) break;
    memcpy(data, str2.data, res.index);
    str2.data+=res.index+find.size;
    str2.size-=res.index+find.size;
    data += res.index;
    memcpy(data, replace.data, replace.size);
    data += replace.size;
  } while(1);
  memcpy(data, str2.data, str2.size);
  vm_push(thread, ng_string(thread->vm->arena, s.data, s.size));
  return 1;
}

static int32_t cmdStrtrim(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t v = vm_get(thread, 0);
  if(v.type != NGString) {
    vm_push_null(thread);
    return 1;
  }
  ng_string_t str = ng_str(vm_get(thread, 0));
  ng_string_t left = ng_str(vm_get(thread, 1));
  ng_string_t right = ng_str(vm_get(thread, 2));
  str = str_trim(str, left, right);
  vm_push(thread, ng_string(thread->vm->arena, str.data, str.size));
  return 1;
}

static int32_t cmdStrLast(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  if(str.size == 0) {
    vm_push_null(thread);
    return 1;
  }
  vm_push(thread, ng_string(thread->vm->arena, &str.data[str.size-1], 1));
  return 1;
}

static int32_t cmdStrFill(dink_thread_t *thread, uint32_t num_params) {
  int fill_char = ng_int(vm_get(thread, 0));
  int size = ng_int(vm_get(thread, 1));
  ng_string_t s = str_fill(thread->vm->arena, fill_char, size);
  vm_push(thread, ng_string(thread->vm->arena, s.data, s.size));
  return 1;
}

static int32_t cmdStrHash(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t str = ng_str(vm_get(thread, 0));
  uint32_t hash = str_hash(str);
  vm_push(thread, ng_integer(hash));
  return 1;
}

static int32_t cmdSyncPrefs(dink_thread_t *thread, uint32_t num_params) {
  rwd_sync_prefs();
  return 0;
}

static int32_t cmdArrayAdd(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t array = vm_get(thread, 0);
  ng_value_t value = vm_get(thread, 1);

  if(array.type == NGArray) {
    int index = arr_find_value_index(array, value);
    if(index != -1) {
      vm_push(thread, ng_integer(0));
      return 1;
    }

    ng_arr_append(state->arena, ng_arr(array), value);
    vm_push(thread, ng_integer(1));
    return 1;
  }

  fprintf(stderr, "Adding to non-array.\n");
  vm_dump_callstack(thread);
  return THREAD_ERROR;
}

static int32_t cmdArrayInsertBefore(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t array = vm_get(thread, 0);
  ng_value_t index = vm_get(thread, 1);
  ng_value_t value = vm_get(thread, 2);

  if(array.type != NGArray) {
    fprintf(stderr, "Inserting into non-array.\n");
    vm_dump_callstack(thread);
    return THREAD_ERROR;
  }

  if(index.type != NGInteger) {
    fprintf(stderr, "Using non-int as an array index..\n");
    vm_dump_callstack(thread);
    return THREAD_ERROR;
  }

  int index_value = NG_CLAMP(ng_int(index), 0, ng_arr(array)->size-1);
  ng_arr_insert(state->arena, ng_arr(array), index_value, value);
  vm_push(thread, ng_integer(1));
  return 1;
}

static int32_t cmdArrayInsertAfter(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t array = vm_get(thread, 0);
  ng_value_t index = vm_get(thread, 1);
  ng_value_t value = vm_get(thread, 2);

  if(array.type != NGArray) {
    fprintf(stderr, "Inserting into non-array.\n");
    vm_dump_callstack(thread);
    return THREAD_ERROR;
  }

  if(index.type != NGInteger) {
    fprintf(stderr, "Using non-int as an array index..\n");
    vm_dump_callstack(thread);
    return THREAD_ERROR;
  }

  int index_value = NG_CLAMP(ng_int(index)+1, 0, ng_arr(array)->size-1);
  ng_arr_insert(state->arena, ng_arr(array), index_value, value);
  vm_push(thread, ng_integer(1));
  return 1;
}

static int32_t cmdArrayLast(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t array = vm_get(thread, 0);
  if(array.type != NGArray) {
    fprintf(stderr, "arraylast on non-array.\n");
    vm_dump_callstack(thread);
    return THREAD_ERROR;
  }

  uint32_t size = ng_arr(array)->size;
  if(size == 0) {
    vm_push_null(thread);
    return 1;
  }

  vm_push(thread, ng_arr(array)->data[size-1]);
  return 1;
}

static int32_t cmdStringFindi(dink_thread_t *thread, uint32_t num_params) {
    ng_string_t haystack = ng_str(vm_get(thread, 0));
    ng_string_t needle = ng_str(vm_get(thread, 1));

    if(!haystack.size) {
        vm_push_null(thread);
        return 1;
    }

    if(!needle.size) {
        vm_push_null(thread);
        return 1;
    }

    int32_t match_index = 0;
    while (haystack.data[match_index] != '\0') {
      int32_t needle_len = 0;

      while (needle.data[needle_len] != '\0') {
        char hay_char = toupper((char)haystack.data[match_index + needle_len]);
        char needle_char = toupper((char)needle.data[needle_len]);

        if (hay_char != needle_char) {
            break;
        }
        needle_len++;
      }

      if (needle_len == needle.size) {
        vm_push(thread, ng_integer(match_index));
        return 1;
      }

      match_index++;
  }
  
  vm_push_null(thread);
  return 1;
}

static int32_t cmdChr(dink_thread_t *thread, uint32_t num_params) {
  uint8_t chr = to_int(vm_get(thread, 0));
  vm_push(thread, ng_string(state->arena, &chr, 1));
  return 1;
}

static int32_t cmdRandomOdds(dink_thread_t *thread, int32_t num_params) {
  (void)(num_params);
  float p = to_float(vm_get(thread, 0));
  int result;

  if (p == 0.0f) {
      result = 0;
  } else if (p == 1.0f) {
      result = 1;
  } else {
      int32_t s1 = (int32_t)((uint32_t)state->rand_seed * 0x343fdu + 0x269ec3u);
      int32_t s2 = (int32_t)((uint32_t)s1 * 0x343fdu + 0x269ec3u);
      state->rand_seed = s2;

      int32_t r = (((s1 >> 16) & 0x7fff) << 16) + (s2 >> 16);
      float f = (float)r * 4.65661287e-10f;
      result = (p >= f);
  }

  vm_push(thread, ng_integer(result));
  return 1;
}

static void stdlib_init(void) {
    vm_add_native_func("abs", 1, 1, cmdAbs);
    vm_add_native_func("min", 2, 2, cmdMin);
    vm_add_native_func("max", 2, 2, cmdMax);
    vm_add_native_func("lerp", 3, 3, cmdLerp);
    vm_add_native_func("is_string", 1, 1, cmdIsString);
    vm_add_native_func("is_table", 1, 1, cmdIsTable);
    vm_add_native_func("is_array", 1, 1, cmdIsArray);
    vm_add_native_func("is_point", 1, 1, cmdIsPoint);
    vm_add_native_func("is_function", 1, 2, cmdIsFunction);
    vm_add_native_func("is_number", 1, 1, cmdIsNumber);
    vm_add_native_func("is_int", 1, 1, cmdIsInt);
    vm_add_native_func("is_float", 1, 1, cmdIsFloat);
    vm_add_native_func("gametime", 0, 0, cmdGametime);
    vm_add_native_func("frametime", 0, 0, cmdFrametime);
    vm_add_native_func("arrayappend", 2, 2, cmdArrayAppend);
    vm_add_native_func("arrayshuffle", 1, 1, cmdArrayShuffle);
    vm_add_native_func("arrayresize", 2, 3, cmdArrayResize);
    vm_add_native_func("arrayremovefirst", 1, 1, cmdArrayRemoveFirst);
    vm_add_native_func("arrayremovelast", 1, 1, cmdArrayRemoveLast);
    vm_add_native_func("arrayremoveindex", 2, 2, cmdArrayRemoveIndex);
    vm_add_native_func("arrayfindremove", 2, 2, cmdArrayFindRemove);
    vm_add_native_func("arrayfind", 2, 2, cmdArrayFind);
    vm_add_native_func("arrayprepend", 2, 2, cmdArrayPrepend);
    vm_add_native_func("arraysort", 1, 2, cmdArraySort);
    vm_add_native_func("arrayrsort", 1, 2, cmdArrayRSort);

    vm_add_native_func("getuserpref", 1, 2, cmdGetUserPref);
    vm_add_native_func("setuserpref", 2, 2, cmdSetUserPref);
    vm_add_native_func("hasuserpref", 1, 1, cmdHasUserPref);
    vm_add_native_func("strfind", 2, 2, cmdStrFind);
    vm_add_native_func("as_float", 1, 1, cmdAsFloat);
    vm_add_native_func("as_int", 1, 1, cmdAsInt);
    vm_add_native_func("as_string", 1, 1, cmdAsString);
    vm_add_native_func("getprivatepref", 1, 2, cmdGetPrivatePref);
    vm_add_native_func("regexcompile", 1, 1, cmdRegexCompile);
    vm_add_native_func("regexcapture", 2, 2, cmdRegexCapture);
    vm_add_native_func("random", 2, 2, cmdRandom);
    vm_add_native_func("randomfrom", 1, 0x63, cmdRandomFrom);
    vm_add_native_func("randomseed", 0, 1, cmdRandomSeed);
    vm_add_native_func("randomodds", 1, 1, cmdRandomOdds);
    vm_add_native_func("strstartswith", 2, 2, cmdStrStartsWith);
    vm_add_native_func("strendswith", 2, 2, cmdStrEndsWith);
    vm_add_native_func("strupper", 1, 1, cmdStrUpper);
    vm_add_native_func("strslice", 2, 3, cmdStrSlice);
    vm_add_native_func("clamp", 3, 3, cmdClamp);
    vm_add_native_func("sin", 1, 1, cmdSin);
    vm_add_native_func("cos", 1, 1, cmdCos);
    vm_add_native_func("pow", 2, 2, cmdPow);
    vm_add_native_func("format", 1, 0x63, cmdFormat);
    vm_add_native_func("systemtime", 0, 0, cmdSystemTime);
    vm_add_native_func("strtime", 0, 2, cmdStrTime);
    vm_add_native_func("appendfile", 2, 2, cmdAppendFile);
    vm_add_native_func("arraycount", 1, 1, cmdArrayCount);
    vm_add_native_func("normalize", 1, 1, cmdNormalize);
    vm_add_native_func("loadtsv", 1, 1, cmdLoadTsv);
    vm_add_native_func("loadtsvarray", 1, 1, cmdLoadTsvArray);
    vm_add_native_func("loadarray", 1, 1, cmdLoadArray);
    vm_add_native_func("distance", 1, 2, cmdDistance);
    vm_add_native_func("setprivatepref", 2, 2, cmdSetprivatepref);
    vm_add_native_func("strsplit", 2, 2, cmdStrsplit);
    vm_add_native_func("hash", 1, 1, cmdHash);
    vm_add_native_func("strreplace", 3, 3, cmdStrReplace);
    vm_add_native_func("strtrim", 3, 3, cmdStrtrim);
    vm_add_native_func("strlast", 1, 1, cmdStrLast);
    vm_add_native_func("strfill", 2, 2, cmdStrFill);
    vm_add_native_func("strhash", 1, 2, cmdStrHash);
    vm_add_native_func("syncprefs", 0, 0, cmdSyncPrefs);
    vm_add_native_func("arrayadd", 2, 2, cmdArrayAdd);
    vm_add_native_func("arrayinsertbefore", 3, 3, cmdArrayInsertBefore);
    vm_add_native_func("arraylast", 1, 1, cmdArrayLast);
    vm_add_native_func("strfindi", 2, 2, cmdStringFindi);
    vm_add_native_func("chr", 1, 1, cmdChr);
}

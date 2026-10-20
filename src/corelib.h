static int32_t cmdDump(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  dump(p, 0);
  ng_log("(");
  for (uint32_t i = 0; i < num_params; i++) {
    ng_value_t p = vm_get(thread, i+1);
    dump(p, 0);
    if (i < num_params - 1) {
      ng_log(", ");
    }
  }
  ng_log(")\n");
  return 0;
}

static int32_t cmdRootTable(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, thread->vm->root_table);
  return 1;
}

static int32_t cmdSizeof(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  int result;
  switch(p.type) {
    case NGArray:
      result = ng_arr(p)->size;
      break;
    case NGDictionary:
      result = 0;
      ng_string_t key;
      ng_dict_iter_t iter = ng_dict_iter(ng_dict(p));
      while(ng_dict_next(&iter, &key)) {
        result++;
      }
      break;
    case NGString:
      result = ng_str(p).size;
      break;
    default:
      result = 0;
      break;
  }
  vm_push(thread, ng_integer(result));
  return 1;
}

static int32_t cmdPoint(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t x = vm_get(thread, 0);
  ng_value_t y = vm_get(thread, 1);
  float fx = to_float(x);
  float fy = to_float(y);
  vm_push(thread, ng_point(fx, fy));
  return 1;
}

static int32_t cmdPointx(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  float x = ng_pt(p).x;
  vm_push(thread, ng_integer(x));
  return 1;
}

static int32_t cmdPointy(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t p = vm_get(thread, 0);
  float y = ng_pt(p).y;
  vm_push(thread, ng_integer(y));
  return 1;
}

static int32_t cmdPrint(dink_thread_t *thread, uint32_t num_params) {
  for (uint32_t i = 0; i < num_params; i++) {
    dumpf(stdout, vm_get(thread, i), 0);
  }
  ng_log("\n");
  return 0;
}

static int32_t cmdError(dink_thread_t *thread, uint32_t num_params) {
  printf("*** ERROR:\n");
  for (uint32_t i = 0; i < num_params; i++) {
    dump(vm_get(thread, i), 0);
  }
  vm_dump_callstack(thread);
  exit(-1);
  return 0;
}

static int32_t cmdSetDelegate(dink_thread_t *thread, uint32_t num_params) {
  ng_dictionary_t* table1 = ng_dict(vm_get(thread, 0));
  ng_value_t table2 = vm_get(thread, 1);
  table1->delegate_table = table2;
  return 0;
}

static int32_t cmdArray(dink_thread_t *thread, uint32_t num_params) {
  int size = num_params == 0 ? 0 : ng_int(vm_get(thread, 0));
  ng_value_t v = num_params == 2 ? vm_get(thread, 1) : ng_null();
  ng_value_t array = ng_array_with_size(thread->vm->arena, size, v);
  vm_push(thread, array);
  return 1;
}

static int32_t cmdDumpStack(dink_thread_t *thread, uint32_t num_params) {
  vm_dump_callstack(thread);
  return 0;
}

static void corelib_init(void) {
  vm_add_native_func("dumpvar", 1, 1, cmdDump);
  vm_add_native_func("roottable", 0, 0, cmdRootTable);
  vm_add_native_func("point", 2, 2, cmdPoint);
  vm_add_native_func("pointx", 1, 1, cmdPointx);
  vm_add_native_func("pointy", 1, 1, cmdPointy);
  vm_add_native_func("sizeof", 1, 1, cmdSizeof);
  vm_add_native_func("error", 1, 0x63, cmdError);
  vm_add_native_func("print", 1, 0x63, cmdPrint);
  vm_add_native_func("setdelegate", 2, 2, cmdSetDelegate);
  vm_add_native_func("array", 1, 2, cmdArray);
  vm_add_native_func("dumpstack", 0, 0, cmdDumpStack);
}

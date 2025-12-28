static int32_t cmdDump(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  dump(p);
  printf("(");
  for (size_t i = 0; i < num_params; i++) {
    p = vm_get(thread, i+1);
    dump(p);
    if (i < num_params - 1) {
      printf(", ");
    }
  }
  printf(")\n");
  return 0;
}

static int32_t cmdRootTable(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, thread->vm->root_table);
  return 1;
}

static int32_t cmdSizeof(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  int result;
  switch(p->type) {
    case NGArray:
      result = ng_arr(p)->size;
      break;
    case NGDictionary:
      // TODO:
      result = 0;
      break;
    case NGString:
      // TODO:
      result = ng_str(p).size;
      break;
    default:
      result = 0;
      break;
  }
  vm_push(thread, ng_integer(thread->vm->arena, result));
  return 1;
}

static int32_t cmdPoint(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *x = vm_get(thread, 0);
  ng_value_t *y = vm_get(thread, 1);
  vm_push(thread, ng_point(thread->vm->arena, ng_int(x), ng_int(y)));
  return 1;
}

static int32_t cmdPointx(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  vm_push(thread, ng_integer(thread->vm->arena, ng_pt(p).x));
  return 1;
}

static int32_t cmdPointy(dink_thread_t *thread, uint32_t num_params) {
  ng_value_t *p = vm_get(thread, 0);
  vm_push(thread, ng_integer(thread->vm->arena, ng_pt(p).y));
  return 1;
}

void corelib_init(dink_vm_t *vm) {
  vm_add_native_func(vm, "dumpvar", 1, cmdDump);
  vm_add_native_func(vm, "roottable", 0, cmdRootTable);
  vm_add_native_func(vm, "point", 2, cmdPoint);
  vm_add_native_func(vm, "pointx", 1, cmdPointx);
  vm_add_native_func(vm, "pointy", 1, cmdPointy);
  vm_add_native_func(vm, "sizeof", 1, cmdSizeof);
}
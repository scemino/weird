static int32_t cmdDump(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *p = _vm_get(vm, 0);
  dump(p);
  printf("(");
  for (size_t i = 0; i < num_params; i++) {
    p = _vm_get(vm, -i - 1);
    dump(p);
    if (i < num_params - 1) {
      printf(", ");
    }
  }
  printf(")\n");
  return 0;
}

static int32_t cmdRootTable(dink_vm_t *vm, uint32_t num_params) {
  vm_push(vm, vm->root_table);
  return 1;
}

static int32_t cmdSizeof(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *p = _vm_get(vm, -1);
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
  vm_push(vm, ng_integer(vm->arena, result));
  return 1;
}

static int32_t cmdPoint(dink_vm_t *vm, uint32_t num_params) {
  ng_value_t *x = _vm_get(vm, -1);
  ng_value_t *y = _vm_get(vm, -2);
  vm_push(vm, ng_point(vm->arena, ng_int(x), ng_int(y)));
  return 1;
}

void corelib_init(dink_vm_t *vm) {
  vm_add_native_func(vm, "dumpvar", 1, cmdDump);
  vm_add_native_func(vm, "roottable", 0, cmdRootTable);
  vm_add_native_func(vm, "point", 2, cmdPoint);
  vm_add_native_func(vm, "sizeof", 1, cmdSizeof);
}
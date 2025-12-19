static void dump(ng_value_t *value) {
  switch (value->type) {
  case NGNull:
    printf("null");
    break;
  case NGInteger:
    printf("%d", value->value.integer);
    break;
  case NGString:
    printf("%.*s", value->value.string.size, value->value.string.data);
    break;
  case NGFloat:
    printf("%f", value->value.fvalue);
    break;
  case NGArray: {
    ng_array_t *arr = ng_arr(value);
    printf("[");
    for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
      ng_value_t *elem = ng_arr_v(arr, i);
      dump(elem);
      if (elem->type == NGDictionary || elem->type == NGArray) {
        printf("\n");
      }
      if (i < ng_arr_count(arr) - 1) {
        printf(", ");
      }
    }
    printf("]");
    break;
  }
  case NGDictionary: {
    ng_dictionary_t *dict = ng_dict(value);
    printf("{\n");
    ng_dict_iter_t iter = ng_dict_iter(dict);
    const char *key;
    while ((key = ng_dict_next(&iter))) {
      ng_value_t *val = ng_dict_get(dict, key);
      printf("  \"%s\": ", key);
      dump(val);
      printf(",\n");
    }
    printf("}");
    break;
  }
  default:
    printf("(unknown type)");
    break;
  }
}

static void cmdPrint(dink_vm_t *vm, uint32_t num_params) {
  for (uint32_t i = 0; i < num_params; i++) {
    ng_value_t param1 = vm->stack.data[--vm->stack.count];
    dump(&param1);
  }
  printf("\n");
}

static void log(const char *format, ...) {
#if 0
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
#endif
}

void vm_run_function(arena_t *arena, dink_vm_t *vm, dink_func_t *func) {
  for (size_t i = 0; i < func->insts.count; i++) {
    dink_inst_t *inst = &func->insts.data[i];
    switch (inst->opcode) {
    case OP_PUSH_CONST: {
      log("OP_PUSH_CONST\n");
      dink_const_t *c = &func->consts.data[inst->param1];
      const char *str = (const char *)func->strings.data[c->value].data;
      vm->stack.data[vm->stack.count++] = *ng_string(arena, str, strlen(str));
      break;
    }
    case OP_PUSH_VAR: {
      log("OP_PUSH_VAR\n");
      dink_const_t *c = &func->consts.data[inst->param1];
      const char *str = (const char *)func->strings.data[c->value].data;
      vm->stack.data[vm->stack.count++] = *ng_string(arena, str, strlen(str));
      break;
    }
    case OP_CALL: {
      log("OP_CALL\n");
      ng_value_t func_name = vm->stack.data[--vm->stack.count];
      if (strcmp(func_name.value.string.data, "print") == 0) {
        cmdPrint(vm, inst->param1);
      }
      break;
    default:
      NG_ASSERT(0 && "opcode not implemented");
    }
    }
  }
}
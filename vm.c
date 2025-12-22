static void dump(ng_value_t *value) {
  switch (value->type) {
  case NGNull:
    printf("null");
    break;
  case NGInteger:
    printf("%d", value->value.integer);
    break;
  case NGString:
    printf("\"%.*s\"", value->value.string.size, value->value.string.data);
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

static ng_value_type _vm_get_type(dink_vm_t *vm, int32_t idx) {
  if (idx > 0) {
    NG_ASSERT(idx - 1 < vm->stack.count);
    return vm->stack.data[idx - 1]->type;
  } else {
    NG_ASSERT(vm->stack.count - idx >= 0);
    return vm->stack.data[vm->stack.count - idx]->type;
  }
}

static ng_value_t *_vm_get(dink_vm_t *vm, int32_t idx) {
  if (idx > 0) {
    NG_ASSERT(idx - 1 < vm->stack.count);
    return vm->stack.data[idx - 1];
  } else {
    NG_ASSERT((vm->stack.count + idx) >= 0);
    return vm->stack.data[vm->stack.count + idx];
  }
}

static void log(const char *format, ...) {
#if 0
  va_list args;
  va_start(args, format);
  vprintf(format, args);
  va_end(args);
#endif
}

static const char *_vm_get_str(dink_func_t *func, uint32_t offset) {
  NG_ASSERT(offset < func->strings.size && "Invalid string offset");
  return (const char *)func->strings.data + offset;
}

static ng_value_t *_vm_pop(dink_vm_t *vm) {
  NG_ASSERT(vm->stack.count > 0 && "Stack underflow");
  return vm->stack.data[--vm->stack.count];
}

void vm_push(dink_vm_t *vm, ng_value_t *value) {
  NG_ASSERT(vm->stack.count < MAX_STACK && "Stack overflow");
  vm->stack.data[vm->stack.count++] = value;
}

static dink_const_t *_vm_get_const(dink_func_t *func, uint32_t index) {
  NG_ASSERT((index < func->consts.count) && "Invalid index for const");
  return &func->consts.data[index];
}

static const char *opcode_names[] = {
    "OP_NOP",           "OP_PUSH_CONST",    "OP_PUSH_NULL",
    "OP_PUSH_LOCAL",    "OP_PUSH_UPVAR",    "OP_PUSH_GLOBAL",
    "OP_PUSH_FUNCTION", "OP_PUSH_VAR",      "OP_PUSH_GLOBALREF",
    "OP_PUSH_LOCALREF", "OP_PUSH_UPVARREF", "OP_PUSH_VARREF",
    "OP_PUSH_INDEXREF", "OP_DUP_TOP",       "OP_UNOT",
    "OP_UMINUS",        "OP_UONECOMP",      "OP_MATH",
    "OP_LAND",          "OP_LOR",           "OP_INDEX",
    "OP_ITERATE",       "OP_ITERATEKV",     "OP_CALL",
    "OP_FCALL",         "OP_CALLINDEXED",   "OP_CALL_NATIVE",
    "OP_FCALL_NATIVE",  "OP_POP",           "OP_STORE_LOCAL",
    "OP_STORE_UPVAR",   "OP_STORE_ROOT",    "OP_STORE_VAR",
    "OP_STORE_INDEXED", "OP_SET_LOCAL",     "OP_NULL_LOCAL",
    "OP_MATH_REF",      "OP_INC_REF",       "OP_DEC_REF",
    "OP_ADD_LOCAL",     "OP_JUMP",          "OP_JUMP_TRUE",
    "OP_JUMP_FALSE",    "OP_JUMP_TOPTRUE",  "OP_JUMP_TOPFALSE",
    "OP_TERNARY",       "OP_NEW_TABLE",     "OP_NEW_ARRAY",
    "OP_NEW_SLOT",      "OP_NEW_THIS_SLOT", "OP_DELETE_SLOT",
    "OP_RETURN",        "OP_CLONE",         "OP_BREAKPOINT",
    "OP_REMOVED",       "__OP_LAST__",      "_OP_LABEL_",
    "UNKNOWN",
};

dink_vm_t *vm_init(arena_t *arena) {
  dink_vm_t *vm = ARENA_ALLOC(arena, dink_vm_t);
  memset(vm, 0, sizeof(dink_vm_t));
  vm->arena = arena;
  vm->root_table = ng_dictionary(arena);
  vm->table = vm->root_table;
  return vm;
}

void vm_add_native_func(dink_vm_t* vm, const char* name, int32_t num_params, cmdNativeFunc func) {
  vm->nat_funcs.data[vm->nat_funcs.count++] = (dink_nat_func_t){func, ng_str(NG_STR(vm->arena, name)), num_params, num_params};
}

static int str_equals(ng_string_t a, ng_string_t b) {
  if (a.size != b.size) {
    return 0;
  }
  return memcmp(a.data, b.data, a.size) == 0;
}

static dink_nat_func_t *_vm_find_func(dink_vm_t* vm, ng_string_t name) {
  for (uint32_t j = 0; j < vm->nat_funcs.count; j++)
  {
    if(str_equals(vm->nat_funcs.data[j].name, name)) {
      return &vm->nat_funcs.data[j];
    }
  }
  return 0;
}

void vm_run_function(arena_t *arena, dink_vm_t *vm, dink_func_t *func) {
  printf("\nrun function: %s %s\n", func->name, func->script_name);
  for (size_t i = 0; i < func->insts.count; i++) {
    dink_inst_t *inst = &func->insts.data[i];
    log("op: %s\n", opcode_names[inst->opcode]);
    switch (inst->opcode) {
    case OP_PUSH_CONST: {
      dink_const_t *c = &func->consts.data[inst->param3];
      if (c->type == 0x204) {
        const char *str = _vm_get_str(func, c->value);
        vm_push(vm, ng_string(arena, str, strlen(str)));
      } else if (c->type == 0x102) {
        vm_push(vm, ng_integer(arena, c->value));
      } else if (c->type == 0x103) {
        vm_push(vm, ng_float(arena, c->fvalue));
      } else {
        NG_ASSERT(0 && "Unsupported constant type");
      }

      break;
    }
    case OP_PUSH_VAR: {
      dink_const_t *c = &func->consts.data[inst->param3];
      const char *str = _vm_get_str(func, c->value);
      vm_push(vm, ng_string(arena, str, strlen(str)));
      break;
    }
    case OP_PUSH_LOCAL: {
      dink_const_t *c = &vm->locals.data[inst->param3];
      if(c->type == 0x102) {
        vm_push(vm, ng_integer(arena, c->value));
      } else if(c->type == 0x103) {
        vm_push(vm, ng_float(arena, c->fvalue));
      } else {
        NG_ASSERT(0 && "Unsupported local variable type");
      }
      break;
    }
    case OP_CALL: {
      ng_value_t *func_name = _vm_pop(vm);
      // NG_ASSERT(0 && "Function not implemented");
      // cmdDumpFunc(vm, inst->param3);
      dink_nat_func_t* nat_func = _vm_find_func(vm, ng_str(func_name));
      if(!nat_func) {
        nat_func = _vm_find_func(vm, ng_str(NG_STR(arena, "dumpvar")));
      }
      if(nat_func) {
        nat_func->func(vm, inst->param3);
      }
      }
      break;
    case OP_FCALL: {
      ng_value_t *func_name = _vm_pop(vm);
      
        // NG_ASSERT(0 && "Function not implemented");
        // cmdDumpFunc(vm, inst->param3);
        dink_nat_func_t* nat_func = _vm_find_func(vm, ng_str(func_name));
        if(!nat_func) {
        nat_func = _vm_find_func(vm, ng_str(NG_STR(arena,"dumpvar")));
      }
      if(nat_func) {
        nat_func->func(vm, inst->param3);
      }
      // TODO: push result
      // vm_push(vm, ng_null(arena));
      break;
    }
    case OP_NEW_TABLE: {
      if (inst->param1 == 0) {
        ng_value_t *value = ng_dictionary(arena);
        vm->table = ng_dict(value);
        vm_push(vm, value);
      }
      break;
    }
    case OP_NEW_ARRAY: {
      ng_value_t *value = ng_array(arena);
      ng_array_t *arr = ng_arr(value);
      dink_const_t *c = _vm_get_const(func, inst->param3);
      NG_ASSERT(c->type == 0x102 && "Invalid type for array length");
      for (uint32_t i = 0; i < c->value; i++) {
        ng_arr_append(arena, arr, _vm_pop(vm));
      }
      vm_push(vm, value);
      break;
    }
    case OP_NEW_SLOT: {
      dink_const_t *c = _vm_get_const(func, inst->param3);
      NG_ASSERT(c->type == 0x204 && "Invalid type for slot key");
      const char *slot_key = _vm_get_str(func, c->value);
      ng_value_t *slot_value = _vm_pop(vm);
      ng_value_t *table_value = _vm_pop(vm);
      NG_ASSERT(table_value->type == NGDictionary && "Invalid type for table");
      ng_dictionary_t *table = ng_dict(table_value);
      ng_dict_set(arena, table, slot_key, slot_value);
      break;
    }
    case OP_NEW_THIS_SLOT: {
      ng_value_t *key = _vm_pop(vm);
      ng_value_t *value = _vm_pop(vm);
      ng_dictionary_t *table = ng_dict(vm->root_table);
      ng_dict_set(arena, table, key, value);
      break;
    }
    case OP_STORE_ROOT: {
      dink_const_t *c = _vm_get_const(func, inst->param3);
      NG_ASSERT(c->type == 0x204 && "Invalid type for slot key");
      const char *slot_key = _vm_get_str(func, c->value);
      ng_dictionary_t *table = ng_dict(vm->root_table);
      ng_dict_set(arena, table, slot_key, _vm_pop(vm));
      break;
    }
    case OP_STORE_LOCAL: {
      ng_value_t *value = _vm_pop(vm);
      if(value->type == NGInteger) {
        vm->locals.data[inst->param3].type = 0x102;
        vm->locals.data[inst->param3].value = value->value.integer;
      } else if(value->type == NGFloat) {
        vm->locals.data[inst->param3].type = 0x103;
        vm->locals.data[inst->param3].fvalue = value->value.fvalue;
      } else if(value->type == NGString) {
        vm->locals.data[inst->param3].type = 0x204;
        vm->locals.data[inst->param3].value = 0;
        for (uint32_t i = 0; i < func->consts.count; i++)
        {
          dink_const_t* c = &func->consts.data[i];
          if(c->type == 0x204 && !strcmp(_vm_get_str(func, c->value), value->value.string.data)) {
            vm->locals.data[inst->param3].value = i;
            break;
          }
        }
      } else {
        NG_ASSERT(0 && "Unsupported local variable type");
      }
      break;
    }
    case OP_SET_LOCAL: {
      vm->locals.data[inst->param2] = func->consts.data[inst->param3];
      break;
    }
    case OP_DUP_TOP: {
      vm_push(vm, _vm_get(vm, -1));
      break;
    }
    case OP_PUSH_NULL: {
      vm_push(vm, ng_null(arena));
      break;
    }
    case OP_PUSH_GLOBAL: {
      // TODO: OP_PUSH_GLOBAL
      vm_push(vm, ng_null(arena));
      break;
    }
    case OP_RETURN: {
      break;
    }
    case OP_POP: {
      _vm_pop(vm);
      break;
    }
    case OP_JUMP_TOPTRUE:
    case OP_JUMP_TOPFALSE:
    case OP_JUMP:
    case OP_JUMP_FALSE:
    case OP_JUMP_TRUE: {
      // TODO: OP_JUMP_TRUE
      break;
    }
    case OP_MATH: {
      switch (inst->param3) {
      case 0x38: { // ADD
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for ADD");
        vm_push(vm, ng_integer(arena, a->value.integer + b->value.integer));
        break;
      }
      case 0x39: { // SUB
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for SUB");
        vm_push(vm, ng_integer(arena, a->value.integer - b->value.integer));
        break;
      }
      case 0x3A: { // MUL
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        // NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
        //           "Invalid types for MUL");
        uint32_t type = (a->type | b->type);
        if(type == NGInteger) {
          vm_push(vm, ng_integer(arena, a->value.integer * b->value.integer));
        } else if((type == NGFloat) || (type == (NGInteger | NGFloat))) {
          float af = (a->type == NGFloat) ? a->value.fvalue : (float)a->value.integer;
          float bf = (b->type == NGFloat) ? b->value.fvalue : (float)b->value.integer;
          vm_push(vm, ng_float(arena, af * bf));
        } else {
          NG_ASSERT(0 && "Invalid types for MUL");
        }
        break;
      }
      case 0x3B: { // DIV
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for DIV");
        vm_push(vm, ng_integer(arena, a->value.integer / b->value.integer));
        break;
      }
      case 0x3C: { // <<
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for <<");
        vm_push(vm, ng_integer(arena, a->value.integer << b->value.integer));
        break;
      }
      case 0x3D: { // >>
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for >>");
        vm_push(vm, ng_integer(arena, a->value.integer >> b->value.integer));
        break;
      }
      case 0x3E: { // mod
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for mod");
        vm_push(vm, ng_integer(arena, a->value.integer % b->value.integer));
        break;
      }
      case 0x3F: { // compare
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        vm_push(vm, ng_integer(arena, ng_compare(a, b) ? 1 : 0));
        break;
      }
      case 0x40: { // ==
        ng_value_t *b = _vm_pop(vm);
        ng_value_t *a = _vm_pop(vm);
        vm_push(vm, ng_integer(arena, ng_equals(a, b) ? 1 : 0));
        break;
      }
      default:
        NG_ASSERT(0 && "Math operation not implemented");
      }
      break;
    }
    case OP_PUSH_FUNCTION: {
      // TODO: OP_PUSH_FUNCTION
      dink_const_t *c = _vm_get_const(func, inst->param3);
      const char *slot_key = _vm_get_str(func, c->value);
      vm_push(vm, ng_string(arena, slot_key, strlen(slot_key)));
      break;
    }
    case OP_TERNARY: {
      dink_const_t *c1 = _vm_get_const(func, inst->param3);
      dink_const_t *c2 = _vm_get_const(func, inst->param2);
      NG_ASSERT(c1->type == 0x204 && c2->type == 0x204);
      ng_value_t *cond = _vm_pop(vm);
      const char* str = _vm_get_str(func, ng_equals(cond, ng_integer(arena, 1)) ? c1->value : c2->value);
      vm_push(vm, ng_string(arena, str, strlen(str)));
      break;
    }
    default:
      NG_ASSERT(0 && "opcode not implemented");
    }
    }
  }
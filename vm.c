static struct {
  dink_vm_t* vm;
} state_vm;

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
  case NGFunction:
    printf("(function)");
    break;
  default:
    printf("(unknown type)");
    break;
  }
}

static ng_value_type _vm_get_type(dink_thread_t *thread, int32_t idx) {
  if (idx > 0) {
    NG_ASSERT(idx - 1 < thread->stack.count);
    return thread->stack.data[idx - 1]->type;
  } else {
    NG_ASSERT(thread->stack.count - idx >= 0);
    return thread->stack.data[thread->stack.count - idx]->type;
  }
}

ng_value_t *vm_get(dink_thread_t *thread, int32_t idx) {
  NG_ASSERT(((int)(thread->stack.count) + idx) >= 0);
  return thread->stack.data[thread->stack.count + idx];
}

ng_room *vm_get_room(dink_thread_t *thread, int32_t idx) {
  ng_dictionary_t* table = ng_dict(vm_get(thread, idx));
  uint32_t id = ng_dict_int(table, "_id");
  return ng_room_from_id(id);
}

entity_t *vm_get_entity(dink_thread_t *thread, int32_t idx) {
  ng_dictionary_t* table = ng_dict(vm_get(thread, idx));
  uint32_t id = ng_dict_int(table, "_id");
  return ntt_from_id(id);
}

static void ng_log(const char *format, ...) {
#if 1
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

static ng_value_t *_vm_pop(dink_thread_t *thread) {
  NG_ASSERT(thread->stack.count > 0 && "Stack underflow");
  return thread->stack.data[--thread->stack.count];
}

static void _vm_pop_n(dink_thread_t *thread, int32_t count) {
  for (int32_t i = 0; i < count; i++) {
    _vm_pop(thread);
  }
}

void vm_push(dink_thread_t *thread, ng_value_t *value) {
  NG_ASSERT(thread->stack.count < MAX_STACK && "Stack overflow");
  NG_ASSERT(value && "Value must not be NULL");
  thread->stack.data[thread->stack.count++] = value;
}

void vm_push_null(dink_thread_t *thread) {
  NG_ASSERT(thread->stack.count < MAX_STACK && "Stack overflow");
  thread->stack.data[thread->stack.count++] = ng_null(state_vm.vm->arena);
}

static ng_value_t *_vm_get_const(dink_func_t *func, uint32_t index) {
  NG_ASSERT((index < func->consts.count) && "Invalid index for const");
  return func->consts.data[index];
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

dink_vm_t *vm_init(arena_t *arena, dink_t* dink) {
  dink_vm_t *vm = ARENA_ALLOC(arena, dink_vm_t);
  memset(vm, 0, sizeof(dink_vm_t));
  vm->arena = arena;
  vm->root_table = ng_dictionary(arena);
  vm->table = vm->root_table;
  vm->dink = dink;
  state_vm.vm = vm;
  return vm;
}

void vm_add_native_func(const char* name, int32_t min_params, int32_t max_params, cmdNativeFunc func) {
  state_vm.vm->nat_funcs.data[state_vm.vm->nat_funcs.count++] = (dink_nat_func_t){func, ng_str(NG_STR(state_vm.vm->arena, name)), min_params, max_params};
}

static int str_equals(ng_string_t a, ng_string_t b) {
  if (a.size != b.size) {
    return 0;
  }
  return memcmp(a.data, b.data, a.size) == 0;
}

static dink_nat_func_t *_vm_find_func(ng_string_t name) {
  for (uint32_t j = 0; j < state_vm.vm->nat_funcs.count; j++)
  {
    if(str_equals(state_vm.vm->nat_funcs.data[j].name, name)) {
      return &state_vm.vm->nat_funcs.data[j];
    }
  }
  return 0;
}

static dink_func_t *_vm_find_table_func(const char* name) {
  ng_value_t *value = ng_dict_get(ng_dict(state_vm.vm->root_table), name);
  return ng_func(value);
}

static int _vm_get_jump_amount(dink_inst_t *inst) {
  return (int)((inst->param1 & 0xFFFF) - 0x7FFF);
}

static dink_func_t *dink_get_func(dink_t *dink, const char *filename, const char *name,
                           const char *uid) {
  for (uint32_t i = 0; i < dink->funcs.count; i++) {
    if (!strcmp(dink->funcs.data[i].script_name, filename) &&
        (name == 0 || !strcmp(dink->funcs.data[i].name, name)) &&
        (uid == 0 || !strcmp(dink->funcs.data[i].uid, uid))) {
      return &dink->funcs.data[i];
    }
  }
  return 0;
}

ng_value_t * vm_get_var(dink_thread_t *thread, const char* slot_key) {
  ng_value_t *var_value = ng_dict_get(ng_dict(thread->vm->root_table), slot_key);
  if(var_value) return var_value;
  for (size_t i = 0; i < thread->vm->tables.count; i++) {
    ng_value_t* table = thread->vm->tables.data[i];
    var_value = ng_dict_get(ng_dict(table), slot_key);
    if(var_value) return var_value;
  }
  return 0;
}

void call_func(dink_thread_t *thread, dink_func_t *func, uint32_t num_params, uint32_t expect_return) {
  uint32_t old_pc = thread->pc;
  thread->call_stack.data[thread->call_stack.count++] = thread->func;
  thread->func = func;
  func->expect_return = expect_return;
  uint32_t stack_count = thread->stack.count;
  thread->locals.count = func->local_count;
  thread->locals.data[0] = ng_function(state_vm.vm->arena, func);
  for(uint32_t i = 0; i<num_params; i++) {
    thread->locals.data[num_params - i] = _vm_pop(thread);
  }
  uint32_t num_default_params = func->param_count - num_params;
  NG_ASSERT(num_default_params <= func->param_defaults.count);
  if(num_default_params > 0) {
    for (uint32_t i = 0; i < num_default_params; i++) {
      thread->locals.data[num_default_params - i] = ng_integer(state_vm.vm->arena, func->param_defaults.data[i]);
    }
  }
  thread->pc = 0;
  vm_run_function(state_vm.vm->arena, thread, func);
  thread->func = thread->call_stack.data[--thread->call_stack.count];
  if(thread->func) {
    thread->state = RUNNING;
    thread->pc = old_pc;
    printf("Back to function %s\n", thread->func->name);
  } else {
    thread->state = DEAD;
  }
}

void vm_run_function(arena_t *arena, dink_thread_t *thread, dink_func_t *func) {
  thread->func = func;
  printf("\nrun function: %s %s\n", func->name, func->script_name);
  while (thread->state == RUNNING && thread->pc < func->insts.count) {
    NG_ASSERT(thread->pc >= 0 && thread->pc < func->insts.count);
    dink_inst_t *inst = &func->insts.data[thread->pc];
    ng_log("op: %s\n", opcode_names[inst->opcode]);
    switch (inst->opcode) {
    case OP_PUSH_CONST: {
      ng_value_t *v = func->consts.data[inst->param3];
      vm_push(thread, v);
      break;
    }
    case OP_PUSH_VAR: {
      ng_value_t *var_name = func->consts.data[inst->param3];
      ng_string_t slot_str_key = ng_str(var_name);
      char* slot_key = ARENA_ALLOC_ARRAY(arena, char, slot_str_key.size + 1);
      memcpy(slot_key, slot_str_key.data, slot_str_key.size);
      slot_key[slot_str_key.size] = '\0';
      ng_value_t *var_value = vm_get_var(thread, slot_key);
      if(var_value) {
        vm_push(thread, var_value);
      } else {
        dink_func_t * table_func = _vm_find_table_func(slot_key);
        if(table_func) {
          vm_push(thread, ng_function(arena, table_func));
        } else {
          ng_string_t str_var_name = ng_str(var_name);
          dink_nat_func_t *nat_func = _vm_find_func(str_var_name);
          if(nat_func) {
            vm_push(thread, ng_nat_function(arena, nat_func));
          } else {
            printf("Variable not found: %s\n", slot_key);
            dump(thread->vm->table);
            NG_ASSERT(0 && "Variable not found");
          }
        }
      }
      break;
    }
    case OP_PUSH_LOCAL: {
      ng_value_t *local = thread->locals.data[inst->param3];
      vm_push(thread, local);
      break;
    }
    case OP_FCALL:
    case OP_CALL: {
      ng_value_t *v_func = _vm_pop(thread);
      dink_func_t * table_func = ng_func(v_func);
      if(table_func) {
        call_func(thread, table_func, inst->param3, (inst->opcode == OP_FCALL ? 1 : 0));
      } else {
        dink_nat_func_t* nat_func = ng_nat_func(v_func);
        if(!nat_func) {
          nat_func = _vm_find_func(ng_str(NG_STR(arena, "dumpvar")));
        }
        if(nat_func) {
          NG_ASSERT(nat_func->max_params==0x63 || inst->param3 == nat_func->max_params);
          _vm_pop_n(thread, inst->param3);
          nat_func->func(thread, inst->param3);
        }
      }
      break;
    }
    case OP_NEW_TABLE: {
      if (inst->param3 == 0) {
        ng_value_t *value = ng_dictionary(arena);
        thread->vm->tables.data[thread->vm->tables.count++] = value;
        thread->vm->table = value;
        vm_push(thread, value);
      } else {
        thread->vm->table = thread->vm->tables.data[--thread->vm->tables.count];
      }
      break;
    }
    case OP_NEW_ARRAY: {
      ng_value_t *value = ng_array(arena);
      ng_array_t *arr = ng_arr(value);
      ng_value_t *v = _vm_get_const(func, inst->param3);
      NG_ASSERT(v->type == NGInteger && "Invalid type for array length");
      for (uint32_t i = 0; i < ng_int(v); i++) {
        ng_arr_append(arena, arr, _vm_pop(thread));
      }
      vm_push(thread, value);
      break;
    }
    case OP_NEW_SLOT: {
      ng_value_t *v = _vm_get_const(func, inst->param3);
      ng_string_t slot_str_key = ng_str(v);
      char* slot_key = ARENA_ALLOC_ARRAY(arena, char, slot_str_key.size + 1);
      memcpy(slot_key, slot_str_key.data, slot_str_key.size);
      slot_key[slot_str_key.size] = '\0';
      ng_value_t *slot_value = _vm_pop(thread);
      ng_value_t *table_value = _vm_pop(thread);
      NG_ASSERT(table_value->type == NGDictionary && "Invalid type for table");
      ng_dictionary_t *table = ng_dict(table_value);
      ng_dict_set(arena, table, slot_key, slot_value);
      ng_log("set slot: %s\n", slot_key);
      break;
    }
    case OP_NEW_THIS_SLOT: {
      ng_string_t key = ng_str(_vm_pop(thread));
      ng_value_t *value = _vm_pop(thread);
      ng_dictionary_t *table = ng_dict(thread->vm->root_table);
      char* slot_key = ARENA_ALLOC_ARRAY(arena, char, key.size + 1);
      memcpy(slot_key, key.data, key.size);
      slot_key[key.size] = '\0';
      ng_dict_set(arena, table, slot_key, value);
      break;
    }
    case OP_STORE_ROOT: {
      ng_value_t *v = _vm_get_const(func, inst->param3);
      NG_ASSERT(v->type == NGString && "Invalid type for slot key");
      ng_string_t slot_str_key = ng_str(v);
      char* slot_key = ARENA_ALLOC_ARRAY(arena, char, slot_str_key.size + 1);
      memcpy(slot_key, slot_str_key.data, slot_str_key.size);
      slot_key[slot_str_key.size] = '\0';
      ng_dictionary_t *table = ng_dict(thread->vm->root_table);
      ng_dict_set(arena, table, slot_key, _vm_pop(thread));
      break;
    }
    case OP_STORE_LOCAL: {
      thread->locals.data[inst->param3] = _vm_pop(thread);
      break;
    }
    case OP_SET_LOCAL: {
      thread->locals.data[inst->param2] = func->consts.data[inst->param3];
      break;
    }
    case OP_NULL_LOCAL: {
      thread->locals.data[inst->param3] = ng_null(arena);
      break;
    }
    case OP_DUP_TOP: {
      vm_push(thread, vm_get(thread, -1));
      break;
    }
    case OP_PUSH_NULL: {
      vm_push(thread, ng_null(arena));
      break;
    }
    case OP_PUSH_GLOBAL: {
      ng_value_t *global_name_const = func->consts.data[inst->param3];
      NG_ASSERT(global_name_const->type == NGString && "Invalid type for global name");
      ng_string_t global_name = ng_str(global_name_const);
      char* slot_key = ARENA_ALLOC_ARRAY(arena, char, global_name.size + 1);
      memcpy(slot_key, global_name.data, global_name.size);
      slot_key[global_name.size] = '\0';
      ng_value_t *global_value = ng_dict_get(ng_dict(thread->vm->root_table), slot_key);
      NG_ASSERT(global_value && "Global not found");
      vm_push(thread, global_value);
      break;
    }
    case OP_RETURN: {
      int32_t num_returns = func->expect_return - inst->param3;
      if(num_returns < 0) {
        _vm_pop_n(thread, -num_returns);
      } else if(num_returns > 0) {
        for(int32_t i = 0; i<num_returns; i++) {
          vm_push(thread, ng_null(arena));
        }
      }
      thread->state = DEAD;
      return;
    }
    case OP_POP: {
      _vm_pop(thread);
      break;
    }
    case OP_JUMP_TOPTRUE:
    case OP_JUMP_TOPFALSE:
      NG_ASSERT(0 && "Jump not implemented");
      break;
    case OP_JUMP:{
      ng_value_t *cond = _vm_pop(thread);
      int jumpAmount = _vm_get_jump_amount(inst);
      thread->pc += jumpAmount;
      break;
    }
    case OP_JUMP_FALSE: {
      ng_value_t *cond = _vm_pop(thread);
      int jumpAmount = _vm_get_jump_amount(inst);
      if (!ng_equals(cond, ng_integer(arena, 1))) {
        thread->pc += jumpAmount;
      }
      break;
    }
    case OP_JUMP_TRUE: {
      ng_value_t *cond = _vm_pop(thread);
      int jumpAmount = _vm_get_jump_amount(inst);
      if (ng_equals(cond, ng_integer(arena, 1))) {
        thread->pc += jumpAmount;
      }
      break;
    }
    case OP_INDEX: {
      ng_value_t *index = func->consts.data[inst->param3];
      ng_value_t *value = _vm_pop(thread);
      ng_dictionary_t *dict = ng_dict(value);
      ng_string_t key = ng_str(index);
      vm_push(thread, ng_dict_get(dict, key.data));
      break;
    }
    case OP_STORE_INDEXED: {
      ng_value_t *index = _vm_pop(thread);
      ng_value_t *table_value = _vm_pop(thread);
      ng_value_t *slot_value = _vm_pop(thread);
      NG_ASSERT(table_value->type == NGDictionary && "Invalid type for table");
      NG_ASSERT(index->type == NGString && "Invalid type for index");
      ng_dictionary_t *table = ng_dict(table_value);
      char* slot_key = ARENA_ALLOC_ARRAY(arena, char, index->value.string.size + 1);
      memcpy(slot_key, index->value.string.data, index->value.string.size);
      slot_key[index->value.string.size] = '\0';
      ng_dict_set(arena, table, slot_key, slot_value);
      break;
    }
    case OP_ITERATEKV: {
      int n = ng_int(thread->locals.data[inst->param3]);
      ng_value_t *v_table = _vm_pop(thread);
      ng_dictionary_t *table = ng_dict(v_table);
      NG_ASSERT(table && "Invalid type for table in ITERATEKV");
      ng_dict_iter_t iter = ng_dict_iter(table);
      const char *key;
      int j = 0;
      while ((j++) <= n && (key = ng_dict_next(&iter))) {
      }
      thread->locals.data[inst->param3] = ng_integer(arena, j - 1);
      if(key) {
        ng_value_t *val = ng_dict_get(table, key);
        vm_push(thread, ng_string(arena, (const uint8_t *)key, (uint32_t)strlen(key)));
        vm_push(thread, val);
      } else {
        int jumpAmount = _vm_get_jump_amount(inst);
        thread->pc += jumpAmount;
      }
      break;
    }
    case OP_MATH: {
      switch (inst->param3) {
      case 0x38: { // ADD
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for ADD");
        vm_push(thread, ng_integer(arena, a->value.integer + b->value.integer));
        break;
      }
      case 0x39: { // SUB
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for SUB");
        vm_push(thread, ng_integer(arena, a->value.integer - b->value.integer));
        break;
      }
      case 0x3A: { // MUL
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        // NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
        //           "Invalid types for MUL");
        uint32_t type = (a->type | b->type);
        if(type == NGInteger) {
          vm_push(thread, ng_integer(arena, a->value.integer * b->value.integer));
        } else if((type == NGFloat) || (type == (NGInteger | NGFloat))) {
          float af = (a->type == NGFloat) ? a->value.fvalue : (float)a->value.integer;
          float bf = (b->type == NGFloat) ? b->value.fvalue : (float)b->value.integer;
          vm_push(thread, ng_float(arena, af * bf));
        } else {
          NG_ASSERT(0 && "Invalid types for MUL");
        }
        break;
      }
      case 0x3B: { // DIV
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for DIV");
        vm_push(thread, ng_integer(arena, a->value.integer / b->value.integer));
        break;
      }
      case 0x3C: { // <<
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for <<");
        vm_push(thread, ng_integer(arena, a->value.integer << b->value.integer));
        break;
      }
      case 0x3D: { // >>
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for >>");
        vm_push(thread, ng_integer(arena, a->value.integer >> b->value.integer));
        break;
      }
      case 0x3E: { // mod
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        NG_ASSERT(a->type == NGInteger && b->type == NGInteger &&
                  "Invalid types for mod");
        vm_push(thread, ng_integer(arena, a->value.integer % b->value.integer));
        break;
      }
      case 0x3F: { // compare
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        vm_push(thread, ng_integer(arena, ng_compare(a, b)));
        break;
      }
      case 0x40: { // ==
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        vm_push(thread, ng_integer(arena, ng_equals(a, b) ? 1 : 0));
        break;
      }
      case 0x45: { // & ?
        ng_value_t *b = _vm_pop(thread);
        ng_value_t *a = _vm_pop(thread);
        int i_a, i_b;
        if(a->type == NGFloat) {
          i_a = (int)ng_flt(a);
        } else {
          i_a = ng_int(a);
        }
        if(b->type == NGFloat) {
          i_b = (int)ng_flt(b);
        } else {
          i_b = ng_int(b);
        }
        vm_push(thread, ng_integer(arena, i_a & i_b));
        break;
      }
      case 0x47: { // in
        ng_value_t *v_table = _vm_pop(thread);
        ng_value_t *v_str = _vm_pop(thread);
        ng_dictionary_t *table = ng_dict(v_table);
        ng_string_t str_key = ng_str(v_str);
        char* slot_key = ARENA_ALLOC_ARRAY(arena, char, str_key.size + 1);
        memcpy(slot_key, str_key.data, str_key.size);
        slot_key[str_key.size] = '\0';
        ng_value_t *slot_value = ng_dict_get(table, slot_key);
        vm_push(thread, slot_value ? ng_integer(arena, 1) : ng_integer(arena, 0));
        break;
      }
      default:
        NG_ASSERT(0 && "Math operation not implemented");
      }
      break;
    }
    case OP_PUSH_FUNCTION: {
      ng_string_t slot_str_key = ng_str(_vm_get_const(func, inst->param3));
      char* slot_key = ARENA_ALLOC_ARRAY(arena, char, slot_str_key.size + 1);
      memcpy(slot_key, slot_str_key.data, slot_str_key.size);
      slot_key[slot_str_key.size] = '\0';

      dink_func_t *func2 = dink_get_func(thread->vm->dink, func->script_name, 0, slot_key);
      vm_push(thread, ng_function(thread->vm->arena, func2));
      break;
    }
    case OP_TERNARY: {
      ng_value_t *v1 = _vm_get_const(func, inst->param3);
      ng_value_t *v2 = _vm_get_const(func, inst->param2);
      NG_ASSERT(v1->type == NGString && v2->type == NGString &&
                "Invalid type for ternary strings");
      ng_value_t *cond = _vm_pop(thread);
      vm_push(thread, ng_equals(cond, ng_integer(arena, 1)) ? v1 : v2);
      break;
    }
    default:
      NG_ASSERT(0 && "opcode not implemented");
    }
    thread->pc++;
    }
    if(thread->pc >= func->insts.count) {
      thread->state = DEAD;
    }
  }

  dink_thread_t* vm_new_thread() {
    dink_thread_t* thread = &state_vm.vm->threads.data[state_vm.vm->threads.count++];
    memset(thread, 0, sizeof(dink_thread_t));
    thread->vm = state_vm.vm;
    thread->state = RUNNING;
    thread->id = state_vm.vm->threads.count - 1;
    return thread;
  }

void vm_run_threads(float frame_time_s) {
  for (size_t i = 0; i < state_vm.vm->threads.count; i++) {
    dink_thread_t* thread = &state_vm.vm->threads.data[i];
    if(thread->state == PAUSED) {
        thread->break_time -= (float)frame_time_s;
        if(thread->break_time <= 0.0f) {
            thread->break_time = 0.f;
            thread->state = RUNNING;
        }
    } else if(thread->state == RUNNING) {
        vm_run_function(state_vm.vm->arena, thread, thread->func);
    }
  }
}
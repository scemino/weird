static int32_t vm_run_function(arena_t *arena, dink_thread_t *thread, dink_func_closure_t *fun);
static ng_room* ng_room_by_id(uint32_t id);
static ng_value_t* find_value(ng_value_t table, ng_string_t ckey);
static uint8_t is_talking(entity_t* actor);
static ng_pack_data compile_script_to_bytecode(arena_t* arena, ng_string_t filename, ng_pack_data script);
static uint8_t scene_is_camera_moving(void);
static entity_t* vm_get_entity_by_id(uint32_t id);

static float to_float(ng_value_t value) {
  switch(value.type) {
    case NGNull:
      return 0.f;
    case NGFloat:
      return ng_flt(value);
    case NGInteger:
      return (float)ng_int(value);
    default:
      NG_ASSERT(0 && "Invalid type for to_float");
      return 0.0f;
  }
}

static int to_int(ng_value_t value) {
  switch(value.type) {
    case NGNull:
      return 0;
    case NGFloat:
      return (int)ng_flt(value);
    case NGInteger:
      return ng_int(value);
    case NGNatPtr:
      return (int)(intptr_t)ng_ptr(value);
    default:
      fprintf(stderr, "Invalid type for to_int: %d\n", value.type);
      NG_ASSERT(0 && "Invalid type for to_int");
      return 0;
  }
}

static ng_point_t to_point(ng_value_t value) {
  switch(value.type) {
    case NGNull:
      return (ng_point_t){0.f, 0.f};
    case NGFloat:
      return (ng_point_t){to_float(value), to_float(value)};
    case NGInteger:
      return (ng_point_t){to_float(value), to_float(value)};
    case NGPoint:
      return ng_pt(value);
    default:
      NG_ASSERT(0 && "Invalid type for to_point");
      return (ng_point_t){0.f, 0.f};
  }
}

static void dbg_add_logv(const char *fmt, va_list args);

static void ng_log(const char *format, ...) {
  // va_list args;
  // va_start(args, format);
  // vfprintf(stdout, format, args);
  // va_end(args);
}

static void ng_logf(FILE* f, const char *format, ...) {
  va_list args;
  va_start(args, format);
  if(f) {
    vfprintf(f, format, args);
  } else {
    dbg_add_logv(format, args);
  }
  va_end(args);
}

static void dumpf(FILE* f, ng_value_t value, int type) {
  switch (value.type) {
  case NGNull:
    ng_logf(f, "null");
    break;
  case NGInteger:
    ng_logf(f, "%d", value.value.integer);
    break;
  case NGString:
    ng_logf(f, "\"%.*s\"", (int)value.value.string->size, value.value.string->data);
    break;
  case NGFloat:
    ng_logf(f, "%f", value.value.fvalue);
    break;
  case NGArray: {
    ng_array_t *arr = ng_arr(value);
    ng_logf(f, "[");
    for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
      ng_value_t elem = ng_arr_v(arr, i);
      dumpf(f, elem, type);
      if (elem.type == NGDictionary || elem.type == NGArray) {
        ng_logf(f, "\n");
      }
      if (i < ng_arr_count(arr) - 1) {
        ng_logf(f, ", ");
      }
    }
    ng_logf(f, "]");
    break;
  }
  case NGDictionary: {
    if(type == 1) {
      ng_logf(f, "(dict: %p)", (void*)value.value.dictionary);
      break;
    } else {
      ng_dictionary_t *dict = ng_dict(value);
      ng_logf(f, "{\n");
      ng_dict_iter_t iter = ng_dict_iter(dict);
      ng_string_t key;
      while (ng_dict_next(&iter, &key)) {
        ng_value_t val = ng_dict_get(dict, key);
        ng_logf(f, "  \"%.*s\": ", (int)key.size, key.data);
        dumpf(f, val, type);
        ng_logf(f, ",\n");
      }
      ng_logf(f, "}");
    }
    break;
  }
  case NGClosure:
    ng_logf(f, "(closure)");
    break;
  case NGPoint: {
    ng_point_t point = ng_pt(value);
    ng_logf(f, "POINT(%f, %f)", point.x, point.y);
    break;
  }
  case NGNatFunction: 
    ng_logf(f, "(native function: %d)", value.value.integer);
    break;
  case NGNatPtr: 
    ng_logf(f, "(native pointer: 0x%p)", value.value.nat_ptr);
    break;
  default:
    ng_logf(f, "(unknown type)");
    break;
  }
}

static void dump(ng_value_t value, int type) {
  // dumpf(stdout, value, type);
}

static ng_value_t vm_get(dink_thread_t *thread, int32_t idx) {
  NG_ASSERT(((int)(thread->stack.count) + idx) >= 0);
  return thread->stack.data[thread->stack.count + idx];
}

static ng_value_type vm_get_type(dink_thread_t *thread, int32_t idx) {
  NG_ASSERT(((int)(thread->stack.count) + idx) >= 0);
  return thread->stack.data[thread->stack.count + idx].type;
}

static ng_room *vm_get_room(dink_thread_t *thread, int32_t idx) {
  ng_value_t value = vm_get(thread, idx);
  if(value.type != NGDictionary) {
    return 0;
  }
  ng_dictionary_t* table = ng_dict(value);
  if(!table) {
    return 0;
  }
  uint32_t id = ng_dict_int(table, NG_STRING("_id"));
  return ng_room_by_id(id);
}

static entity_t *vm_entity_from_value(ng_value_t value) {
  if(value.type == NGNull) {
    return 0;
  }
  if(value.type == NGInteger) {
    uint32_t id = ng_int(value);
    return id ? obj_from_id(id) : 0;
  }

  if (value.type != NGDictionary) {
    return 0;
  }

  ng_dictionary_t* table = ng_dict(value);
  if (!table) {
    return 0;
  }
  ng_value_t* id_value = find_value(value, NG_STRING("_id"));
  uint32_t id = (id_value && id_value->type == NGInteger) ? ng_int(*id_value) : 0;
  return id ? obj_from_id(id) : 0;
}

static entity_t *vm_get_entity(dink_thread_t *thread, int32_t idx) {
  ng_value_t value = vm_get(thread, idx);
  return vm_entity_from_value(value);
}

static ng_point_t vm_get_point(dink_thread_t *thread, int32_t idx) {
  ng_value_t value = vm_get(thread, idx);
  if(value.type == NGDictionary) {
    entity_t* e = vm_get_entity(thread, idx);
    NG_ASSERT(e);
    return e->pos;
  }
  return to_point(value);
}

static uint8_t vm_get_point_ex(dink_thread_t *thread, int32_t index, ng_point_t* out_point, int32_t* out_dir, entity_t** out_entity) {
    if (!out_point) {
      return 1;
    }

    ng_value_t val = vm_get(thread, index);
    if (val.type == NGPoint) {
      *out_point = to_point(val);
      return 1;
    }

    if (val.type != NGDictionary) return 0;

    ng_dictionary_t* tbl = ng_dict(val);
    ng_value_t point_val = ng_dict_get(tbl, NG_STRING("point"));

    if (point_val.type != NGNull) {
      if (out_dir) {
        ng_value_t dir_val = ng_dict_get(tbl, NG_STRING("dir"));
        if (dir_val.type != NGNull) {
          *out_dir = to_int(dir_val);
        }
      }

      if (point_val.type == NGPoint) {
          *out_point = ng_pt(point_val);
      } else {
          *out_point = (ng_point_t){ 0, 0 };
      }

      return 1;
  }

  ng_value_t id_val = ng_dict_get(tbl, NG_STRING("_id"));
  if (id_val.type != NGNull) {
    int32_t entity_id = to_int(id_val);

    if (entity_id != 0) {
      entity_t* target_entity = vm_get_entity_by_id(entity_id);
      if (target_entity) {
        *out_point = obj_use_pos(target_entity);

        if (out_dir) {
            *out_dir = target_entity->use_dir;
        }
        if (out_entity) {
            *out_entity = target_entity;
        }

        return 1;
      }
    }
  }

  return 0;
}

static ng_value_t _vm_pop(dink_thread_t *thread) {
  NG_ASSERT(thread->stack.count > 0 && "Stack underflow");
  return thread->stack.data[--thread->stack.count];
}

static ng_value_t _vm_stack(dink_thread_t *thread, int32_t index) {
  NG_ASSERT((thread->stack.count + index) >= 0 && "Stack underflow");
  return thread->stack.data[thread->stack.count + index];
}

static ng_value_t _vm_peek(dink_thread_t *thread) {
  NG_ASSERT(thread->stack.count > 0 && "Stack underflow");
  return thread->stack.data[thread->stack.count - 1];
}

static void _vm_pop_n(dink_thread_t *thread, int32_t count) {
  for (int32_t i = 0; i < count; i++) {
    _vm_pop(thread);
  }
}

static void vm_push(dink_thread_t *thread, ng_value_t value) {
  NG_ASSERT(thread->stack.count < MAX_STACK && "Stack overflow");
  thread->stack.data[thread->stack.count++] = value;
}

static void vm_push_null(dink_thread_t *thread) {
  NG_ASSERT(thread->stack.count < MAX_STACK && "Stack overflow");
  thread->stack.data[thread->stack.count++] = ng_null();
}

static ng_value_t _vm_get_const(dink_func_t *func, uint32_t index) {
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

static dink_vm_t *vm_init(arena_t *arena, dink_t* dink) {
  dink_vm_t *vm = ARENA_ALLOC(arena, dink_vm_t);
  memset(vm, 0, sizeof(dink_vm_t));
  vm->arena = arena;
  vm->root_table = ng_dictionary(arena);
  vm->dink = dink;
  state->vm.vm = vm;
  //state->vm.log_file = fopen("weird.log", "w");
  // NG_ASSERT(state->vm.log_file);
  return vm;
}

static void vm_add_native_func(const char* name, int32_t min_params, int32_t max_params, cmdNativeFunc func) {
  NG_ASSERT(state->vm.vm->nat_funcs.count < MAX_NAT_FUNCS && "Native function limit reached");
  state->vm.vm->nat_funcs.data[state->vm.vm->nat_funcs.count++] = (dink_nat_func_t){func, ng_str(NG_STR(state->vm.vm->arena, name)), min_params, max_params};
}

static int _vm_find_nat_func(ng_string_t name) {
  for (uint32_t i = 0; i < state->vm.vm->nat_funcs.count; i++) {
    if(str_equals(state->vm.vm->nat_funcs.data[i].name, name)) {
      return i;
    }
  }
  return -1;
}

static dink_func_closure_t *_vm_find_table_func(dink_thread_t* thread, ng_string_t name) {
  ng_value_t value = {0};
  if(thread->closure) {
    value = thread->closure->table.type != NGNull ? ng_dict_get(ng_dict(thread->closure->table), name) : (ng_value_t){0};
  }
  if(value.type != NGNull) return ng_func(value);
  value = ng_dict_get(ng_dict(state->vm.vm->root_table), name);
  return ng_func(value);
}

static int _vm_get_jump_amount(uint32_t inst) {
  return (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
}

static dink_func_t *dink_get_func(dink_t *dink, const char *filename, const char *name, const char *uid) {
  for (uint32_t i = 0; i < dink->funcs.count; i++) {
    if ((filename == 0 || !strcmp(dink->funcs.data[i].script_name, filename)) &&
        (name == 0 || !strcmp(dink->funcs.data[i].name, name)) &&
        (uid == 0 || !strcmp(dink->funcs.data[i].uid, uid))) {
      return &dink->funcs.data[i];
    }
  }
  return 0;
}

static char* to_cstr(ng_string_t str) {
  char* slot_key = ARENA_ALLOC_ARRAY(state->vm.vm->arena, char, str.size + 1);
  memcpy(slot_key, str.data, str.size);
  slot_key[str.size] = '\0';
  return slot_key;
}

static dink_func_closure_t* clone_closure(arena_t* arena, dink_func_closure_t* original_func) {
  dink_func_closure_t* clone = ARENA_ALLOC(arena, dink_func_closure_t);
  clone->expect_return = original_func->expect_return;
	clone->func = original_func->func;
	clone->parent_closure = original_func->parent_closure;
  clone->pc = 0;
  clone->table = original_func->table;
  clone->enclosing_table = original_func->enclosing_table;
  clone->locals.count = clone->func->local_count;
  for (uint32_t i = 0; i < clone->func->local_count; i++) {
    clone->locals.data[i] = ng_null();
  }
  return clone;
}

static int32_t call_func(dink_thread_t *thread, ng_value_t table, dink_func_closure_t *original_closure, uint32_t num_params, uint32_t expect_return, ng_value_t enclosing_table) {
  NG_ASSERT(thread->callstack.count < MAX_CALLSTACK && "Callstack limit reached");
  thread->callstack.data[thread->callstack.count++] = thread->closure;
  table = table.type != NGNull ? table : original_closure->table;

  dink_func_closure_t* closure = clone_closure(state->vm.vm->arena, original_closure);
  closure->expect_return = expect_return;
  closure->table = table;
  closure->enclosing_table = enclosing_table;

  closure->locals.data[0] = table;

  uint32_t n = num_params < original_closure->func->param_count
    ? num_params : original_closure->func->param_count;
  for (int32_t k = (int32_t)n - 1; k >= 0; k--) {
    closure->locals.data[1 + k] = _vm_pop(thread);
  }

  uint32_t nParams  = original_closure->func->param_count;
  uint32_t nDefault = original_closure->func->param_defaults.count;
  for (uint32_t pi = num_params; pi < nParams; pi++) {
    uint32_t di = pi - (nParams - nDefault);  // mirrors: di = pi - (nParams - nDefault)
    ng_value_t val = ng_null();
    if (di < nDefault) {
      int32_t def_idx = (int32_t)original_closure->func->param_defaults.data[di];
      if (def_idx >= 0) {
        val = _vm_get_const(original_closure->func, def_idx);
      }
    }
    closure->locals.data[1 + pi] = val;
  }

  ng_log("%*s%s(", thread->callstack.count, "", closure->func->name);
    for (uint32_t i = 0; i < num_params+1; i++) {
      dump(closure->locals.data[i], 1);
      if(i!=num_params) {
        ng_log(",");
      }
    }
    ng_log(")\n");

  thread->closure = closure;
  uint32_t count = thread->stack.count;
  int32_t result = vm_run_function(state->vm.vm->arena, thread, closure);
  if (result < 0) return result;
  if (thread->state != RUNNING) return result;

  if (closure->expect_return) {
    if (thread->stack.count != count + 1) {
      ng_log("Expected return value on stack but count mismatch in function %s %s\n",
        closure->func->script_name, closure->func->name);
      vm_push(thread, ng_null());
    }
  } else {
    if (thread->stack.count != count) {
      thread->stack.count = count;
    }
  }

  thread->closure = thread->callstack.data[--thread->callstack.count];
  if (thread->closure) {
    ng_log("%*sT#%uBack to function %s %s (pc: %u)\n", thread->callstack.count, "", thread->id,
      thread->closure->func->script_name, thread->closure->func->name, thread->closure->pc);
  }
  return result;
}

static dink_func_closure_t* vm_closure(arena_t *arena, dink_func_t* func, dink_func_closure_t* parent_closure, ng_value_t table) {
  dink_func_closure_t* closure = ARENA_ALLOC(arena, dink_func_closure_t);
  closure->func = func;
  closure->parent_closure = parent_closure;
  closure->pc = 0;
  closure->locals.count = func->local_count;
  for (uint32_t i = 0; i < func->local_count; i++) {
    closure->locals.data[i] = ng_null();
  }
  closure->table = table;
  closure->enclosing_table = table;
  return closure;
}

static dink_func_closure_t* vm_get_closure(dink_thread_t *thread, uint32_t index) {
  dink_func_closure_t* closure = thread->closure;
  for (size_t i = 0; i < index; i++) {
    NG_ASSERT(closure && "Closure not found");
    closure = closure->parent_closure;
  }
  return closure;
}

#if 0
static void dump_stack(dink_thread_t *thread) {
  ng_log("stack:\n");
  int i = thread->stack.count;
  while((--i)>=0) {
    dump(thread->stack.data[i], 1);
    ng_log("\n");
  }
}

static void dump_callstack(dink_thread_t *thread) {
  ng_log("callstack:\n");
  for (int i = thread->callstack.count - 1; i >= 0; i--) {
    dink_func_closure_t *closure = thread->callstack.data[i];
    if (closure) {
      ng_log("  %s %s (pc: %u)\n", closure->func->script_name, closure->func->name, closure->pc);
    }
  }
}
#endif

static void vm_math(dink_thread_t* thread, uint8_t opcode, ng_value_t a, ng_value_t b) {
  switch (opcode) {
  case 0x38: { // ADD
    // dump(a,1);
    // ng_log(" + ");
    // dump(b,1);
    if(a.type == NGInteger && b.type == NGInteger) {
      vm_push(thread, ng_integer(a.value.integer + b.value.integer));
    } else if(a.type == NGString && b.type == NGString) {
      uint32_t size = a.value.string->size + b.value.string->size;
      uint8_t* data = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, size);
      memcpy(data, a.value.string->data, a.value.string->size);
      memcpy(data + a.value.string->size, b.value.string->data, b.value.string->size);
      vm_push(thread, ng_string(thread->vm->arena, data, size));
    } else if(a.type == NGString && b.type == NGInteger) {
      uint32_t size = a.value.string->size + 11;
      uint8_t* data = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, size);
      int len = snprintf((char*)data + a.value.string->size, 11, "%d", b.value.integer);
      memcpy(data, a.value.string->data, a.value.string->size);
      vm_push(thread, ng_string(thread->vm->arena, data, a.value.string->size + (uint32_t)len));
    } else if(a.type == NGFloat || b.type == NGFloat) {
      float af = to_float(a);
      float bf = to_float(b);
      vm_push(thread, ng_float(af + bf));
    } else if(a.type == NGPoint || b.type == NGPoint) {
      ng_point_t pa = ng_pt(a);
      ng_point_t pb = ng_pt(b);
      vm_push(thread, ng_point(pa.x + pb.x, pa.y + pb.y));
    } else if(a.type == NGNull || b.type == NGNull) {
      vm_push(thread, (a.type == NGNull)? b : a);
    } else {
      NG_ASSERT(0 && "Invalid types for ADD");
    }
    break;
  }
  case 0x39: { // SUB
    // dump(a,1);
    // ng_log(" - ");
    // dump(b,1);
    // ng_log("\n");
    if(a.type == NGInteger && b.type == NGInteger) {
      vm_push(thread, ng_integer(ng_int(a) - ng_int(b)));
    } else if(a.type == NGInteger && b.type == NGNull) {
      vm_push(thread, a);
    } else if(a.type == NGFloat || b.type == NGFloat) {
      float af = to_float(a);
      float bf = to_float(b);
      vm_push(thread, ng_float(af - bf));
    } else if(a.type == NGPoint || b.type == NGPoint) {
      ng_point_t pa = ng_pt(a);
      ng_point_t pb = ng_pt(b);
      vm_push(thread, ng_point(pa.x - pb.x, pa.y - pb.y));
    } else {
      NG_ASSERT(0 && "Invalid types for SUB");
    }
    break;
  }
  case 0x3A: { // MUL
    // dump(a,1);
    // ng_log(" * ");
    // dump(b,1);
    uint32_t type = (a.type | b.type);
    if(type == NGInteger) {
      vm_push(thread, ng_integer(a.value.integer * b.value.integer));
    } else if((type == NGFloat) || (type == (NGInteger | NGFloat))) {
      float af = (a.type == NGFloat) ? a.value.fvalue : (float)a.value.integer;
      float bf = (b.type == NGFloat) ? b.value.fvalue : (float)b.value.integer;
      vm_push(thread, ng_float(af * bf));
    } else if(type == (NGPoint | NGFloat)) {
      float afx = (a.type == NGFloat) ? a.value.fvalue : (float)a.value.point.x;
      float afy = (a.type == NGFloat) ? a.value.fvalue : (float)a.value.point.y;
      float bfx = (b.type == NGFloat) ? b.value.fvalue : (float)b.value.point.x;
      float bfy = (b.type == NGFloat) ? b.value.fvalue : (float)b.value.point.y;
      vm_push(thread, ng_point(afx * bfx, afy * bfy));
    } else if(type == (NGPoint | NGInteger)) {
      float afx = (a.type == NGInteger) ? (float)a.value.integer : a.value.point.x;
      float afy = (a.type == NGInteger) ? (float)a.value.integer : a.value.point.y;
      float bfx = (b.type == NGInteger) ? (float)b.value.integer : b.value.point.x;
      float bfy = (b.type == NGInteger) ? (float)b.value.integer : b.value.point.y;
      vm_push(thread, ng_point(afx * bfx, afy * bfy));
    } else {
      NG_ASSERT(0 && "Invalid types for MUL");
    }
    break;
  }
  case 0x3B: { // DIV
    // dump(a,1);
    // ng_log(" / ");
    // dump(b,1);
    if(a.type == NGInteger && b.type == NGInteger) {
      vm_push(thread, ng_integer(a.value.integer / b.value.integer));
    } else if(a.type == NGFloat || b.type == NGFloat) {
      float af = (a.type == NGFloat) ? a.value.fvalue : (float)a.value.integer;
      float bf = (b.type == NGFloat) ? b.value.fvalue : (float)b.value.integer;
      vm_push(thread, ng_float(af / bf));
    } else if((a.type == NGPoint || b.type == NGPoint)) {
      float afx = (a.type == NGPoint) ? a.value.point.x : (float)a.value.integer;
      float afy = (a.type == NGPoint) ? a.value.point.y : (float)a.value.integer;
      float bfx = (b.type == NGPoint) ? b.value.point.x : (float)b.value.integer;
      float bfy = (b.type == NGPoint) ? b.value.point.y : (float)b.value.integer;
      vm_push(thread, ng_point(afx / bfx, afy / bfy));
    } else if((a.type == NGNull || b.type == NGInteger)) {
      vm_push(thread, ng_integer(0));
    } else {
      NG_ASSERT(0 && "Invalid types for DIV");
    }
    break;
  }
  case 0x3C: { // <<
    NG_ASSERT(a.type == NGInteger && b.type == NGInteger &&
              "Invalid types for <<");
    vm_push(thread, ng_integer(a.value.integer << b.value.integer));
    break;
  }
  case 0x3D: { // >>
    NG_ASSERT(a.type == NGInteger && b.type == NGInteger &&
              "Invalid types for >>");
    vm_push(thread, ng_integer(a.value.integer >> b.value.integer));
    break;
  }
  case 0x3E: { // mod
    NG_ASSERT(a.type == NGInteger && b.type == NGInteger &&
              "Invalid types for mod");
    vm_push(thread, ng_integer(a.value.integer % b.value.integer));
    break;
  }
  case 0x3F: { // equals ?
    // ng_log("equals(");
    // dump(a, 1);
    // ng_log(",");
    // dump(b, 1);
    // ng_log(")=");
    int res = ng_equals(a, b);
    // ng_log("%d\n", res);
    vm_push(thread, ng_integer(res));
    break;
  }
  case 0x40: { // not equals ?
    vm_push(thread, ng_integer(ng_equals(a, b) ? 0 : 1));
    break;
  }
  case 0x41: { // < 
    vm_push(thread, ng_integer(ng_compare(a, b) < 0 ? 1 : 0));
    break;
  }
  case 0x42: { // >
    vm_push(thread, ng_integer(ng_compare(a, b) > 0 ? 1 : 0));
    break;
  }
  case 0x43: { // <=
    vm_push(thread, ng_integer(ng_compare(a, b) <= 0 ? 1 : 0));
    break;
  }
  case 0x44: { // >=
    vm_push(thread, ng_integer(ng_compare(a, b) >= 0 ? 1 : 0));
    break;
  }
  case 0x45: { // & ?
    int i_a = to_int(a);
    int i_b = to_int(b);
    vm_push(thread, ng_integer(i_a & i_b));
    break;
  }
  case 0x46: { // | ?
    int i_a = to_int(a);
    int i_b = to_int(b);
    vm_push(thread, ng_integer(i_a | i_b));
    break;
  }
  case 0x47: { // in
    // dump(value, 1);
    // ng_log(" IN ");
    // dump(v_str, 1);
    if(b.type == NGDictionary) {
      if(a.type == NGString) {
        ng_dictionary_t *table = ng_dict(b);
        ng_string_t str_key = ng_str(a);
        ng_value_t slot_value = ng_dict_get(table, str_key);
        // ng_log("IN operation: looking for key '%s' in dictionary => %s\n", slot_key, slot_value ? "found" : "not found");
        vm_push(thread, ng_integer((slot_value.type != NGNull) ? 1 : 0));
      } else if(a.type == NGInteger) {
        ng_dictionary_t *table = ng_dict(b);
        int index = ng_int(a);
        ng_string_t slot_key = ng_dict_get_key(table, index);
        ng_value_t slot_value = ng_dict_get(table, slot_key);
        // ng_log("IN operation: looking for key '%s' in dictionary => %s\n", slot_key, slot_value ? "found" : "not found");
        vm_push(thread, ng_integer((slot_value.type != NGNull) ? 1 : 0));
      } else {
        NG_ASSERT(0 && "IN operation with dictionary only supports string keys");
      }
      
    } else if(b.type == NGArray) {
      ng_array_t *arr = ng_arr(b);
      int found = 0;
      for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
        ng_value_t elem = ng_arr_v(arr, i);
        found = ng_equals(elem, a);
        if(found) break;
      }
      // ng_log("IN operation: looking for string '%s' in array => %s\n", slot_key, found ? "found" : "not found");
      vm_push(thread, ng_integer(found ? 1 : 0));
    } else if(b.type == NGNull) {
      // ng_log("IN operation: value is null => not found\n");
      vm_push(thread, ng_integer(0));
    } else if(b.type == NGString) {
      ng_string_t str_value = ng_str(b);
      NG_ASSERT(a.type == NGString && "IN operation with string only supports string keys");
      ng_string_t str_key = ng_str(a);
      if(strstr((const char*)str_value.data, (const char*)str_key.data)) {
        // ng_log("IN operation: substring '%s' found in string '%s'\n", to_cstr(str_key), to_cstr(str_value));
        vm_push(thread, ng_integer(1));
      } else {
        // ng_log("IN operation: substring '%s' not found in string '%s'\n", to_cstr(str_key), to_cstr(str_value));
        vm_push(thread, ng_integer(0));
      }
    } else {
      NG_ASSERT(0 && "Invalid types for IN operation");
    }
    
    break;
  }
  default:
    ng_log("Math operation not implemented: 0x%X\n", opcode);
    NG_ASSERT(0 && "Math operation not implemented");
  }
}

static void vm_math_ref(dink_thread_t* thread, uint8_t opcode, ng_value_t* a, ng_value_t* b) {
  switch (opcode) {
    case 0x2b: // add
      if(a->type == NGInteger && b->type == NGInteger) {
        // ng_log(" += ");
        // dump(b,1);
        vm_push(thread, ng_integer(a->value.integer += b->value.integer));
      } else if(a->type == NGFloat && b->type == NGFloat) {
        // ng_log(" += ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue += b->value.fvalue));
      } else if(a->type == NGString && b->type == NGString) {
        // ng_log(" += ");
        // dump(b,1);
        ng_string_t s = str_append(thread->vm->arena, ng_str(*a), ng_str(*b));
        a->value = ng_string(thread->vm->arena, s.data, s.size).value;
        vm_push(thread, *a);
      } else if(a->type == NGPoint && b->type == NGPoint) {
        a->value.point.x += b->value.point.x;
        a->value.point.y += b->value.point.y;
        // ng_log(" += ");
        // dump(b,1);
        vm_push(thread, *a);
      // } else if(a->type == NGNull || b->type == NGNull) {
      //   if(a->type == NGNull) {
      //     vm_push(thread, b);
      //   } else {
      //     vm_push(thread, a);
      //   }
      } else {
        NG_ASSERT(0 && "Invalid types for ADD");
      }
    break;
    case 0x2d: // sub
     if(a->type == NGInteger && b->type == NGInteger) {
        // ng_log(" -= ");
        // dump(b,1);
        vm_push(thread, ng_integer(a->value.integer -= b->value.integer));
      } else if(a->type == NGFloat && b->type == NGFloat) {
        // ng_log(" -= ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue -= b->value.fvalue));
      } else if(a->type == NGFloat && b->type == NGInteger) {
        // ng_log(" -= ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue -= b->value.integer));
      } else if(a->type == NGInteger && b->type == NGFloat) {
        // ng_log(" -= ");
        // dump(b,1);
        a->type = NGFloat;
        a->value.fvalue = (float)a->value.integer - b->value.fvalue;
        vm_push(thread, *a);
      } else if(a->type == NGPoint && b->type == NGPoint) {
        // ng_log(" -= ");
        // dump(b,1);
        a->value.point.x -= b->value.point.x;
        a->value.point.y -= b->value.point.y;
        vm_push(thread, *a);
      } else {
        NG_ASSERT(0 && "Invalid types for ADD");
      }
    break;
    case '|': // or
      if(a->type == NGInteger) {
        vm_push(thread, ng_integer(a->value.integer |= to_int(*b)));
      } else {
        NG_ASSERT(0 && "Invalid types for OR");
      }
    break;
    case '&': // and
      if(a->type == NGInteger && b->type == NGInteger) {
        vm_push(thread, ng_integer(a->value.integer &= b->value.integer));
      } else {
        NG_ASSERT(0 && "Invalid types for AND");
      }
    break;
    default:
    NG_ASSERT(0 && "Math operation not implemented");
  }
}

static uint8_t is_true(ng_value_t exp) {
  if(exp.type == NGInteger) {
    return ng_int(exp) != 0;
  } else if(exp.type == NGFloat) {
    return ng_flt(exp) != 0;
  } else if(exp.type == NGPoint) {
    ng_point_t p = ng_pt(exp);
    return (p.x != 0 || p.y != 0);
  } else if(exp.type == NGString) {
    return ng_str(exp).size != 0;
  } else if(exp.type == NGNull) {
    return 0;
  } else if(exp.type == NGClosure || exp.type == NGNatFunction || exp.type == NGArray || exp.type == NGDictionary) {
    return 1;
  } else if(exp.type == NGNatPtr) {
    return ng_ptr(exp) != 0;
  } else if(exp.type == NGImage) {
    return ng_ptr(exp) != 0;
  } else {
    NG_ASSERT(0);
  }
  return 0;
}

static void vm_set(arena_t* arena, ng_value_t table, ng_string_t key, ng_value_t value) {
    ng_dict_set(arena, ng_dict(table), key, value);
}

static ng_value_t* find_value(ng_value_t table, ng_string_t key) {
  while(table.type != NGNull) {
    ng_value_t* var_value = ng_dict_get_ref(ng_dict(table), key);
    if(var_value) return var_value;
    var_value = find_value(ng_dict(table)->delegate_table, key);
    if(var_value) return var_value;
    table = ng_dict(table)->parent_table;
  }
  return 0;
}

static ng_value_t* find_raw_value(ng_value_t table, ng_string_t key) {
  if(table.type == NGNull) return 0;
  ng_value_t* var_value = ng_dict_get_ref(ng_dict(table), key);
  if(var_value) return var_value;
  var_value = find_raw_value(ng_dict(table)->delegate_table, key);
  if(var_value) return var_value;
  return 0;
}

static void vm_die_thread(dink_thread_t* t) {
  t->state = DEAD;
  if (t->id == state->game.cutscene_id) {
    state->game.cutscene_id = 0;
    vm_run_with_args2(NG_STRING("_endCutscene"), state->vm.vm->root_table, 0);
  }
}

static int32_t vm_run_function(arena_t *arena, dink_thread_t *thread, dink_func_closure_t *closure) {
  NG_ASSERT(thread);
  NG_ASSERT(closure);
  ng_value_t root_table1 = closure->enclosing_table;
  ng_value_t root_table2 = closure->enclosing_table;
  if (root_table1.type == NGNull) {
    root_table1 = closure->table;
    root_table2 = root_table1;
  }

  closure->enclosing_table = ng_null();
  thread->closure = closure;
  uint32_t frame_base = thread->stack.count;
  
  while (thread->state == RUNNING && thread->closure->pc < thread->closure->func->insts.count) {
    uint32_t inst = thread->closure->func->insts.data[thread->closure->pc++];
    // dump_stack(thread);
    // ng_log("%s:%s:%04u: op: %s (stack: %u, callstask: %u)\n", closure->func->name, closure->func->script_name, thread->closure->pc-1, opcode_names[NG_OP(inst)], thread->stack.count, thread->callstack.count);
    switch (NG_OP(inst)) {
    case OP_NOP:
      break;
    case OP_PUSH_CONST: {
      ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      vm_push(thread, v);
      break;
    }
    case OP_PUSH_VAR: {
    ng_value_t var_name = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
    // HACK: we should include define.dinky and preprocess code
    if(str_cequals(ng_str(var_name), "NO") || str_cequals(ng_str(var_name), "false")) {
      vm_push(thread, ng_integer(0));
      break;
    }
    if(str_cequals(ng_str(var_name), "YES") || str_cequals(ng_str(var_name), "true")) {
      vm_push(thread, ng_integer(1));
      break;
    }

    ng_string_t slot_key = ng_str(var_name);
    ng_value_t* var_value = 0;

    var_value = find_value(root_table1, slot_key);
    if(var_value) { vm_push(thread, *var_value); break; }

    // 2. this → parent_table chain
    ng_value_t this_val = thread->closure->locals.data[0];
    if (this_val.type == NGDictionary) {
        var_value = find_value(this_val, slot_key);
        if (var_value) {
            vm_push(thread, *var_value);  // ← push brut, pas de clone
            break;
        }
    }

    // 3. root_table global
    var_value = find_value(thread->vm->root_table, slot_key);
    if(var_value) { vm_push(thread, *var_value); break; }

    // 4. natives
    int nat_func = _vm_find_nat_func(ng_str(var_name));
    if(nat_func >= 0) { vm_push(thread, ng_nat_function(nat_func)); break; }

    fprintf(stderr, "Variable not found: %.*s in %s\n", (int)slot_key.size, slot_key.data, thread->closure->func->name);
    vm_push(thread, ng_null());
    break;
}
    case OP_PUSH_LOCAL: {
      ng_value_t local = thread->closure->locals.data[NG_PARAM3(inst)];
      vm_push(thread, local);
      break;
    }
    case OP_PUSH_LOCALREF: {
      ng_value_t* local = &thread->closure->locals.data[NG_PARAM3(inst)];
      const char* name = cstr_format("local_ref_%u", NG_PARAM3(inst));
      ng_value_t ref_value = ng_reference(local, NG_STRING(name));
      vm_push(thread, ref_value);
      break;
    }
    case OP_PUSH_GLOBALREF: {
      ng_value_t global_name_const = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      NG_ASSERT(global_name_const.type == NGString && "Invalid type for global name");
      ng_string_t global_name = ng_str(global_name_const);
      ng_value_t* global_value = find_value(root_table1, global_name);
      if(global_value == 0) {
        global_value = find_value(thread->vm->root_table, global_name);
      }
      if(global_value == 0) {
        printf("Global not found: %.*s\n", (int)global_name.size, global_name.data);
        dump(thread->vm->root_table, 0);
      }
      NG_ASSERT(global_value != 0 && "Global not found");
      ng_value_t ref_value = ng_reference(global_value, global_name);
      vm_push(thread, ref_value);
      break;
    }
    case OP_PUSH_UPVARREF: {
      dink_func_closure_t* closure2 = vm_get_closure(thread, NG_PARAM2(inst));
      ng_value_t* var = &closure2->locals.data[NG_PARAM3(inst)];
      const char* name = cstr_format("upvar_ref_%u_%u", NG_PARAM2(inst), NG_PARAM3(inst));
      ng_value_t ref_value = ng_reference(var, NG_STRING(name));
      vm_push(thread, ref_value);
      break;
    }
    case OP_PUSH_INDEXREF: {
      ng_value_t index = _vm_pop(thread);
      ng_value_t table = _vm_pop(thread);
      NG_ASSERT(table.type == NGDictionary);
      ng_value_t* var = find_value(table, ng_str(index));
      NG_ASSERT(var != 0 && "Variable not found");
      const char* name = cstr_format("indexref_ref_%s", ng_str(index));
      ng_value_t ref_value = ng_reference(var, NG_STRING(name));
      vm_push(thread, ref_value);
      break;
    }
    case OP_ADD_LOCAL: {
      ng_value_t* local1 = &thread->closure->locals.data[NG_PARAM2(inst)];
      ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      if(local1->type == NGInteger || local1->type == NGNull) {
          int step = (v.type == NGFloat) ? (int)ng_flt(v) : ng_int(v);
          int base = (local1->type == NGNull) ? 0 : ng_int(*local1);
          *local1 = ng_integer(base + step);
      } else {
          ng_value_t old = *local1;
          vm_math(thread, 0x38, old, v);
          *local1 = _vm_pop(thread);
      }
      break;
    }
    case OP_FCALL:
    case OP_CALL: {
      ng_value_t v_func = _vm_pop(thread);
      uint32_t num_params = NG_PARAM3(inst);

      if (v_func.type == NGNatFunction) {
          closure->pc--;
          uint32_t params_pushed = NG_PARAM3(inst);
          thread->closure->func->insts.data[thread->closure->pc-1] = OP_NOP;
          uint32_t new_opcode = (NG_OP(inst) == OP_FCALL) ? OP_FCALL_NATIVE : OP_CALL_NATIVE;
          new_opcode |= (params_pushed << 0x17);
          new_opcode |= (v_func.value.integer << 7);
          thread->closure->func->insts.data[thread->closure->pc] = new_opcode;
          continue;
      } else if (v_func.type == NGClosure) {
          dink_func_closure_t* table_func = ng_func(v_func);

          ng_value_t this_val = table_func->table;
          if (this_val.type == NGNull ||
              (this_val.type == NGDictionary &&
              this_val.value.dictionary == thread->vm->root_table.value.dictionary)) {
              ng_value_t cur_this = closure->locals.data[0];
              if (cur_this.type == NGDictionary &&
                  cur_this.value.dictionary != thread->vm->root_table.value.dictionary) {
                  this_val = cur_this;
              } else {
                  this_val = table_func->table;
              }
          }

          ng_value_t saved_root_table1 = root_table1;
          ng_value_t saved_root_table2 = root_table2;

          ng_value_t lexical_table = table_func->enclosing_table.type != NGNull
            ? table_func->enclosing_table
            : table_func->table;

          int32_t result = call_func(thread, this_val, table_func, num_params,
                                    (NG_OP(inst) == OP_FCALL) ? 1 : 0, lexical_table);
          root_table1 = saved_root_table1;
          root_table2 = saved_root_table2;
          if (result < 0) return result;
      }
      break;
    }
    case OP_CALL_NATIVE:
    case OP_FCALL_NATIVE: {
      int nat_func_index = NG_PARAM1(inst) & 0xffff;
      dink_nat_func_t* nat_func = &state->vm.vm->nat_funcs.data[nat_func_index];
      int num_params = NG_PARAM3(inst) & 0x1ff;
      NG_ASSERT(nat_func->max_params==0x63 || (num_params >= nat_func->min_params && num_params <= nat_func->max_params));
      
      _vm_pop_n(thread, num_params);
      ng_log("%*s%.*s(", thread->callstack.count, "", (int)nat_func->name.size, nat_func->name.data);
      for (uint32_t i = 0; i < num_params; i++) {
        dump(vm_get(thread, i), 1);
        if(i!=num_params-1) {
          ng_log(",");
        }
      }
      ng_log(")\n");
      uint32_t count = thread->stack.count;
      int32_t num_returns = nat_func->func(thread, num_params);
      if(num_returns < 0) return -1;

      if(NG_OP(inst) == OP_FCALL_NATIVE && num_returns == 0) {
        vm_push_null(thread);
      }
      if(NG_OP(inst) == OP_CALL_NATIVE && num_returns != 0) {
        _vm_pop(thread);
      }
      NG_ASSERT(thread->stack.count == ((NG_OP(inst) == OP_CALL_NATIVE) ? count : count + 1));
      break;
    }
    case OP_NEW_TABLE: {
      if (NG_PARAM3(inst) == 0) {
        if (root_table1.type == NGNull) {
            root_table1 = closure->enclosing_table;
        }
        ng_value_t root_table3 = ng_dictionary(arena);
        ng_dict(root_table3)->parent_table = root_table1;
        root_table1 = root_table3;
        root_table2 = root_table3;
        vm_push(thread, root_table3);
      } else {
        ng_value_t value = _vm_peek(thread);
        if(value.type == NGDictionary) {
          root_table1 = value;
          root_table2 = value;
        } else {
          root_table1 = ng_null();
          root_table2 = root_table1;
        }
      }
      break;
    }
    case OP_NEW_ARRAY: {
        ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
        NG_ASSERT(v.type == NGInteger);
        int cnt = ng_int(v);
        ng_value_t value = ng_array(arena);
        ng_array_t *arr = ng_arr(value);
        for (int e = cnt - 1; e >= 0; e--) {
            ng_value_t item = _vm_pop(thread);
            ng_arr_insert(arena, arr, 0, item);
        }
        vm_push(thread, value);
        root_table1 = root_table2;
        break;
    }
    case OP_NEW_SLOT: {
      ng_value_t slot_value = _vm_pop(thread);
      ng_value_t table_value = _vm_pop(thread);
      NG_ASSERT(table_value.type == NGDictionary);
      ng_string_t key = ng_str(_vm_get_const(thread->closure->func, NG_PARAM3(inst)));
      vm_set(arena, table_value, key, slot_value);
      root_table1 = table_value;
      root_table2 = table_value;
      break;
    }
    case OP_NEW_THIS_SLOT: {
      ng_string_t key = ng_str(_vm_pop(thread));
      ng_value_t value = _vm_pop(thread);
      ng_value_t table = thread->closure->enclosing_table.type == NGDictionary
        ? thread->closure->enclosing_table
        : thread->vm->root_table;
      vm_set(arena, table, key, value);
      break;
    }
    case OP_STORE_ROOT: {
      ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      NG_ASSERT(v.type == NGString && "Invalid type for slot key");
      ng_value_t value = _vm_pop(thread);
      ng_string_t key = ng_str(v);
      ng_log("Storing root variable: \"%.*s\" = ", (int)key.size, key.data);
      dump(value, 1);
      ng_log("\n");
      vm_set(arena, thread->vm->root_table, key, value);
      break;
    }
    case OP_STORE_UPVAR: {
      dink_func_closure_t* closure2 = vm_get_closure(thread, NG_PARAM2(inst));
      ng_value_t value = _vm_pop(thread);
      ng_log("Storing upvar: %d = ", NG_PARAM3(inst));
      dump(value, 1);
      ng_log("\n");
      ng_value_t* ref_v = &closure2->locals.data[NG_PARAM3(inst)];
      ref_v->type = value.type;
      ref_v->value = value.value;
      break;
    }
    case OP_STORE_VAR: {
        ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
        ng_string_t var_key = ng_str(v);
        ng_value_t value = _vm_pop(thread);
        ng_value_t cur_this = thread->closure->locals.data[0];

        ng_value_t target_table = ng_null();
        ng_value_t t = cur_this;
        while (t.type == NGDictionary) {
            if (ng_dict_get_ref(ng_dict(t), var_key)) {
                target_table = t;
                break;
            }
            ng_dictionary_t* d = ng_dict(t);
            if (d->delegate_table.type == NGDictionary) {
                if (ng_dict_get_ref(ng_dict(d->delegate_table), var_key)) {
                    target_table = d->delegate_table;
                    break;
                }
            }
            t = d->parent_table;
        }

        if (target_table.type == NGDictionary) {
            ng_dict_set(arena, ng_dict(target_table), var_key, value);
        } else {
            ng_value_t target = (cur_this.type == NGDictionary) ? cur_this : thread->vm->root_table;
            vm_set(arena, target, var_key, value);
        }
        break;
    }
    case OP_PUSH_UPVAR: {
      dink_func_closure_t* closure2 = vm_get_closure(thread, NG_PARAM2(inst));
      NG_ASSERT(NG_PARAM3(inst) < closure2->locals.count);
      vm_push(thread, closure2->locals.data[NG_PARAM3(inst)]);
      break;
    }
    case OP_STORE_LOCAL: {
      ng_value_t value = _vm_pop(thread);
      thread->closure->locals.data[NG_PARAM3(inst)] = value;
      ng_log("Storing local: %d = ", NG_PARAM3(inst));
      dump(thread->closure->locals.data[NG_PARAM3(inst)], 1);
      ng_log("\n");
      break;
    }
    case OP_SET_LOCAL: {
      thread->closure->locals.data[NG_PARAM2(inst)] = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      ng_log("Setting local: %d = ", NG_PARAM2(inst));
      dump(thread->closure->locals.data[NG_PARAM2(inst)], 1);
      ng_log("\n");
      break;
    }
    case OP_NULL_LOCAL: {
      thread->closure->locals.data[NG_PARAM3(inst)] = ng_null();
      ng_log("Nulling local: %d = ", NG_PARAM3(inst));
      dump(thread->closure->locals.data[NG_PARAM3(inst)], 1);
      ng_log("\n");
      break;
    }
    case OP_DUP_TOP: {
      vm_push(thread, vm_get(thread, -1));
      break;
    }
    case OP_PUSH_NULL: {
      vm_push(thread, ng_null());
      break;
    }
    case OP_PUSH_GLOBAL: {
      ng_value_t global_name_const = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      NG_ASSERT(global_name_const.type == NGString && "Invalid type for global name");
      ng_string_t global_name = ng_str(global_name_const);
      ng_value_t* global_value = find_value(root_table1, global_name);
      if(global_value == 0) {
        global_value = find_value(thread->vm->root_table, global_name);
      }
      if(global_value == 0) {
        printf("Global not found: %.*s\n", (int)global_name.size, global_name.data);
      }
      NG_ASSERT(global_value && "Global not found");
      vm_push(thread, *global_value);
      break;
    }
    case OP_RETURN: {
      ng_value_t retval = ng_null();
      if (closure->expect_return && thread->stack.count > frame_base) {
          retval = _vm_pop(thread);
      }
      thread->stack.count = frame_base;
      if (closure->expect_return) {
          vm_push(thread, retval);
      }
      if(thread->state==RUNNING && thread->callstack.count==0) {
        vm_die_thread(thread);
      }
      return 0;
    }
    case OP_POP: {
      _vm_pop_n(thread, NG_PARAM3(inst));
      break;
    }
    case OP_JUMP_TOPTRUE: {
      ng_value_t cond = _vm_stack(thread, -1);
      int jumpAmount = _vm_get_jump_amount(inst);
      if (is_true(cond)) {
        thread->closure->pc += jumpAmount;
      }
      break;
    }
    case OP_JUMP_TOPFALSE: {
      ng_value_t cond = _vm_stack(thread, -1);
      int jumpAmount = _vm_get_jump_amount(inst);
      if (!is_true(cond)) {
        thread->closure->pc += jumpAmount;
      }
      break;
    }
    case OP_JUMP:{
      ng_log(" goto %d\n", thread->closure->pc + _vm_get_jump_amount(inst));
      int jumpAmount = _vm_get_jump_amount(inst);
      thread->closure->pc += jumpAmount;
      break;
    }
    case OP_JUMP_FALSE: {
      ng_value_t cond = _vm_pop(thread);
      ng_log("if !");
      dump(cond, 1);
      ng_log(" goto %d\n", thread->closure->pc + _vm_get_jump_amount(inst));
      int jump_amount = _vm_get_jump_amount(inst);
      if (!is_true(cond)) {
        thread->closure->pc += jump_amount;
      }
      break;
    }
    case OP_JUMP_TRUE: {
      ng_value_t cond = _vm_pop(thread);
      ng_log("if ");
      dump(cond, 1);
      ng_log(" goto %d\n", thread->closure->pc + _vm_get_jump_amount(inst));
      int jump_amount = _vm_get_jump_amount(inst);
      if(is_true(cond)) {
        thread->closure->pc += jump_amount;
      }
      
      break;
    }
    case OP_INDEX: {
      uint32_t flags   = NG_PARAM1(inst) & 0xFFFF;
      ng_value_t index = ((flags >> 1) & 1) ? _vm_get_const(thread->closure->func, NG_PARAM3(inst)) : _vm_pop(thread);
      ng_value_t value = _vm_pop(thread);

      if (value.type == NGDictionary && index.type == NGString) {
          ng_string_t key = ng_str(index);

          ng_value_t null_value = ng_null();
          ng_value_t* val = 0;
          if ((flags & 1) == 0) {
              val = find_value(value, key);
              if (!val) {
                  ng_log("Can't find index %.*s\n", (int)key.size, key.data);
                  vm_push(thread, ng_null());
                  break;
              }
          } else {
              val = find_raw_value(value, key);
          }
          if (val == 0) {
              val = &null_value;
          }
          ng_log("OP_INDEX: value type %d, index type %d, key '%.*s', found value type %d\n", value.type, index.type, (int)key.size, key.data, val->type);
          dump(*val, 1);

          vm_push(thread, *val);
          break;

      } else if (value.type == NGDictionary && index.type == NGNull) {
          vm_push_null(thread);
      } else if (value.type == NGArray && index.type == NGInteger) {
          ng_array_t *arr = ng_arr(value);
          int idx = ng_int(index);
          if (idx < 0 || idx >= arr->size) {
              vm_push_null(thread);
          } else {
              vm_push(thread, ng_arr_v(arr, idx));
          }
      } else if (value.type == NGString && index.type == NGInteger) {
          ng_string_t arr = ng_str(value);
          int idx = ng_int(index);
          NG_ASSERT(idx >= 0 && "Array index out of bounds");
          NG_ASSERT((idx < arr.size) && "Array index out of bounds");
          vm_push(thread, ng_integer(arr.data[idx]));
      } else if (value.type == NGPoint && index.type == NGString) {
          ng_string_t key = ng_str(index);
          char* slot_key = to_cstr(key);
          ng_point_t point = ng_pt(value);
          if (!strcmp(slot_key, "x")) {
              vm_push(thread, ng_float(point.x));
          } else if (!strcmp(slot_key, "y")) {
              vm_push(thread, ng_float(point.y));
          } else {
              NG_ASSERT(0 && "Invalid key for POINT");
          }
      } else if (value.type == NGNull) {
          vm_push(thread, value);
      } else {
          ng_log("index of non-table type %d key type %d\n", value.type, index.type);
          vm_push(thread, ng_null());
          ng_log("Invalid types for INDEX:\n");
          ng_log("Value: ");
          dump(value, 1);
          ng_log("\nIndex: ");
          dump(index, 1);
          ng_log("\n");
      }

      break;
  }
    case OP_STORE_INDEXED: {
      ng_value_t index = _vm_pop(thread);
      ng_value_t table_value = _vm_pop(thread);
      ng_value_t slot_value = (NG_PARAM3(inst) != 2) ? _vm_pop(thread) : ng_null();
      if(table_value.type == NGDictionary && index.type == NGString) {
          ng_string_t slot_key = ng_str(index);
          if(NG_PARAM3(inst) == 2) {
              ng_dict_rm(ng_dict(table_value), slot_key);
          } else {
              vm_set(arena, table_value, slot_key, slot_value);
          }
      } else if(table_value.type == NGArray && index.type == NGInteger) {
          ng_array_t *arr = ng_arr(table_value);
          ng_arr_set_v(arr, ng_int(index), slot_value);
      } else if(table_value.type == NGNull) {
      }
      break;
    }
    case OP_ITERATE: {
      int index_slot = NG_PARAM3(inst) & 0x3F;
      NG_ASSERT(thread->closure->locals.data[index_slot].type == NGInteger && "Invalid type for ITERATE counter");
      int n = ng_int(thread->closure->locals.data[index_slot]);
      ng_value_t value = _vm_peek(thread);
      if(value.type == NGArray) {
          ng_array_t *arr = ng_arr(value);
          uint32_t count = ng_arr_count(arr);
          if(n < count) {
              thread->closure->locals.data[index_slot].value.integer += 1;
              vm_push(thread, ng_arr_v(arr, n));
          } else {
            thread->closure->locals.data[index_slot].value.integer = 0;
              _vm_pop(thread);
              int jumpAmount = _vm_get_jump_amount(inst);
              thread->closure->pc += jumpAmount;
          }
      } else if(value.type == NGDictionary) {
          ng_dictionary_t *dict = ng_dict(value);
          ng_string_t key = ng_dict_get_key(dict, n);
          if(key.size) {
              thread->closure->locals.data[index_slot].value.integer += 1;
              vm_push(thread, ng_string(arena, (const uint8_t*)key.data, (uint32_t)key.size));
          } else {
              _vm_pop(thread);
              int jumpAmount = _vm_get_jump_amount(inst);
              thread->closure->pc += jumpAmount;
          }
      } else if(value.type == NGNull) {
          _vm_pop(thread);
          int jumpAmount = _vm_get_jump_amount(inst);
          thread->closure->pc += jumpAmount;
      } else {
          NG_ASSERT(0 && "Invalid type for array in ITERATE");
      }
      break;
  }
    case OP_ITERATEKV: {
      int index_slot = NG_PARAM3(inst) & 0x3F;
      int n = ng_int(thread->closure->locals.data[index_slot]);
      ng_value_t value = _vm_peek(thread);
      if(value.type == NGDictionary) {
          ng_dictionary_t *table = ng_dict(value);
          ng_string_t key = ng_dict_get_key(table, n);
          if(key.size) {
              thread->closure->locals.data[index_slot] = ng_integer(n + 1);  // ← only on success
              ng_value_t val = ng_dict_get(table, key);
              vm_push(thread, val);
              vm_push(thread, ng_string(arena, (const uint8_t*)key.data, (uint32_t)key.size));
          } else {
              _vm_pop(thread);
              thread->closure->pc += _vm_get_jump_amount(inst);
          }
      } else if(value.type == NGArray) {
          ng_array_t *arr = ng_arr(value);
          if(n < ng_arr_count(arr)) {
              thread->closure->locals.data[index_slot] = ng_integer(n + 1);
              vm_push(thread, ng_arr_v(arr, n));
              vm_push(thread, ng_integer(n));
          } else {
              thread->closure->locals.data[index_slot].value.integer = 0;
              _vm_pop(thread);
              thread->closure->pc += _vm_get_jump_amount(inst);
          }
      } else if(value.type == NGNull) {
          _vm_pop(thread);  // ← NULL must also pop, same as ITERATE
          thread->closure->pc += _vm_get_jump_amount(inst);
      } else {
          NG_ASSERT(0 && "Invalid type for table in ITERATEKV");
      }
      break;
  }
    case OP_UNOT: {
      ng_value_t a = _vm_pop(thread);
      // ng_log(" !");
      // dump(a,1);
      vm_push(thread, ng_integer(is_true(a) ? 0 : 1));
      break;
    }
    case OP_UMINUS: {
      ng_value_t a = _vm_pop(thread);
      // ng_log(" -");
      // dump(a,1);
      if(a.type == NGFloat) {
        vm_push(thread, ng_float(-to_float(a)));
      } else if(a.type == NGInteger) {
        vm_push(thread, ng_integer(-ng_int(a)));
      } else {
        NG_ASSERT(0 && "Invalid type for UMINUS");
      }
      break;
    }
    case OP_MATH: {
      ng_value_t b = _vm_pop(thread);
      ng_value_t a = _vm_pop(thread);
      vm_math(thread, NG_PARAM3(inst), a, b);
      break;
    }
    case OP_MATH_REF: {
      ng_value_t c = _vm_pop(thread);
      ng_value_t* a;
      ng_string_t name;
      ng_value_t null = ng_null();

      if(c.type == NGReference) {
        a = c.value.ref_value.value;
        name = c.value.ref_value.name;
      } else {
        a = &null;
      }
      ng_value_t* b;
      ng_value_t temp = ng_null();
      if (NG_PARAM3(inst) == 0x1ff) {
        temp = _vm_pop(thread);
        b = &temp;
      } else {
        b = &thread->closure->func->consts.data[NG_PARAM3(inst)];
      }

      // TODO: check this
      // ng_log("%.*s", name.size, name.data);
      vm_math_ref(thread, NG_PARAM2(inst), a, b);
      break;
    }
    case OP_INC_REF: {
      ng_value_t c = _vm_pop(thread);

      NG_ASSERT(c.type == NGReference);
      ng_value_t* a = c.value.ref_value.value;
      ng_value_t b = ng_integer(NG_PARAM3(inst));
      vm_math_ref(thread, 0x2b, a, &b); // +
      break;
    }
    case OP_DEC_REF: {
      ng_value_t c = _vm_pop(thread);

      NG_ASSERT(c.type == NGReference);
      ng_value_t* a = c.value.ref_value.value;
      ng_value_t b = ng_integer(NG_PARAM3(inst));
      vm_math_ref(thread, 0x2d, a, &b); // -
      break;
    }
    case OP_PUSH_FUNCTION: {
      ng_string_t slot_str_key = ng_str(_vm_get_const(thread->closure->func, NG_PARAM3(inst)));
      char* slot_key = to_cstr(slot_str_key);
      dink_func_t *func2 = dink_get_func(thread->vm->dink, thread->closure->func->script_name, 0, slot_key);
      dink_func_closure_t* closure2 = vm_closure(thread->vm->arena, func2, closure, root_table1);
      vm_push(thread, ng_function(closure2));
      break;
    }
    case OP_TERNARY: {
      ng_value_t cond = _vm_pop(thread);
      int8_t tv = (int8_t)(NG_PARAM3(inst) - 0x80);
      int8_t fv = (int8_t)(NG_PARAM2(inst) - 0x80);
      vm_push(thread, ng_integer(is_true(cond) ? tv : fv));
      break;
    }
    default: {
      ng_log("Opcode not implemented: 0x%X\n", NG_OP(inst));
      NG_ASSERT(0 && "opcode not implemented");
    }
    }
  }
  if((!thread->closure || (thread->closure->pc >= thread->closure->func->insts.count)) && (thread->callstack.count==0)) {
    vm_die_thread(thread);
  } else if((thread->closure->pc >= thread->closure->func->insts.count) && (thread->callstack.count>0)) {
    thread->closure = thread->callstack.data[--thread->callstack.count];
  }
  return 0;
}

static uint32_t _vm_thread_slot(void) {
  for (uint32_t i = 0; i < state->vm.vm->threads.count; i++) {
    if(state->vm.vm->threads.data[i].state == DEAD) {
      return i;
    }
  }
  return state->vm.vm->threads.count;
}

static dink_thread_t* vm_new_thread(void) {
  uint32_t slot = _vm_thread_slot();
  NG_ASSERT(slot < MAX_THREADS && "Thread limit reached");
  NG_ASSERT(state->vm.thread_id.next_id < state->vm.thread_id.end);
  dink_thread_t* thread = &state->vm.vm->threads.data[slot];
  if(slot == state->vm.vm->threads.count) {
    state->vm.vm->threads.count++;
  }
  memset(thread, 0, sizeof(dink_thread_t));
  thread->vm = state->vm.vm;
  thread->pauseable = 1;
  thread->state = RUNNING;
  thread->id = state->vm.thread_id.next_id;
  state->vm.thread_id.next_id++;
  return thread;
}

static void vm_run_with_args(dink_func_closure_t *closure, ...) {
  va_list args;
  ng_value_t* v;
  va_start(args, closure);
  dink_func_closure_t* cloned_closure = clone_closure(state->vm.vm->arena, closure);
  int i = 0;
  while((v = va_arg(args, ng_value_t*))) {
    cloned_closure->locals.data[i] = *v;
    i++;
  }
  va_end(args);
  vm_run_function(state->vm.vm->arena, vm_new_thread(), cloned_closure);
}

static void vm_run_with_args2(ng_string_t name, ...) {
  dink_thread_t* t = vm_new_thread();
  va_list args;
  va_start(args, name);
  ng_value_t* table = va_arg(args, ng_value_t*);
  ng_value_t v_closure = ng_dict_get(ng_dict(*table), name);
  ng_value_t* v = &v_closure;
  dink_func_closure_t* closure;
  if(v->type != NGNull) {
    closure = ng_func(*v);
  } else {
    closure = _vm_find_table_func(t, name);
  }
  va_end(args);
  if(!closure) {
    t->state = DEAD;
    return;
  }
  va_start(args, name);
  int i = 0;
  dink_func_closure_t* cloned_closure = clone_closure(state->vm.vm->arena, closure);
  while((v = va_arg(args, ng_value_t*))) {
    cloned_closure->locals.data[i] = *v;
    i++;
  }
  va_end(args);
  vm_run_function(state->vm.vm->arena, t, cloned_closure);
}

static ng_value_t vm_run_func_with_args(ng_string_t name, ...) {
  dink_thread_t* t = vm_new_thread();
  va_list args;
  va_start(args, name);
  ng_value_t* table = va_arg(args, ng_value_t*);
  ng_value_t v_closure = ng_dict_get(ng_dict(*table), name);
  ng_value_t* v = &v_closure;
  dink_func_closure_t* closure;
  if(v->type != NGNull) {
    closure = ng_func(*v);
  } else {
    closure = _vm_find_table_func(t, name);
  }
  va_end(args);
  if(!closure) {
    t->state = DEAD;
    return ng_null();
  }
  va_start(args, name);
  int i = 0;
  dink_func_closure_t* cloned_closure = clone_closure(state->vm.vm->arena, closure);
  while((v = va_arg(args, ng_value_t*))) {
    cloned_closure->locals.data[i] = *v;
    i++;
  }
  va_end(args);
  vm_run_function(state->vm.vm->arena, t, cloned_closure);
  return vm_get(t, 0);
}

static dink_thread_t* vm_get_thread(uint32_t id) {
  if(id >= state->vm.thread_id.start && id < state->vm.thread_id.next_id) {
    for (uint32_t i = 0; i < state->vm.vm->threads.count; i++) {
      dink_thread_t* thread = &state->vm.vm->threads.data[i];
      if(thread->id == id) {
        return thread;
      }
    }
  }
  return 0;
}

static void vm_run_threads(float frame_time_s) {
  for (size_t i = 0; i < state->vm.vm->threads.count; i++) {
    dink_thread_t* thread = &state->vm.vm->threads.data[i];
    if(thread->dying) {
      vm_die_thread(thread);
      continue;
    }
    // if(thread->paused && thread->state == RUNNING) {
    //     thread->state = PAUSED;
    // }
    if(thread->state == PAUSED) {
        if(thread->break_kind == BK_TIME) {
          thread->break_time -= frame_time_s;
          if(thread->break_time <= 0.0f) {
            thread->break_kind = BK_NONE;
            thread->break_time = 0.f;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_FRAMES) {
          thread->break_frames -= 1;
          if(thread->break_frames <= 0) {
            thread->break_kind = BK_NONE;
            thread->break_frames = 0;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_RUNNING) {
          dink_thread_t* t = vm_get_thread(thread->break_id);
          if(!t || t->state == DEAD) {
            thread->break_kind = BK_NONE;
            thread->break_id = 0;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_ANIMATING) {
          if(!obj_animation_playing(vm_entity_from_value(thread->break_object), ng_str(thread->break_object2))) {
            thread->break_kind = BK_NONE;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_YACKING) {
          thread->break_kind = BK_NONE;
          thread->state = RUNNING;
        } else if(thread->break_kind == BK_CAMERA) {
          if(!scene_is_camera_moving()) {
            thread->break_kind = BK_NONE;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_TALKING) {
          if(!is_talking(vm_entity_from_value(thread->break_object))) {
            thread->break_kind = BK_NONE;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_CUTSCENE) {
          if(state->game.cutscene_id == 0) {
            thread->break_kind = BK_NONE;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_WALKING) {
          entity_t * e = vm_entity_from_value(thread->break_object);
          if(e && !e->walking_flag) {
            thread->break_kind = BK_NONE;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_UNTIL_EVENT) {
          thread->break_time -= frame_time_s;
          if(thread->break_time <= 0.0f) {
            thread->break_kind = BK_NONE;
            // timeout, so we just continue
            thread->break_time = 0.f;
            thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_INPUT_OFF) {
          if(state->game.input_state & 2) {
            thread->break_kind = BK_NONE;
            thread->state = RUNNING;
          }
        } else if(!thread->paused) {
          thread->break_kind = BK_NONE;
          thread->state = RUNNING;
        }
    } else if(thread->state == RUNNING) {
        vm_run_function(state->vm.vm->arena, thread, thread->closure);
    }
  }
}

static void vm_dump_callstack(dink_thread_t* t) {
  printf("Callstack:\n");
  if(!t->callstack.count) return;
  int i = t->callstack.count - 1;
  int line_index = 0;
  for(; i >= 0; i--) {
    const dink_func_closure_t* closure = t->callstack.data[i];
    if (!closure) {
      continue;
    }
    const line_info_t* line = &closure->func->line_infos.data[line_index];
    if(closure->pc > line->to) {
      line = &closure->func->line_infos.data[++line_index];
    }
    printf("  %s @ %s(%d) pc: %d\n", closure->func->name, closure->func->script_name, line->line, closure->pc);
  }
}

static uint8_t vm_thread_is_running(uint32_t id) {
  dink_thread_t* t = vm_get_thread(id);
  return t && t->state == RUNNING;
}

static entity_t* vm_get_entity_by_key(ng_string_t key) {
  for (size_t i = 0; i < state->entities.count; i++) {
    entity_t* e = &state->entities.data[i];
    if(str_equals(e->key, key)) {
      return e;
    }
  }
  return 0;
}

static entity_t* vm_get_entity_by_id(uint32_t id) {
  for (size_t i = 0; i < state->entities.count; i++) {
    entity_t* e = &state->entities.data[i];
    if(e->id == id) {
      return e;
    }
  }
  return 0;
}

static ng_pack_data str_to_packdata(ng_string_t str) {
    ng_pack_data data;
    data.data = (uint8_t*)str.data;
    data.size = str.size;
    return data;
}

static uint32_t vm_exec_string_in_thread(ng_string_t code) {
  if(code.size == 0) return 0;

  size_t hash = ng_hash_bytes(code.data, code.size, ng_hash_seed);
  exec_code_cache_t* cache_entry = ng_hmgetp_null(state->vm.exec_code, hash);
  char* uid = 0;

  if(!cache_entry) 
  {
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    
    ng_pack_data bytecode = compile_script_to_bytecode(state->arena, NG_STRING("temp.dinky"), str_to_packdata(code));
    dink_t *dink = dink_parse(state->arena, bytecode);
    uint32_t index = state->vm.vm->dink->funcs.count;
    for (uint32_t i = 0; i < dink->funcs.count; i++) {
      NG_ASSERT(state->vm.vm->dink->funcs.count < MAX_FUNCS);
      state->vm.vm->dink->funcs.data[state->vm.vm->dink->funcs.count] = dink->funcs.data[i];
      state->vm.vm->dink->funcs.count++;
    }
    ng_hmput(state->vm.exec_code, hash, state->vm.vm->dink->funcs.data[index].uid);
    cache_entry = ng_hmgetp_null(state->vm.exec_code, hash);
    uid = dink->funcs.data[0].uid;

    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = timespec_diff_ns(t1, t0);

    printf("Exec code time: %d ms\n", (int)(ns/1000000));
  } else {
    uid = cache_entry->value;
  }
  
  dink_func_t* f = dink_get_func(state->vm.vm->dink, 0, 0, uid);
  dink_thread_t *thread = vm_new_thread();
  thread->state = RUNNING;
  
  vm_run_function(state->arena, thread, vm_closure(state->arena, f, 0, thread->vm->root_table));

  return thread->id;
}

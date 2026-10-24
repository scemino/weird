static int32_t vm_exec(dink_thread_t *thread, dink_func_closure_t *closure);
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
  dumpf(stdout, value, type);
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

static int _vm_get_jump_amount(uint32_t inst) {
  return (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
}

static dink_func_t *dink_get_func(dink_t *dink, const char *filename, const char *name, ng_string_t uid) {
  for (uint32_t i = 0; i < dink->funcs.count; i++) {
      NG_ASSERT(i < dink->funcs.count);
      dink_func_t* func = &dink->funcs.data[i];
    if ((filename == 0 || !strcmp(func->script_name, filename)) &&
        (name == 0 || !strcmp(func->name, name)) &&
        (uid.size == 0 || str_cequals(uid, func->uid))) {
      return func;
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
  clone->is_clone = 1;
  clone->expect_return = original_func->expect_return;
	clone->func = original_func->func;
	clone->parent_closure = original_func->parent_closure;
  clone->pc = 0;
  clone->table = original_func->table;
  clone->enclosing_table = original_func->enclosing_table;
  clone->locals.count = clone->func->local_count;
  for (uint32_t i = 0; i < MAX_LOCALS; i++) {
    clone->locals.data[i] = ng_null();
  }
  return clone;
}

static int32_t vm_call_func(dink_thread_t *thread, ng_value_t table, dink_func_closure_t *original_closure, uint32_t num_params, uint32_t expect_return) {
  NG_ASSERT(thread->callstack.count < MAX_CALLSTACK && "Callstack limit reached");

  if(!thread->closure)
    thread->closure = original_closure;
    
  NG_ASSERT(thread->closure && "Closure not found");
  
  ng_value_t this_table = table.type != NGNull ? table : original_closure->table;
  NG_ASSERT(this_table.type == NGDictionary);
  dink_func_closure_t* closure = clone_closure(state->vm.vm->arena, original_closure);
  closure->expect_return = expect_return;
  closure->table = this_table;
  closure->enclosing_table = original_closure->enclosing_table;
  thread->callstack.data[thread->callstack.count] = closure;
  thread->callstack.count++;

  closure->locals.data[0] = this_table;
  uint32_t n = num_params < original_closure->func->param_count ? num_params : original_closure->func->param_count;
  NG_ASSERT(n <= MAX_LOCALS);
  for (int32_t k = (int32_t)n - 1; k >= 0; k--) {
    closure->locals.data[1 + k] = _vm_pop(thread);
  }

  // handle default parameters
  uint32_t n_params  = original_closure->func->param_count;
  uint32_t n_default = original_closure->func->param_defaults.count;
  for (uint32_t pi = num_params; pi < n_params; pi++) {
    uint32_t di = pi - (n_params - n_default);
    ng_value_t val = ng_null();
    if (di < n_default) {
      int32_t def_idx = (int32_t)original_closure->func->param_defaults.data[di];
      if (def_idx >= 0) {
        val = _vm_get_const(original_closure->func, def_idx);
      }
    }
    NG_ASSERT(1 + pi < MAX_LOCALS);
    closure->locals.data[1 + pi] = val;
  }

  return 0xcd;
}

static dink_func_closure_t* vm_closure(arena_t *arena, dink_func_t* func, dink_func_closure_t* parent_closure, ng_value_t table) {
  dink_func_closure_t* closure = ARENA_ALLOC(arena, dink_func_closure_t);
  closure->is_clone = 0;
  closure->func = func;
  closure->parent_closure = parent_closure;
  closure->pc = 0;
  closure->locals.count = func->local_count;
  for (uint32_t i = 0; i < MAX_LOCALS; i++) {
    closure->locals.data[i] = ng_null();
  }
  closure->table = table;
  closure->enclosing_table = ng_null();
  return closure;
}

static dink_func_closure_t* vm_get_closure(dink_func_closure_t* closure, uint32_t index) {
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

#endif

static void vm_math(dink_thread_t* thread, uint8_t opcode, ng_value_t a, ng_value_t b) {
  switch (opcode) {
  case 0x38: { // ADD
    if(a.type == NGInteger && b.type == NGInteger) {
      vm_push(thread, ng_integer(a.value.integer + b.value.integer));
    } else if(a.type == NGString && b.type == NGString) {
      uint32_t size = a.value.string->size + b.value.string->size;
      uint8_t* data = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, size);
      memcpy(data, a.value.string->data, a.value.string->size);
      memcpy(data + a.value.string->size, b.value.string->data, b.value.string->size);
      vm_push(thread, ng_string(thread->vm->arena, data, size));
    } else if(a.type == NGString) {
        if(b.type == NGInteger) {
            uint32_t size = a.value.string->size + 11;
            uint8_t* data = ARENA_ALLOC_ARRAY(thread->vm->arena, uint8_t, size);
            int len = snprintf((char*)data + a.value.string->size, 11, "%d", b.value.integer);
            memcpy(data, a.value.string->data, a.value.string->size);
            vm_push(thread, ng_string(thread->vm->arena, data, a.value.string->size + (uint32_t)len));
        } else if(b.type == NGNull) {
            ng_string_t str_a = ng_str(a);
            ng_string_t result = str_format(state->arena, "%.*s(null)", (int)str_a.size, str_a.data);
            vm_push(thread, ng_string(state->arena, result.data, result.size));
        } else {
            NG_ASSERT(0);
        }
    } else if(a.type == NGFloat || b.type == NGFloat) {
      float af = to_float(a);
      float bf = to_float(b);
      vm_push(thread, ng_float(af + bf));
    } else if(a.type == NGPoint || b.type == NGPoint) {
      ng_point_t pa = ng_pt(a);
      ng_point_t pb = ng_pt(b);
      if(b.type == NGPoint) {
        pb =  ng_pt(b);
      } else {
        float v = to_float(b);;
        pb = (ng_point_t){v, v};
      }
      vm_push(thread, ng_point(pa.x + pb.x, pa.y + pb.y));
    } else if(a.type == NGNull || b.type == NGNull) {
      vm_push(thread, (a.type == NGNull)? b : a);
    } else {
      NG_ASSERT(0 && "Invalid types for ADD");
    }
    break;
  }
  case 0x39: { // SUB
    if(a.type == NGInteger && b.type == NGInteger) {
      vm_push(thread, ng_integer(ng_int(a) - ng_int(b)));
    } else if(a.type == NGInteger && b.type == NGNull) {
      vm_push(thread, a);
    } else if(a.type == NGFloat || b.type == NGFloat) {
      float af = to_float(a);
      float bf = to_float(b);
      vm_push(thread, ng_float(af - bf));
    } else if(a.type == NGPoint) {
      ng_point_t pa = ng_pt(a);
      ng_point_t pb;
      if(b.type == NGPoint) {
        pb =  ng_pt(b);
      } else {
        float v = to_float(b);;
        pb = (ng_point_t){v, v};
      }
      vm_push(thread, ng_point(pa.x - pb.x, pa.y - pb.y));
    } else {
      NG_ASSERT(0 && "Invalid types for SUB");
    }
    break;
  }
  case 0x3A: { // MUL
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
  case 0x3F: { // equals
    vm_push(thread, ng_integer(ng_compare(a, b)));
    break;
  }
  case 0x40: { // not equals
    vm_push(thread, ng_integer(ng_compare(a, b) == 0 ? 1 : 0));
    break;
  }
  case 0x41: { // < 
    vm_push(thread, ng_integer(ng_lower(a, b)));
    break;
  }
  case 0x42: { // >
    vm_push(thread, ng_integer(ng_greater(a, b)));
    break;
  }
  case 0x43: { // <=
    vm_push(thread, ng_integer(ng_lower_or_equals(a, b)));
    break;
  }
  case 0x44: { // >=
    vm_push(thread, ng_integer(ng_greater_or_equals(a, b)));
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
    if(b.type == NGDictionary) {
      if(a.type == NGString) {
        ng_dictionary_t *table = ng_dict(b);
        ng_string_t str_key = ng_str(a);
        ng_value_t slot_value = ng_dict_get(table, str_key);
        vm_push(thread, ng_integer((slot_value.type != NGNull) ? 1 : 0));
      } else if(a.type == NGInteger) {
        ng_dictionary_t *table = ng_dict(b);
        int index = ng_int(a);
        ng_string_t slot_key = ng_dict_get_key(table, index);
        ng_value_t slot_value = ng_dict_get(table, slot_key);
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
      vm_push(thread, ng_integer(found ? 1 : 0));
    } else if(b.type == NGNull) {
      vm_push(thread, ng_integer(0));
    } else if(b.type == NGString) {
      ng_string_t str_value = ng_str(b);
      NG_ASSERT(a.type == NGString && "IN operation with string only supports string keys");
      ng_string_t str_key = ng_str(a);
      if(strstr((const char*)str_value.data, (const char*)str_key.data)) {
        vm_push(thread, ng_integer(1));
      } else {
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
        vm_push(thread, ng_integer(a->value.integer += b->value.integer));
      } else if(a->type == NGFloat && b->type == NGFloat) {
        vm_push(thread, ng_float(a->value.fvalue += b->value.fvalue));
      } else if(a->type == NGFloat && b->type == NGInteger) {
        vm_push(thread, ng_float(a->value.fvalue += b->value.integer));
      } else if(a->type == NGInteger && b->type == NGFloat) {
        a->type = NGFloat;
        a->value.fvalue = (float)a->value.integer + b->value.fvalue;
        vm_push(thread, *a);
      } else if(a->type == NGString && b->type == NGString) {
        ng_string_t s = str_append(thread->vm->arena, ng_str(*a), ng_str(*b));
        a->value = ng_string(thread->vm->arena, s.data, s.size).value;
        vm_push(thread, *a);
      } else if(a->type == NGPoint && b->type == NGPoint) {
        a->value.point.x += b->value.point.x;
        a->value.point.y += b->value.point.y;
        vm_push(thread, *a);
      } else {
        NG_ASSERT(0 && "Invalid types for ADD");
      }
    break;
    case 0x2d: // sub
     if(a->type == NGInteger && b->type == NGInteger) {
        vm_push(thread, ng_integer(a->value.integer -= b->value.integer));
      } else if(a->type == NGFloat && b->type == NGFloat) {
        vm_push(thread, ng_float(a->value.fvalue -= b->value.fvalue));
      } else if(a->type == NGFloat && b->type == NGInteger) {
        vm_push(thread, ng_float(a->value.fvalue -= b->value.integer));
      } else if(a->type == NGInteger && b->type == NGFloat) {
        a->type = NGFloat;
        a->value.fvalue = (float)a->value.integer - b->value.fvalue;
        vm_push(thread, *a);
      } else if(a->type == NGPoint && b->type == NGPoint) {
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
    case '*': // mul
      if(a->type == NGInteger && b->type == NGInteger) {
        vm_push(thread, ng_integer(a->value.integer *= b->value.integer));
      } else if(a->type == NGFloat && b->type == NGFloat) {
        vm_push(thread, ng_float(a->value.fvalue *= b->value.fvalue));
      } else if(a->type == NGFloat && b->type == NGInteger) {
        vm_push(thread, ng_float(a->value.fvalue *= b->value.integer));
      } else if(a->type == NGInteger && b->type == NGFloat) {
        a->type = NGFloat;
        a->value.fvalue = (float)a->value.integer * b->value.fvalue;
        vm_push(thread, *a);
      } else {
        NG_ASSERT(0 && "Invalid types for MUL");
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
    var_value = ng_dict_get_ref(ng_dict(ng_dict(table)->delegate_table), key);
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

static void vm_thread_ended(uint32_t tid) {
  if (tid == state->game.cutscene_id) {
    state->game.cutscene_id = 0;
    vm_call_root_func(NG_STRING("_endCutscene"), 0);
  }
}

static void vm_die_thread(dink_thread_t* t) {
  t->state = THREAD_DEAD;
  vm_thread_ended(t->id);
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
    if(!strcmp(closure->func->name, "lamda")) {
      printf("  uid_%s @ %s(%d)\n", closure->func->uid, closure->func->script_name, closure->pc);
    } else {
      printf("  %s @ %s(%d)\n", closure->func->name, closure->func->script_name, closure->pc);
    }
  }
}

static int32_t vm_exec(dink_thread_t *thread, dink_func_closure_t *closure) {
  NG_ASSERT(thread);
  NG_ASSERT(closure);
  NG_ASSERT(closure->is_clone);
  
  arena_t *arena = state->vm.vm->arena;

  ng_value_t this_table = closure->enclosing_table.type ? closure->enclosing_table : closure->table;
  //NG_ASSERT(this_table.type == NGDictionary);
  closure->enclosing_table = ng_null();
  ng_value_t pending_parent_table = ng_null();
  
  while (true) {
    if (thread->state == THREAD_PAUSED) return THREAD_PAUSED;

    NG_ASSERT(closure->pc < closure->func->insts.count);
    uint32_t inst = closure->func->insts.data[closure->pc++];
    int opcode = NG_OP(inst);
    NG_ASSERT(opcode >= 0 && opcode <= 0x36);

    switch (opcode) {
    case OP_NOP:
      break;
    case OP_PUSH_CONST: {
      ng_value_t v = _vm_get_const(closure->func, NG_PARAM3(inst));
      vm_push(thread, v);
      break;
    }
    case OP_PUSH_VAR: {
      ng_string_t var_name = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
      ng_value_t* var_value = find_value(this_table, var_name);
      if(var_value) {
        vm_push(thread, *var_value);
        break;
      }

      // fallback: native function lookup (only for a specific opcode range)
      if ((NG_OP(closure->func->insts.data[closure->pc]) - 0x17 > 1)) {
        fprintf(stderr, "Variable not found: %.*s in %s\n", (int)var_name.size, var_name.data, closure->func->name);
        vm_dump_callstack(thread);
        return THREAD_ERROR;
      }
        
      int nat_func = _vm_find_nat_func(var_name);
      if(nat_func < 0) {
        fprintf(stderr, "Variable not found: %.*s in %s\n", (int)var_name.size, var_name.data, closure->func->name);
        vm_dump_callstack(thread);
        return THREAD_ERROR;
      }
      
      vm_push(thread, ng_nat_function(nat_func));
      break;
    }
    case OP_PUSH_LOCAL: {
      NG_ASSERT(NG_PARAM3(inst) < MAX_LOCALS);
      ng_value_t local = closure->locals.data[NG_PARAM3(inst)];
      vm_push(thread, local);
      break;
    }
    case OP_PUSH_LOCALREF: {
      NG_ASSERT(NG_PARAM3(inst) < MAX_LOCALS);
      ng_value_t* local = &closure->locals.data[NG_PARAM3(inst)];
      ng_string_t name = str_format(state->arena, "local_ref_%u", NG_PARAM3(inst));
      ng_value_t ref_value = ng_reference(local, name);
      vm_push(thread, ref_value);
      break;
    }
    case OP_PUSH_GLOBALREF: {
      ng_string_t global_name = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
      ng_value_t* global_value = find_value(state->vm.vm->root_table, global_name);
      if(global_value == 0) {
        fprintf(stderr, "Global not found: %.*s\n", (int)global_name.size, global_name.data);
        vm_dump_callstack(thread);
        return THREAD_ERROR;
      }
      ng_value_t ref_value = ng_reference(global_value, global_name);
      vm_push(thread, ref_value);
      break;
    }
    case OP_PUSH_UPVARREF: {
      dink_func_closure_t* closure2 = vm_get_closure(closure, NG_PARAM2(inst) & 0xff);
      NG_ASSERT(NG_PARAM3(inst) < MAX_LOCALS);
      ng_value_t* var = &closure2->locals.data[NG_PARAM3(inst)];
      if(var == 0) {
        fprintf(stderr, "Upvar not found: %d_%d\n", NG_PARAM2(inst), NG_PARAM3(inst));
        vm_dump_callstack(thread);
        return THREAD_ERROR;
      }
      ng_string_t name = str_format(state->arena, "upvar_ref_%u_%u", NG_PARAM2(inst), NG_PARAM3(inst));
      ng_value_t ref_value = ng_reference(var, name);
      vm_push(thread, ref_value);
      break;
    }
    case OP_PUSH_INDEXREF: {
      ng_string_t key = ng_str(_vm_pop(thread));
      ng_value_t table = _vm_pop(thread);
      NG_ASSERT(table.type == NGDictionary);
      ng_value_t* var = find_value(table, key);
      ng_string_t name = str_format(state->arena, "indexref_ref_%.*s", (int)key.size, key.data);
      if(var == 0) {
        fprintf(stderr, "Variable not found: %.*s\n", (int)key.size, key.data);
        vm_dump_callstack(thread);
        return THREAD_ERROR;
      }
      ng_value_t ref_value = ng_reference(var, name);
      vm_push(thread, ref_value);
      break;
    }
    case OP_PUSH_VARREF: {
      ng_string_t key = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
      ng_value_t* var = find_value(this_table, key);
      if(var == 0) {
        fprintf(stderr, "Can't find var: %.*s\n", (int)key.size, key.data);
        vm_dump_callstack(thread);
        return THREAD_ERROR;
      }
      ng_value_t ref_value = ng_reference(var, key);
      vm_push(thread, ref_value);
      break;
    }
    case OP_ADD_LOCAL: {
      NG_ASSERT((NG_PARAM2(inst) & 0xff) < MAX_LOCALS);
      ng_value_t* local1 = &closure->locals.data[NG_PARAM2(inst) & 0xff];
      ng_value_t v = _vm_get_const(closure->func, NG_PARAM3(inst));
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
          closure->func->insts.data[closure->pc-1] = OP_NOP;
          uint32_t new_opcode = (NG_OP(inst) == OP_FCALL) ? OP_FCALL_NATIVE : OP_CALL_NATIVE;
          new_opcode |= (params_pushed << 0x17);
          new_opcode |= (v_func.value.integer << 7);
          closure->func->insts.data[closure->pc] = new_opcode;
          break;
      } else if (v_func.type == NGClosure) {
        closure->enclosing_table = this_table;
        dink_func_closure_t* table_func = ng_func(v_func);
        ng_value_t this_table2 = pending_parent_table.type == NGDictionary ? pending_parent_table : table_func->table;
        return vm_call_func(thread, this_table2, table_func, num_params, opcode == OP_FCALL ? 1 : 0);
      } else {
        fprintf(stderr, "Calling function on non-function '%d'\n", v_func.type);
        vm_dump_callstack(thread);
        return THREAD_ERROR;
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
      if ((inst & 0xFF800000) == 0x800000) {
        ng_value_t top = _vm_peek(thread);
        NG_ASSERT(top.type == NGDictionary && "OP_NEW_TABLE pop: top of stack is not a table");
        this_table = ng_dict(top)->parent_table;
        NG_ASSERT(this_table.type == NGDictionary);
      } else {
        ng_value_t base_table = this_table.type == NGDictionary ? this_table : closure->table;
        ng_value_t new_table = ng_dictionary(arena);
        ng_dict(new_table)->parent_table = base_table;
        this_table = new_table;
        NG_ASSERT(this_table.type == NGDictionary);
        vm_push(thread, new_table);
      }
      break;
    }
    case OP_NEW_ARRAY: {
        ng_value_t v = _vm_get_const(closure->func, NG_PARAM3(inst));
        int count = ng_int(v);
        ng_value_t value = ng_array(arena);
        ng_array_t *arr = ng_arr(value);
        for (int e = count - 1; e >= 0; e--) {
            ng_value_t item = _vm_pop(thread);
            ng_arr_insert(arena, arr, 0, item);
        }
        vm_push(thread, value);
        break;
    }
    case OP_NEW_SLOT: {
      ng_string_t key;
      ng_value_t value, table_value;
      if(NG_PARAM3(inst) == 0x1ff) {
        key = ng_str(_vm_pop(thread));
        table_value = _vm_pop(thread);
        value = _vm_pop(thread);
      } else {
        value = _vm_pop(thread);
        table_value = _vm_pop(thread);
        key = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
      }

      NG_ASSERT(table_value.type == NGDictionary);
      vm_set(arena, table_value, key, value);
      break;
    }
    case OP_NEW_THIS_SLOT: {
      ng_string_t key = ng_str(_vm_pop(thread));
      ng_value_t value = _vm_pop(thread);
      ng_value_t table = (inst & 0xFF800000) ? thread->vm->root_table : this_table;
      vm_set(arena, table, key, value);
      break;
    }
    case OP_STORE_ROOT: {
      ng_string_t key = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
      ng_value_t value = _vm_pop(thread);
      vm_set(arena, thread->vm->root_table, key, value);
      break;
    }
    case OP_STORE_UPVAR: {
      dink_func_closure_t* closure2 = vm_get_closure(closure, NG_PARAM2(inst) & 0xff);
      ng_value_t value = _vm_pop(thread);
      int local_index = NG_PARAM3(inst) & 0x1ff;
      NG_ASSERT(local_index < MAX_LOCALS);
      closure2->locals.data[local_index] = value;
      break;
    }
    case OP_STORE_VAR: {
        ng_string_t var_name = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
        ng_value_t* var = find_value(this_table, var_name);
        if(!var) {
          fprintf(stderr, "Variable not found: %.*s\n", (int)var_name.size, var_name.data);
          vm_dump_callstack(thread);
          return THREAD_ERROR;
        }
        ng_value_t value = _vm_pop(thread);
        *var = value;
        break;
    }
    case OP_PUSH_UPVAR: {
      dink_func_closure_t* closure2 = vm_get_closure(closure, NG_PARAM2(inst) & 0xff);
      NG_ASSERT(NG_PARAM3(inst) < MAX_LOCALS);
      vm_push(thread, closure2->locals.data[NG_PARAM3(inst)]);
      break;
    }
    case OP_STORE_LOCAL: {
      ng_value_t value = _vm_pop(thread);
      NG_ASSERT(NG_PARAM3(inst) < MAX_LOCALS);
      ng_value_t* local = &closure->locals.data[NG_PARAM3(inst)];
      *local = value;
      break;
    }
    case OP_SET_LOCAL: {
      NG_ASSERT((NG_PARAM2(inst) & 0xFF) < MAX_LOCALS);
      ng_value_t* local = &closure->locals.data[NG_PARAM2(inst) & 0xFF];
      ng_value_t value = _vm_get_const(closure->func, NG_PARAM3(inst));
      *local = value;
      break;
    }
    case OP_NULL_LOCAL: {
      NG_ASSERT(NG_PARAM3(inst) < MAX_LOCALS);
      ng_value_t* local = &closure->locals.data[NG_PARAM3(inst)];
      *local = ng_null();
      break;
    }
    case OP_DUP_TOP: {
      vm_push(thread, _vm_peek(thread));
      break;
    }
    case OP_PUSH_NULL: {
      vm_push(thread, ng_null());
      break;
    }
    case OP_PUSH_GLOBAL: {
      ng_string_t global_name = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
      if(str_cequals(global_name, "_s_debug")) {
        vm_push(thread, ng_integer(1));
        break;
      }
      ng_value_t* global_value = find_value(thread->vm->root_table, global_name);
      if(global_value == 0) {
        fprintf(stderr, "Global not found: %.*s\n", (int)global_name.size, global_name.data);
        vm_dump_callstack(thread);
        return THREAD_ERROR;
      }
      vm_push(thread, *global_value);
      break;
    }
    case OP_RETURN: {
      int missing = closure->expect_return - NG_PARAM3(inst);
      if (missing >= 0) {
          while (missing--) vm_push_null(thread);
      } else {
          _vm_pop_n(thread, -missing);
      }
      return THREAD_EXIT;
    }
    case OP_POP: {
      _vm_pop_n(thread, NG_PARAM3(inst));
      break;
    }
    case OP_JUMP_TOPTRUE: {
      ng_value_t cond = _vm_peek(thread);
      int jump_amount = _vm_get_jump_amount(inst);
      if (is_true(cond)) {
        closure->pc += jump_amount;
      }
      break;
    }
    case OP_JUMP_TOPFALSE: {
      ng_value_t cond = _vm_peek(thread);
      int jump_amount = _vm_get_jump_amount(inst);
      if (!is_true(cond)) {
        closure->pc += jump_amount;
      }
      break;
    }
    case OP_JUMP:{
      int jump_amount = _vm_get_jump_amount(inst);
      closure->pc += jump_amount;
      break;
    }
    case OP_JUMP_FALSE: {
      ng_value_t cond = _vm_pop(thread);
      int jump_amount = _vm_get_jump_amount(inst);
      if (!is_true(cond)) {
        closure->pc += jump_amount;
      }
      break;
    }
    case OP_JUMP_TRUE: {
      ng_value_t cond = _vm_pop(thread);
      int jump_amount = _vm_get_jump_amount(inst);
      if(is_true(cond)) {
        closure->pc += jump_amount;
      }
      break;
    }
    case OP_INDEX: {
      pending_parent_table = ng_null();
      uint32_t flags   = NG_PARAM1(inst);
      ng_value_t index = ((flags >> 1) & 1) ? _vm_get_const(closure->func, NG_PARAM3(inst)) : _vm_pop(thread);
      ng_value_t value = _vm_pop(thread);

      uint8_t opt = (flags & 1);
      if (value.type == NGDictionary && index.type == NGString) {
          ng_string_t key = ng_str(index);
          ng_value_t* val = opt ? find_raw_value(value, key): find_value(value, key);
          if(!val) {
              if (opt) {
                vm_push_null(thread); break;
              }
              fprintf(stderr, "Can't find index %.*s.\n", key.size, key.data);
              vm_dump_callstack(thread);
              return THREAD_ERROR;
          }
          if ((flags & 4) && value.type == NGDictionary)
            pending_parent_table = value;
          vm_push(thread, *val);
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
      } else {
        if(!opt) {
          fprintf(stderr, "Invalid types for INDEX: %d and %d\n", value.type, index.type);
          vm_dump_callstack(thread);
          return THREAD_ERROR;
        }
        vm_push(thread, ng_null());
      }
      break;
  }
    case OP_STORE_INDEXED: {
      uint32_t mode = inst & 0xFF800000;
      ng_value_t index = _vm_pop(thread);
      ng_value_t table_value = _vm_pop(thread);
      ng_value_t value = (mode != 0x1000000) ? _vm_pop(thread) : ng_null();

      if(table_value.type == NGDictionary && index.type == NGString) {
        ng_string_t slot_key = ng_str(index);
        if(mode == 0x1000000) {
            ng_dict_rm(ng_dict(table_value), slot_key);
        } else {
          vm_set(arena, table_value, slot_key, value);
        }
      } else if(table_value.type == NGArray && index.type == NGInteger) {
          ng_array_t *arr = ng_arr(table_value);
          ng_arr_set_v(arr, ng_int(index), value);
      } else {
          fprintf(stderr, "Invalid types for STORE_INDEXED: %d and %d\n", table_value.type, index.type);
          vm_dump_callstack(thread);
          return THREAD_ERROR;
      }
      break;
    }
    case OP_ITERATE: {
      NG_ASSERT(NG_PARAM3(inst) < MAX_LOCALS);
      ng_value_t* index_v = &closure->locals.data[NG_PARAM3(inst)];
      int index = to_int(*index_v);
      ng_value_t value = _vm_pop(thread);
      if(value.type == NGArray) {
          ng_array_t *arr = ng_arr(value);
          uint32_t count = ng_arr_count(arr);
          if(index < count) {
              index_v->type = NGInteger;
              index_v->value.integer += 1;
              vm_push(thread, ng_arr_v(arr, index));
          } else {
              int jump_amount = _vm_get_jump_amount(inst);
              closure->pc += jump_amount;
          }
      } else if(value.type == NGDictionary) {
          ng_dictionary_t *dict = ng_dict(value);
          ng_string_t key = ng_dict_get_key(dict, index);
          if(key.size) {
              index_v->type = NGInteger;
              index_v->value.integer += 1;
              vm_push(thread, ng_string(arena, (const uint8_t*)key.data, (uint32_t)key.size));
          } else {
              int jump_amount = _vm_get_jump_amount(inst);
              closure->pc += jump_amount;
          }
      } else if(value.type == NGNull) {
          int jump_amount = _vm_get_jump_amount(inst);
          closure->pc += jump_amount;
      } else {
          NG_ASSERT(0 && "Invalid type for array in ITERATE");
      }
      break;
  }
    case OP_ITERATEKV: {
      int index_slot = NG_PARAM3(inst);
      ng_value_t* index_v = &closure->locals.data[index_slot];
      int n = to_int(*index_v);
      ng_value_t value = _vm_pop(thread);
      if(value.type == NGDictionary) {
          ng_dictionary_t *table = ng_dict(value);
          if(n < ng_dict_count(table)) {
            ng_string_t key = ng_dict_get_key(table, n);
            *index_v = ng_integer(n + 1);
            ng_value_t val = ng_dict_get(table, key);
            vm_push(thread, val);
            vm_push(thread, ng_string(arena, (const uint8_t*)key.data, (uint32_t)key.size));
          } else {
            closure->pc += _vm_get_jump_amount(inst);
          }
      } else if(value.type == NGArray) {
          ng_array_t *arr = ng_arr(value);
          if(n < ng_arr_count(arr)) {
            NG_ASSERT(index_slot < MAX_LOCALS);
              closure->locals.data[index_slot] = ng_integer(n + 1);
              vm_push(thread, ng_arr_v(arr, n));
              vm_push(thread, ng_integer(n));
          } else {
            NG_ASSERT(index_slot < MAX_LOCALS);
            closure->locals.data[index_slot].value.integer = 0;
            closure->pc += _vm_get_jump_amount(inst);
          }
      } else if(value.type == NGNull) {
          closure->pc += _vm_get_jump_amount(inst);
      } else {
          NG_ASSERT(0 && "Invalid type for table in ITERATEKV");
      }
      break;
  }
    case OP_UNOT: {
      ng_value_t a = _vm_pop(thread);
      vm_push(thread, ng_integer(is_true(a) ? 0 : 1));
      break;
    }
    case OP_UMINUS: {
      ng_value_t a = _vm_pop(thread);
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
      vm_math(thread, NG_PARAM3(inst) & 0x1ff, a, b);
      break;
    }
    case OP_MATH_REF: {
      ng_value_t c = _vm_pop(thread);
      ng_value_t* a;
      ng_value_t null = ng_null();

      if(c.type == NGReference) {
        a = c.value.ref_value.value;
      } else {
        a = &null;
      }
      ng_value_t* b;
      ng_value_t temp = ng_null();
      if (NG_PARAM3(inst) == 0x1ff) {
        temp = _vm_pop(thread);
        b = &temp;
      } else {
        b = &closure->func->consts.data[NG_PARAM3(inst)];
      }

      vm_math_ref(thread, NG_PARAM2(inst), a, b);
      break;
    }
    case OP_INC_REF: {
      ng_value_t c = _vm_pop(thread);
      NG_ASSERT(c.type == NGReference);
      ng_value_t* a = c.value.ref_value.value;
      ng_value_t b = _vm_get_const(closure->func, NG_PARAM3(inst));
      vm_math_ref(thread, 0x2b, a, &b); // +
      break;
    }
    case OP_DEC_REF: {
      ng_value_t c = _vm_pop(thread);
      NG_ASSERT(c.type == NGReference);
      ng_value_t* a = c.value.ref_value.value;
      ng_value_t b = _vm_get_const(closure->func, NG_PARAM3(inst));
      vm_math_ref(thread, 0x2d, a, &b); // -
      break;
    }
    case OP_PUSH_FUNCTION: {
      ng_string_t slot_key = ng_str(_vm_get_const(closure->func, NG_PARAM3(inst)));
      dink_func_t *proto = dink_get_func(thread->vm->dink, closure->func->script_name, 0, slot_key);
      dink_func_closure_t* closure2 = vm_closure(thread->vm->arena, proto, closure, this_table);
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
      fprintf(stderr, "Opcode not implemented: 0x%X\n", NG_OP(inst));
      vm_dump_callstack(thread);
      NG_ASSERT(0 && "opcode not implemented");
    }
    }
  }
  return 0;
}

static int32_t vm_resume(dink_thread_t *self, uint32_t exit_stack_top) {
    // Set initial thread state (running/resuming state)
    self->state = THREAD_RUNNING;

    while (true) {
        if (self->callstack.count == 0) {
            return THREAD_DEAD;
        }

        dink_func_closure_t* closure = self->callstack.data[self->callstack.count-1];
        self->closure = closure;
        int32_t result = vm_exec(self, closure);
        // Handle yield or pause states
        if (result == THREAD_PAUSED) {
            self->state = THREAD_PAUSED;
            return THREAD_PAUSED;
        }

        // Handle error or exception states
        if (result == THREAD_ERROR) {
            self->state = THREAD_ERROR;
            return THREAD_ERROR;
        }

        // Handle frame exit / return
        if (result == THREAD_EXIT) {
            // Stop execution if we reached the target stack frame boundary
            if (self->callstack.count == exit_stack_top) {
                break;
            }
            
            self->callstack.count--;
            
        // If result is THREAD_READY, continue the execution loop without unwinding the stack pointer
        } else if(result != THREAD_READY) {
          // Unhandled return code, forward directly to caller
          return result;
        }
    }

    return THREAD_EXIT;
}

static uint32_t _vm_thread_slot(void) {
  for (uint32_t i = 0; i < state->vm.vm->threads.count; i++) {
    if(state->vm.vm->threads.data[i].state == THREAD_DEAD) {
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
  thread->state = THREAD_RUNNING;
  thread->id = state->vm.thread_id.next_id;
  state->vm.thread_id.next_id++;
  return thread;
}

int32_t vm_call_closure(dink_thread_t* self, ng_value_t this_table, dink_func_closure_t* closure, int32_t param_count, int32_t expect_return) {
    int32_t status = vm_call_func(self, this_table, closure, param_count, expect_return);

    if (status >= 0) {
        if (status == THREAD_READY) {
            status = vm_resume(self, self->callstack.count-1);
        }

        switch (status) {
            case THREAD_DEAD:
            case THREAD_PAUSED:
            case THREAD_ERROR:
            case THREAD_EXIT:
                return status;
            default:
                break;
        }
    }

    return -1;
}

static dink_thread_t* vm_get_thread(uint32_t id) {
  if(id >= state->vm.thread_id.start && id < state->vm.thread_id.next_id) {
    for (uint32_t i = 0; i < state->vm.vm->threads.count; i++) {
      dink_thread_t* thread = &state->vm.vm->threads.data[i];
      if(thread->id == id && thread->state != THREAD_DEAD) {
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
    if(thread->state == THREAD_PAUSED) {
        if(thread->break_kind == BK_TIME) {
          thread->break_time -= frame_time_s;
          if(thread->break_time <= 0.0f) {
            thread->break_kind = BK_NONE;
            thread->break_time = 0.f;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_FRAMES) {
          thread->break_frames -= 1;
          if(thread->break_frames <= 0) {
            thread->break_kind = BK_NONE;
            thread->break_frames = 0;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_RUNNING) {
          dink_thread_t* t = vm_get_thread(thread->break_id);
          if(!t || t->state == THREAD_DEAD) {
            thread->break_kind = BK_NONE;
            thread->break_id = 0;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_ANIMATING) {
          if(!obj_animation_playing(vm_entity_from_value(thread->break_object), ng_str(thread->break_object2))) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_YACKING) {
          if(state->dialog.is_done) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_CAMERA) {
          if(!scene_is_camera_moving()) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_TALKING) {
          if(!is_talking(vm_entity_from_value(thread->break_object))) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_CUTSCENE) {
          if(state->game.cutscene_id == 0) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_WALKING) {
          entity_t * e = vm_entity_from_value(thread->break_object);
          if(e && !e->walking_flag) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_UNTIL_EVENT) {
          thread->break_time -= frame_time_s;
          if(thread->break_time <= 0.0f) {
            thread->break_kind = BK_NONE;
            // timeout, so we just continue
            thread->break_time = 0.f;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_INPUT_OFF) {
          if(state->game.input_state & 2) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(thread->break_kind == BK_SOUND) {
          if(!audio_is_event_playing(thread->break_id)) {
            thread->break_kind = BK_NONE;
            thread->state = THREAD_RUNNING;
          }
        } else if(!thread->paused) {
          thread->break_kind = BK_NONE;
          thread->state = THREAD_RUNNING;
        }
    } else if(thread->state == THREAD_RUNNING) {
        int32_t status = vm_resume(thread, 0);
        if(status == 0xc9) {
            thread->dying = 1;
        }
    }
  }
}

struct dink_thread_t* vm_run_function(struct dink_func_t* func, ng_value_t* expecting_return, uint8_t silent_errors) {
    if (!func) {
      return NULL;
    }

    dink_thread_t* thread = vm_new_thread();
    struct dink_func_closure_t* closure = vm_closure(state->arena, func, 0, thread->vm->root_table);
    uint8_t pass_return_flag = expecting_return ? 1 : 0;
    int32_t status = vm_call_func(thread, thread->vm->root_table, closure, 0, pass_return_flag);

    if (status >= 0) {
        if (status == 0xcd) {
            status = vm_resume(thread, 0);
        }

        if (status == 0xcc) {
          if (expecting_return) {
              ng_value_t top_val = _vm_stack(thread, -1);
              *expecting_return = top_val;
          }
          return thread;
        }

        if (status == 0xca) {
            return thread;
        }

        if (status == 0xc9 && expecting_return) {
            ng_value_t top_val = _vm_stack(thread, -1);
            *expecting_return = top_val;
        }
        thread->dying = 1;
    }

    return NULL;
}

static entity_t* vm_find_actor_by_key(ng_string_t key) {
  for (size_t i = 0; i < state->entities.count; i++) {
    entity_t* e = &state->entities.data[i];
    if(e->type == ENTITY_TYPE_ACTOR && str_equals(e->key, key)) {
      return e;
    }
  }
  return 0;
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

  size_t hash = ng_hash_bytes(code.data, code.size, 0);
  exec_code_cache_t* cache_entry = ng_hmgetp_null(state->vm.exec_code, hash);
  char* uid = 0;

  if(!cache_entry) {
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    ng_pack_data bytecode = compile_script_to_bytecode(state->arena, NG_STRING("temp.dinky"), str_to_packdata(code));

    uint32_t index = state->vm.vm->dink->funcs.count;
    uint32_t n = dink_parse_funcs(state->arena, bytecode,
                                  &state->vm.vm->dink->funcs.data[index],
                                  MAX_FUNCS - index);
    state->vm.vm->dink->funcs.count += n;

    ng_hmput(state->vm.exec_code, hash, state->vm.vm->dink->funcs.data[index].uid);
    cache_entry = ng_hmgetp_null(state->vm.exec_code, hash);
    uid = state->vm.vm->dink->funcs.data[index].uid;

    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = timespec_diff_ns(t1, t0);
    printf("Exec code time: %d ms\n", (int)(ns/1000000));
  } else {
    printf("cache hit\n"); fflush(stdout);
    uid = cache_entry->value;
  }
  
  dink_func_t* f = dink_get_func(state->vm.vm->dink, 0, 0, NG_STRING(uid));
  printf("uid=%s f=%p insts.count=%u\n", uid, (void*)f, f ? f->insts.count : 0);
  NG_ASSERT(f);
  dink_thread_t *thread = vm_new_thread();
  thread->global = 1;
  thread->pauseable = 0;
  thread->state = THREAD_RUNNING;
  
  dink_func_closure_t* closure_instance = vm_closure(state->arena, f, 0, thread->vm->root_table);
  int32_t status = vm_call_closure(thread, ng_null(), closure_instance, 0, 0);

  return (status == THREAD_PAUSED || status == THREAD_ERROR) ? thread->id : 0;
}

static ng_value_t vm_exec_string(ng_string_t code, ng_string_t filename) {
  if(code.size == 0) return ng_null();

  size_t hash = ng_hash_bytes(code.data, code.size, 0);
  exec_code_cache_t* cache_entry = ng_hmgetp_null(state->vm.exec_code, hash);
  char* uid = 0;

  if(!cache_entry) {
  struct timespec t0, t1;
  clock_gettime(CLOCK_MONOTONIC, &t0);

  ng_pack_data bytecode = compile_script_to_bytecode(state->arena, filename, str_to_packdata(code));

  uint32_t index = state->vm.vm->dink->funcs.count;
  uint32_t n = dink_parse_funcs(state->arena, bytecode,
                                &state->vm.vm->dink->funcs.data[index],
                                MAX_FUNCS - index);
  state->vm.vm->dink->funcs.count += n;

  ng_hmput(state->vm.exec_code, hash, state->vm.vm->dink->funcs.data[index].uid);
  cache_entry = ng_hmgetp_null(state->vm.exec_code, hash);
  uid = state->vm.vm->dink->funcs.data[index].uid;

  clock_gettime(CLOCK_MONOTONIC, &t1);
  double ns = timespec_diff_ns(t1, t0);
  printf("Exec code time: %d ms\n", (int)(ns/1000000));
} else {
  printf("cache hit\n"); fflush(stdout);
  uid = cache_entry->value;
}
  
  dink_func_t* f = dink_get_func(state->vm.vm->dink, 0, 0, NG_STRING(uid));
  printf("uid=%s f=%p insts.count=%u\n", uid, (void*)f, f ? f->insts.count : 0);
  NG_ASSERT(f);
  dink_thread_t *thread = vm_new_thread();
  thread->state = THREAD_RUNNING;
  
  dink_func_closure_t* closure_instance = vm_closure(state->arena, f, 0, thread->vm->root_table);
  dink_func_closure_t* closure = clone_closure(state->arena, closure_instance);
  int32_t status = vm_call_closure(thread, state->vm.vm->root_table, closure, 0, 1);
  NG_ASSERT(status == 0 || status == 0xc9);
  return _vm_pop(thread);
}

static ng_value_t vm_call_table_func(ng_value_t table, ng_string_t name, ...) {
    ng_value_t closure_v = ng_null();
    if (table.type == NGDictionary) {
        ng_value_t* raw_value = find_raw_value(table, name);
        if (raw_value) {
          closure_v = *raw_value;
        }
    }

    if (table.type != NGDictionary || closure_v.type != NGClosure) {
        return ng_null();
    }

    dink_func_closure_t* closure = ng_func(closure_v);
    dink_thread_t* thread = vm_new_thread();
    
    va_list args;
    va_start(args, name);
    int i = 1;
    ng_value_t* v = 0;
    while((v = va_arg(args, ng_value_t*))) {
      NG_ASSERT(i < MAX_LOCALS);
      vm_push(thread, *v);
      i++;
    }
    va_end(args);

    int32_t status = vm_call_closure(thread, table, closure,  i-1, 1);
    if (status == THREAD_ERROR) {
        // breakpoints are unsupported during direct synchronous system calls
        fprintf(stderr, "Breakpoints not allowed in non-threads (i.e. direct system calls)\n");
        // GGRelease_Thread(thread);
        thread->dying = 1;
        return ng_null();
    } 
    else if (status < 0) {
        // GGRelease_Thread(thread);
        thread->dying = 1;
        return ng_null();
    } 
    else {
        ng_value_t ret_val = _vm_pop(thread);
        // GGRelease_Thread(thread);
        thread->dying = 1;
        return ret_val;
    }

    return ng_null();
}

static ng_value_t vm_call_root_func(ng_string_t name, ...) {
  ng_value_t table = state->vm.vm->root_table;
  ng_value_t closure_v = ng_null();
  if (table.type == NGDictionary) {
      ng_value_t* raw_value = find_raw_value(table, name);
      if (raw_value) {
        closure_v = *raw_value;
      }
  }

  if (table.type != NGDictionary || closure_v.type != NGClosure) {
      return ng_null();
  }

  dink_func_closure_t* closure = ng_func(closure_v);
  dink_thread_t* thread = vm_new_thread();
  closure->locals.data[0] = table;
  
  va_list args;
  va_start(args, name);
  int i = 1;
  ng_value_t* v = 0;
  while((v = va_arg(args, ng_value_t*))) {
    NG_ASSERT(i < MAX_LOCALS);
    closure->locals.data[i] = *v;
    vm_push(thread, *v);
    i++;
  }
  va_end(args);

  int32_t status = vm_call_closure(thread, table, closure,  i-1, 1);
  if (status == THREAD_ERROR) {
      // breakpoints are unsupported during direct synchronous system calls
      fprintf(stderr, "Breakpoints not allowed in non-threads (i.e. direct system calls)\n");
      // GGRelease_Thread(thread);
      thread->dying = 1;
      return ng_null();
  } 
  else if (status < 0) {
      // GGRelease_Thread(thread);
      thread->dying = 1;
      return ng_null();
  } 
  else {
      ng_value_t ret_val = _vm_pop(thread);
      // GGRelease_Thread(thread);
      thread->dying = 1;
      return ret_val;
  }

  return ng_null();
}

static uint32_t vm_start_thread(dink_func_closure_t* closure) {
  dink_thread_t *new_thread = vm_new_thread();
  new_thread->global = 1;
  new_thread->pauseable = 0;
  uint32_t tid = new_thread->id;
  
  if(vm_call_closure(new_thread, ng_null(), closure, 0, 0) != THREAD_PAUSED) {
    tid = 0;
  }
  return tid;
}

static void vm_pause_all_threads(uint8_t pause) {
  for (uint32_t i = 0; i < state->vm.vm->threads.count; i++) {
    dink_thread_t* t = &state->vm.vm->threads.data[i];
    if(t->state != THREAD_DEAD) {
      if(pause) {
        t->paused += 1;
      } else if(t->paused > 0) {
        t->paused -= 1;
      }
    }
  }
}

static void vm_stop_all_threads(void) {
  for (uint32_t i = 0; i < state->vm.vm->threads.count; i++) {
    dink_thread_t* t = &state->vm.vm->threads.data[i];
    if(t->state != THREAD_DEAD) {
      t->dying = 1;
    }
  }
  state->vm.vm->threads.count = 0;
}

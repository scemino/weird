#define MAX_STACK     (3000)
#define MAX_NAT_FUNCS (300)
#define MAX_THREADS   (100)
#define MAX_CALLSTACK (100)

typedef struct dink_thread_t dink_thread_t;
typedef struct ng_room ng_room;
typedef struct dink_vm_t dink_vm_t;

int32_t vm_run_function(arena_t *arena, dink_thread_t *thread, dink_func_closure_t *fun);
ng_room* ng_room_by_id(uint32_t id);
static void _dbg_add_var(ng_string_t name, ng_value_t value);

typedef int32_t (*cmdNativeFunc)(struct dink_thread_t *thread, uint32_t num_params);

typedef struct dink_nat_func_t {
  cmdNativeFunc func;
  ng_string_t name;
  int32_t min_params;
  int32_t max_params;
} dink_nat_func_t;

typedef struct dink_callstack_t {
  dink_func_closure_t* data[100];
  uint32_t count;
} dink_callstack_t;

typedef enum dink_thread_state_t {
  DEAD,
  RUNNING,
  PAUSED
} dink_thread_state_t;

typedef enum break_kind_t {
  BK_TIME,
  BK_FRAMES,
  BK_RUNNING,
  BK_ANIMATING,
  BK_YACKING,
  BK_TALKING,
} break_kind_t;

typedef struct dink_thread_t {
  uint32_t id;
  dink_vm_t* vm;
  dink_func_closure_t* closure;
  struct 
  {
    ng_value_t data[MAX_STACK];
    uint32_t count;
  } stack;
  struct {
    dink_func_closure_t* data[MAX_CALLSTACK];
    uint32_t count;
  } callstack;
  dink_thread_state_t state;

  float break_time;
  int break_frames;
  break_kind_t break_kind;
  int break_id;
  uint32_t paused;
  uint8_t dying;
  uint8_t global;
  uint8_t pauseable;
} dink_thread_t;

typedef struct dink_threads_t {
  dink_thread_t data[MAX_THREADS];
  uint32_t count;
} dink_threads_t;

typedef struct dink_vm_t {
  arena_t* arena;
  ng_value_t root_table;
  dink_t *dink;
  struct 
  {
    dink_nat_func_t data[MAX_NAT_FUNCS];
    uint32_t count;
  } nat_funcs;
  dink_threads_t threads;
} dink_vm_t;

static struct {
  dink_vm_t* vm;
  FILE* log_file;
  ng_id thread_id;
} state_vm = {0, 0, (ng_id){0x2710, 0x7fffffff, 0x2710}};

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

void dbg_add_logv(const char *fmt, va_list args);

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

void dumpf(FILE* f, ng_value_t value, int type) {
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
      ng_logf(f, "(dict: 0x%x)", value);
      break;
    } else {
      ng_dictionary_t *dict = ng_dict(value);
      ng_logf(f, "{\n");
      ng_dict_iter_t iter = ng_dict_iter(dict);
      char *key = 0;
      while ((key = ng_dict_next(&iter))) {
        ng_value_t val = ng_dict_get(dict, key);
        ng_logf(f, "  \"%s\": ", key);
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

void dump(ng_value_t value, int type) {
  // dumpf(stdout, value, type);
}

static ng_value_type _vm_get_type(dink_thread_t *thread, int32_t idx) {
  if (idx > 0) {
    NG_ASSERT(idx - 1 < thread->stack.count);
    return thread->stack.data[idx - 1].type;
  } else {
    NG_ASSERT(thread->stack.count - idx >= 0);
    return thread->stack.data[thread->stack.count - idx].type;
  }
}

ng_value_t vm_get(dink_thread_t *thread, int32_t idx) {
  NG_ASSERT(((int)(thread->stack.count) + idx) >= 0);
  return thread->stack.data[thread->stack.count + idx];
}

ng_room *vm_get_room(dink_thread_t *thread, int32_t idx) {
  ng_dictionary_t* table = ng_dict(vm_get(thread, idx));
  if(!table) {
    return 0;
  }
  uint32_t id = ng_dict_int(table, "_id");
  return ng_room_by_id(id);
}

entity_t* ntt_from_id(uint32_t id);

entity_t *vm_get_entity(dink_thread_t *thread, int32_t idx) {
  ng_value_t value = vm_get(thread, idx);
  if(value.type == NGInteger) {
    return ntt_from_id(ng_int(value));
  }
  ng_dictionary_t* table = ng_dict(value);
  if(!table) {
    return 0;
  }
  uint32_t id = ng_dict_int(table, "_id");
  // ng_string_t name = ng_dict_str(table, "name");
  // ng_log("vm_get_entity: %d\n", idx, (int)name.size, name.data);
  // dump(vm_get(thread, idx));
  // ng_log("\n");
  return ntt_from_id(id);
}

ng_point_t vm_get_point(dink_thread_t *thread, int32_t idx) {
  ng_value_t value = vm_get(thread, idx);
  if(value.type == NGDictionary) {
    entity_t* e = vm_get_entity(thread, idx);
    NG_ASSERT(e);
    return e->use_pos;
  }
  return to_point(value);
}

static ng_value_t _vm_pop(dink_thread_t *thread) {
  NG_ASSERT(thread->stack.count > 0 && "Stack underflow");
  return thread->stack.data[--thread->stack.count];
}

static ng_value_t _vm_stack(dink_thread_t *thread, int32_t index) {
  NG_ASSERT((thread->stack.count + index) >= 0 && "Stack underflow");
  return thread->stack.data[thread->stack.count + index];
}

static void _vm_pop_n(dink_thread_t *thread, int32_t count) {
  for (int32_t i = 0; i < count; i++) {
    _vm_pop(thread);
  }
}

void vm_push(dink_thread_t *thread, ng_value_t value) {
  NG_ASSERT(thread->stack.count < MAX_STACK && "Stack overflow");
  thread->stack.data[thread->stack.count++] = value;
}

ng_value_t vm_clone(arena_t *arena, ng_value_t value) {
  ng_value_t new_value = {0};
  new_value.type = value.type;
  switch (value.type)
  {
  case NGNull:
    break;
  case NGInteger:
    new_value.value.integer = value.value.integer;
  break;
  case NGFloat:
    new_value.value.fvalue = value.value.fvalue;
  break;
  case NGString:
    new_value.value.string = value.value.string;
  break;
  case NGDictionary:
  new_value.value.dictionary = value.value.dictionary;
  break;
  case NGArray:
  new_value.value.array = value.value.array;
  break;
  case NGPoint:
    new_value.value.point = ng_pt(value);
  break;
  case NGClosure:
  new_value.value.function = value.value.function;
  break;
  case NGNatFunction:
  new_value.value.integer = value.value.integer;
  break;
  case NGNatPtr:
  new_value.value.nat_ptr = value.value.nat_ptr;
  break;
  case NGImage:
  NG_ASSERT(0);
  break;
  default:
    break;
  }
  return new_value;
}

void vm_push_null(dink_thread_t *thread) {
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

dink_vm_t *vm_init(arena_t *arena, dink_t* dink) {
  dink_vm_t *vm = ARENA_ALLOC(arena, dink_vm_t);
  memset(vm, 0, sizeof(dink_vm_t));
  vm->arena = arena;
  vm->root_table = ng_dictionary(arena);
  vm->dink = dink;
  state_vm.vm = vm;
  //state_vm.log_file = fopen("weird.log", "w");
  // NG_ASSERT(state_vm.log_file);
  return vm;
}

void vm_add_native_func(const char* name, int32_t min_params, int32_t max_params, cmdNativeFunc func) {
  NG_ASSERT(state_vm.vm->nat_funcs.count < MAX_NAT_FUNCS && "Native function limit reached");
  state_vm.vm->nat_funcs.data[state_vm.vm->nat_funcs.count++] = (dink_nat_func_t){func, ng_str(NG_STR(state_vm.vm->arena, name)), min_params, max_params};
}

static int str_cequals(ng_string_t a, const char* b) {
  if (a.size != strlen(b)) {
    return 0;
  }
  return memcmp(a.data, b, a.size) == 0;
}

static int str_equals(ng_string_t a, ng_string_t b) {
  if (a.size != b.size) {
    return 0;
  }
  return memcmp(a.data, b.data, a.size) == 0;
}

static int _vm_find_nat_func(ng_string_t name) {
  for (uint32_t i = 0; i < state_vm.vm->nat_funcs.count; i++) {
    if(str_equals(state_vm.vm->nat_funcs.data[i].name, name)) {
      return i;
    }
  }
  return -1;
}

static dink_func_closure_t *_vm_find_table_func(dink_thread_t* thread, char* name) {
  ng_value_t value = {0};
  if(thread->closure) {
    value = thread->closure->table.type != NGNull ? ng_dict_get(ng_dict(thread->closure->table), name) : (ng_value_t){0};
  }
  if(value.type != NGNull) return ng_func(value);
  value = ng_dict_get(ng_dict(state_vm.vm->root_table), name);
  return ng_func(value);
}

static int _vm_get_jump_amount(uint32_t inst) {
  return (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
}

static dink_func_t *dink_get_func(dink_t *dink, const char *filename, const char *name, const char *uid) {
  for (uint32_t i = 0; i < dink->funcs.count; i++) {
    if (!strcmp(dink->funcs.data[i].script_name, filename) &&
        (name == 0 || !strcmp(dink->funcs.data[i].name, name)) &&
        (uid == 0 || !strcmp(dink->funcs.data[i].uid, uid))) {
      return &dink->funcs.data[i];
    }
  }
  return 0;
}

char* to_cstr(ng_string_t str) {
  char* slot_key = ARENA_ALLOC_ARRAY(state_vm.vm->arena, char, str.size + 1);
  memcpy(slot_key, str.data, str.size);
  slot_key[str.size] = '\0';
  return slot_key;
}

dink_func_closure_t* clone_closure(arena_t* arena, dink_func_closure_t* original_func) {
  dink_func_closure_t* clone = ARENA_ALLOC(arena, dink_func_closure_t);
  clone->expect_return = original_func->expect_return;
	clone->func = original_func->func;
	clone->parent_closure = original_func->parent_closure;
  clone->pc = original_func->pc;
  clone->table = original_func->table;
  return clone;
}

int32_t call_func(dink_thread_t *thread, ng_value_t table, dink_func_closure_t *original_closure, uint32_t num_params, uint32_t expect_return) {
  NG_ASSERT(thread->callstack.count < MAX_CALLSTACK && "Callstack limit reached");
  thread->callstack.data[thread->callstack.count++] = thread->closure;
  table = table.type != NGNull ? table : original_closure->table;
  dink_func_closure_t* closure = clone_closure(state_vm.vm->arena, original_closure);
  thread->closure = closure;
  closure->expect_return = expect_return;
  closure->locals.count = closure->func->local_count;
  closure->locals.data[0] = table;
  closure->table = table;
  for(uint32_t i = 0; i<num_params; i++) {
    closure->locals.data[num_params - i] = _vm_pop(thread);
  }
  uint32_t num_default_params = closure->func->param_count - num_params;
  NG_ASSERT(num_default_params <= closure->func->param_defaults.count);
  if(num_default_params > 0) {
    for (uint32_t i = 0; i < num_default_params; i++) {
      ng_value_t v;
      if(closure->func->param_defaults.data[i] == 0xFFFFFFFF) {
        v = ng_null();
      } else {
        v = closure->func->consts.data[closure->func->param_defaults.data[i]];
      }
      closure->locals.data[num_params + i + 1] = v;
    }
  }
  uint32_t count = thread->stack.count;
  int32_t result = vm_run_function(state_vm.vm->arena, thread, closure);
  if(result < 0) {
    return result;
  }
  if(thread->state != RUNNING) return result;
  if(closure->expect_return) {
    if(thread->stack.count != count+1) {
      ng_log("Expected return value on stack but count mismatch in function %s %s\n", closure->func->script_name, closure->func->name);
    }
  } else {
    // NG_ASSERT(thread->stack.count == count);
    if(thread->stack.count != count && closure->expect_return == 0) {
      thread->stack.count = count; // TODO: check this
    }
    NG_ASSERT(thread->stack.count == count);
  }
  thread->closure = thread->callstack.data[--thread->callstack.count];
  NG_ASSERT(thread->closure);
  if(thread->closure) {
    ng_log("%*sT#%uBack to function %s %s (pc: %u)\n", thread->callstack.count, "", thread->id, thread->closure->func->script_name, thread->closure->func->name, thread->closure->pc);
  }
  return result;
}

dink_func_closure_t* vm_closure(arena_t *arena, dink_func_t* func, dink_func_closure_t* parent_closure, ng_value_t table) {
  dink_func_closure_t* closure = ARENA_ALLOC(arena, dink_func_closure_t);
  closure->func = func;
  closure->parent_closure = parent_closure;
  closure->pc = 0;
  closure->locals.count = func->local_count;
  closure->table = table;
  return closure;
}

dink_func_closure_t* vm_get_closure(dink_thread_t *thread, uint32_t index) {
  dink_func_closure_t* closure = thread->closure;
  for (size_t i = 0; i < index; i++) {
    NG_ASSERT(closure && "Closure not found");
    closure = closure->parent_closure;
  }
  return closure;
}

void dump_stack(dink_thread_t *thread) {
  ng_log("stack:\n");
  int i = thread->stack.count;
  while((--i)>=0) {
    dump(thread->stack.data[i], 1);
    ng_log("\n");
  }
}

void vm_math(dink_thread_t* thread, uint8_t opcode, ng_value_t a, ng_value_t b) {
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
        char* slot_key = to_cstr(str_key);
        ng_value_t slot_value = ng_dict_get(table, slot_key);
        // ng_log("IN operation: looking for key '%s' in dictionary => %s\n", slot_key, slot_value ? "found" : "not found");
        vm_push(thread, ng_integer((slot_value.type != NGNull) ? 1 : 0));
      } else if(a.type == NGInteger) {
        ng_dictionary_t *table = ng_dict(b);
        int index = ng_int(a);
        char* slot_key = ng_dict_get_key(table, index);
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

void vm_math_ref(dink_thread_t* thread, uint8_t opcode, ng_value_t* a, ng_value_t* b) {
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
      } else if(a->type == NGFloat && b->type == NGInteger) {
        // ng_log(" += ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue += b->value.integer));
      } else if(a->type == NGInteger && b->type == NGFloat) {
        // ng_log(" += ");
        // dump(b,1);
        a->type = NGFloat;
        a->value.fvalue = (float)a->value.integer + b->value.fvalue;
        vm_push(thread, *a);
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
        NG_ASSERT(0 && "Invalid types for SUBTRACT");
      }
    break;
    case '*': // multiply
      if(a->type == NGInteger && b->type == NGInteger) {
        // ng_log(" *= ");
        // dump(b,1);
        vm_push(thread, ng_integer(a->value.integer *= b->value.integer));
      } else if(a->type == NGFloat && b->type == NGFloat) {
        // ng_log(" *= ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue *= b->value.fvalue));
      } else if(a->type == NGFloat && b->type == NGInteger) {
        // ng_log(" *= ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue *= b->value.integer));
      } else if(a->type == NGInteger && b->type == NGFloat) {
        // ng_log(" *= ");
        // dump(b,1);
        a->type = NGFloat;
        a->value.fvalue = (float)a->value.integer * b->value.fvalue;
        vm_push(thread, *a);
      } else if(a->type == NGPoint && b->type == NGPoint) {
        a->value.point.x *= b->value.point.x;
        a->value.point.y *= b->value.point.y;
        // ng_log(" *= ");
        // dump(b,1);
        vm_push(thread, *a);
      // } else if(a->type == NGNull || b->type == NGNull) {
      //   if(a->type == NGNull) {
      //     vm_push(thread, b);
      //   } else {
      //     vm_push(thread, a);
      //   }
      } else {
        NG_ASSERT(0 && "Invalid types for MULTIPLY");
      }
    break;
    case '/': // divide
      if(a->type == NGInteger && b->type == NGInteger) {
        // ng_log(" /= ");
        // dump(b,1);
        vm_push(thread, ng_integer(a->value.integer /= b->value.integer));
      } else if(a->type == NGFloat && b->type == NGFloat) {
        // ng_log(" /= ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue /= b->value.fvalue));
      } else if(a->type == NGFloat && b->type == NGInteger) {
        // ng_log(" /= ");
        // dump(b,1);
        vm_push(thread, ng_float(a->value.fvalue /= b->value.integer));
      } else if(a->type == NGInteger && b->type == NGFloat) {
        // ng_log(" /= ");
        // dump(b,1);
        a->type = NGFloat;
        a->value.fvalue = (float)a->value.integer / b->value.fvalue;
        vm_push(thread, *a);
      } else if(a->type == NGPoint && b->type == NGPoint) {
        a->value.point.x /= b->value.point.x;
        a->value.point.y /= b->value.point.y;
        // ng_log(" /= ");
        // dump(b,1);
        vm_push(thread, *a);
      // } else if(a->type == NGNull || b->type == NGNull) {
      //   if(a->type == NGNull) {
      //     vm_push(thread, b);
      //   } else {
      //     vm_push(thread, a);
      //   }
      } else {
        NG_ASSERT(0 && "Invalid types for DIVIDE");
      }
    break;
    case '%': // modulo
      if(a->type == NGInteger && b->type == NGInteger) {
        // ng_log(" %= ");
        // dump(b,1);
        vm_push(thread, ng_integer(a->value.integer %= b->value.integer));
      } else {
        NG_ASSERT(0 && "Invalid types for MODULO");
      }
    break;
    case '|': // bitwise OR
      if(a->type == NGInteger && b->type == NGInteger) {
        // ng_log(" |= ");
        // dump(b,1);
        vm_push(thread, ng_integer(a->value.integer |= b->value.integer));
      } else {
        NG_ASSERT(0 && "Invalid types for BITWISE OR");
      }
    break;
    case '&': // bitwise AND
      if(a->type == NGInteger && b->type == NGInteger) {
        // ng_log(" &= ");
        // dump(b,1);
        vm_push(thread, ng_integer(a->value.integer &= b->value.integer));
      } else {
        NG_ASSERT(0 && "Invalid types for BITWISE AND");
      }
    break;
    default:
    NG_ASSERT(0 && "Math operation not implemented");
  }
}

uint8_t is_true(ng_value_t exp) {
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

void vm_set(arena_t* arena, ng_value_t table, char* key, ng_value_t value) {
    ng_dict_set(arena, ng_dict(table), key, value);
}

void update_value(arena_t* arena, ng_value_t table, char* ckey, ng_value_t value, uint8_t new_slot_ok) {
  ng_value_t table_org = table;
  NG_ASSERT(table.type == NGDictionary && "Table must be a dictionary");
  NG_ASSERT(ckey && "Key must not be null");
  // printf("Updating table %p value for key '%s'\n", table_org.value.dictionary, ckey);
  ng_value_t* var_value = ng_dict_get_ref(ng_dict(table), ckey);
  if(var_value) {
    var_value->type = value.type;
    var_value->value = value.value;
  } else {
    NG_ASSERT(new_slot_ok && "Slot not found for update and new_slot_ok is false");
    ng_dict_set(arena, ng_dict(table_org), ckey, value);
  }
}

ng_value_t* find_value(ng_value_t table, char* ckey) {
  while(table.type != NGNull) {
    ng_value_t* var_value = ng_dict_get_ref(ng_dict(table), ckey);
    if(var_value) return var_value;
    var_value = find_value(ng_dict(table)->delegate_table, ckey);
    if(var_value) return var_value;
    table = ng_dict(table)->parent_table;
  }
  return 0;
}

ng_value_t* find_raw_value(ng_value_t table, char* ckey) {
  if(table.type == NGNull) return 0;
  ng_value_t* var_value = ng_dict_get_ref(ng_dict(table), ckey);
  if(var_value) return var_value;
  var_value = find_raw_value(ng_dict(table)->delegate_table, ckey);
  if(var_value) return var_value;
  return 0;
}

int32_t vm_run_function(arena_t *arena, dink_thread_t *thread, dink_func_closure_t *closure) {
  NG_ASSERT(thread);
  NG_ASSERT(closure);
  ng_value_t root_table1 = closure->enclosing_table;
  ng_value_t root_table2 = closure->enclosing_table;
  ng_value_t this_table = ng_null();
  if (root_table1.type == NGNull) {
    root_table1 = closure->table;
    root_table2 = root_table1;
  }

  closure->enclosing_table = ng_null();
  thread->closure = closure;
  ng_log("\n%*sT#%u run function: %s %s (%s)\n", thread->callstack.count, " ", thread->id, closure->func->name, closure->func->script_name, closure->func->uid);
  ng_log("%s(", closure->func->name);
  for (uint32_t i = 0; i < closure->func->param_count+1; i++) {
    dump(closure->locals.data[i], 1);
    if(i!=closure->func->param_count) {
      ng_log(",");
    }
  }
  ng_log(")\n");
  while (thread->state == RUNNING && thread->closure->pc < thread->closure->func->insts.count) {
    uint32_t inst = thread->closure->func->insts.data[thread->closure->pc++];
    // dump_stack(thread);
    ng_log("%s:%s:%04u: op: %s (stack: %u, callstask: %u)\n", closure->func->name, closure->func->script_name, thread->closure->pc-1, opcode_names[NG_OP(inst)], thread->stack.count, thread->callstack.count);
    switch (NG_OP(inst)) {
    case OP_NOP:
      break;
    case OP_PUSH_CONST: {
      ng_value_t v = thread->closure->func->consts.data[NG_PARAM3(inst)];
      vm_push(thread, v);
      break;
    }
    case OP_PUSH_VAR: {
      dink_func_closure_t * table_func;
      int nat_func;
      ng_value_t var_name = thread->closure->func->consts.data[NG_PARAM3(inst)];
      ng_string_t slot_str_key = ng_str(var_name);
      char* slot_key = to_cstr(slot_str_key);
      ng_value_t* var_value = find_value(root_table1, slot_key);
      if(var_value) {
        vm_push(thread, *var_value);
      } else if((table_func = _vm_find_table_func(thread, slot_key))){
        vm_push(thread, ng_function(table_func));
      } else if((nat_func = _vm_find_nat_func(slot_str_key)) >= 0) {
        vm_push(thread, ng_nat_function(nat_func));
      } else {
        ng_log("Variable not found: %s\n", slot_key);
        ng_log("Func: %s\n", thread->closure->func->name);
        ng_log("Locals:\n");
        for (uint32_t i = 0; i < thread->closure->locals.count; i++) {
          ng_log("Local %u:\n", i);
          dump(thread->closure->locals.data[i], 0);
          ng_log("\n");
        }
        ng_log("This table:\n");
        dump(thread->closure->table, 0);
        ng_log("Root table:\n");
        dump(thread->vm->root_table, 0);
        NG_ASSERT(0 && "Variable not found");
      }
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
      ng_value_t global_name_const = thread->closure->func->consts.data[NG_PARAM3(inst)];
      NG_ASSERT(global_name_const.type == NGString && "Invalid type for global name");
      ng_string_t global_name = ng_str(global_name_const);
      char* slot_key = to_cstr(global_name);
      ng_value_t* global_value = find_value(thread->vm->root_table, slot_key);
      if(global_value == 0) {
        ng_log("Global not found: %s\n", slot_key);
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
      ng_value_t* var = find_value(table, to_cstr(ng_str(index)));
      NG_ASSERT(var != 0 && "Variable not found");
      const char* name = cstr_format("indexref_ref_%s", to_cstr(ng_str(index)));
      ng_value_t ref_value = ng_reference(var, NG_STRING(name));
      vm_push(thread, ref_value);
      break;
    }
    case OP_ADD_LOCAL: {
      ng_value_t* local1 = &thread->closure->locals.data[NG_PARAM2(inst)];
      ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      // ng_log("local %u", inst->param2);
      NG_ASSERT(local1->type == NGInteger && v.type == NGInteger && "Invalid types for ADD_LOCAL");
      local1->value.integer += ng_int(v);
      break;
    }
    case OP_FCALL:
    case OP_CALL: {
      ng_value_t v_func = _vm_pop(thread);
      if(v_func.type == NGNatFunction) {
        closure->pc--;
        uint32_t params_pushed = NG_PARAM3(inst);
        // Patch the bytecode to OP_CALL_NATIVE or OP_FCALL_NATIVE with the native function index and params count encoded in the opcode, 
        // so that next time this call is executed it will directly call the native function without needing to go through this resolution process again.
        thread->closure->func->insts.data[thread->closure->pc-1] = OP_NOP;
        uint32_t new_opcode = (NG_OP(inst) == OP_FCALL) ? OP_FCALL_NATIVE : OP_CALL_NATIVE;
        new_opcode |= (params_pushed << 0x17);
        new_opcode |= (v_func.value.integer << 7);
        thread->closure->func->insts.data[thread->closure->pc] = new_opcode;
        continue;        
      } else if(v_func.type == NGClosure) {
        dink_func_closure_t * table_func = ng_func(v_func);
        table_func->enclosing_table = root_table1;
        ng_value_t this_table2 = this_table2.type == NGNull ? table_func->table : this_table;
        int32_t result = call_func(thread, this_table2, table_func, NG_PARAM3(inst), (NG_OP(inst) == OP_FCALL) ? 1 : 0);
        if(result < 0) return result;
      } else {
        NG_ASSERT(0 && "Function not found");
      }
      break;
    }
    case OP_CALL_NATIVE:
    case OP_FCALL_NATIVE: {
      int nat_func_index = NG_PARAM1(inst) & 0x1ff;
      dink_nat_func_t* nat_func = &state_vm.vm->nat_funcs.data[nat_func_index];
      int num_params = NG_PARAM3(inst);
      NG_ASSERT(nat_func->max_params==0x63 || (num_params >= nat_func->min_params && num_params <= nat_func->max_params));
      
      _vm_pop_n(thread, num_params);
      // ng_log("%*s%.*s(", thread->callstack.count, "", (int)nat_func->name.size, nat_func->name.data);
      // for (uint32_t i = 0; i < num_params; i++) {
      //   dump(vm_get(thread, i), 1);
      //   if(i!=num_params-1) {
      //     ng_log(",");
      //   }
      // }
      // ng_log(")\n");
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
        if(root_table1.type == NGNull) {
          root_table1 = closure->table;
        }
        ng_value_t value = ng_dictionary(arena);
        value.value.dictionary->parent_table = root_table1;
        root_table1 = value;
        root_table2 = value;
        vm_push(thread, value);
      } else {
        ng_value_t value = _vm_stack(thread, -1);
        if(value.type == NGDictionary) {
          root_table1 = value.value.dictionary->parent_table;
          root_table2 = root_table1;
        }
      }
      break;
    }
    case OP_NEW_ARRAY: {
      ng_value_t value = ng_array(arena);
      ng_array_t *arr = ng_arr(value);
      ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      NG_ASSERT(v.type == NGInteger && "Invalid type for array length");
      // ng_log("new array[");
      for (uint32_t i = 0; i < ng_int(v); i++) {
        ng_value_t item = _vm_pop(thread);
        ng_arr_insert(arena, arr, 0, item);
        // dump(item, 1);
        // if (i < ng_int(v) - 1) {
        //   ng_log(", ");
        // }
      }
      // ng_log("]");
      vm_push(thread, value);
      root_table1 = root_table2;
      break;
    }
    case OP_NEW_SLOT: {
      ng_value_t table_value = ng_null();
      char* slot_key;
      ng_value_t slot_value = ng_null();
      if(NG_PARAM3(inst) == 0x1ff) {
        ng_value_t v = _vm_pop(thread);
        ng_string_t slot_str_key = ng_str(v);
        slot_key = to_cstr(slot_str_key);
        slot_value = _vm_pop(thread);
        table_value = _vm_pop(thread);
      } else {
        ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
        ng_string_t slot_str_key = ng_str(v);
        slot_key = to_cstr(slot_str_key);
        slot_value = _vm_pop(thread);
        table_value = _vm_pop(thread);
      }
      NG_ASSERT(table_value.type == NGDictionary && "Invalid type for table");
      // ng_log("\nSetting slot: ");
      // dump(table_value, 1);
      // ng_log("[");
      // dump(v, 1);
      // ng_log("] = ");
      // dump(slot_value, 1);
      // ng_log("\n");
      vm_set(arena, table_value, slot_key, slot_value);
      // ng_log("set slot: %s\n", slot_key);
      break;
    }
    case OP_NEW_THIS_SLOT: {
      char* key = to_cstr(ng_str(_vm_pop(thread)));
      // ng_log("OP_NEW_THIS_SLOT -> %s\n", key);
      ng_value_t value = _vm_pop(thread);
      // ng_log("Setting root table slot: ");
      // dump(thread->vm->root_table, 1);
      // ng_log("[\"%s\"] = ", key);
      // dump(value, 1);
      // ng_log("\n");

      // TODO: 
      // ng_value_t table = NG_PARAM3(inst) ? thread->vm->root_table : root_table1;
      ng_value_t table = thread->vm->root_table;
      vm_set(arena, table, key, value);
      break;
    }
    case OP_STORE_ROOT: {
      ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      NG_ASSERT(v.type == NGString && "Invalid type for slot key");
      char* key = to_cstr(ng_str(v));
      ng_value_t value = _vm_pop(thread);
      // ng_log("Storing root variable: \"%s\" = ", key);
      // dump(value, 1);
      // ng_log("\n");
      vm_set(arena, thread->vm->root_table, key, value);
      break;
    }
    case OP_STORE_UPVAR: {
      dink_func_closure_t* closure2 = vm_get_closure(thread, NG_PARAM2(inst));
      ng_value_t value = _vm_pop(thread);
      // ng_log("Storing upvar: %d = ", NG_PARAM3(inst));
      // dump(value, 1);
      // ng_log("\n");
      ng_value_t* ref_v = &closure2->locals.data[NG_PARAM3(inst)];
      ref_v->type = value.type;
      ref_v->value = value.value;
      break;
    }
    case OP_STORE_VAR: {
      ng_value_t v = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      ng_string_t var_name = ng_str(v);
      char* var_key = to_cstr(var_name);
      ng_value_t value = _vm_pop(thread);
      ng_value_t* var_value = find_value(root_table1, var_key);
      NG_ASSERT(var_value && "Variable not found");
      var_value->type = value.type;
      var_value->value = value.value;
      // ng_log("Storing variable: \"%s\" = ", var_key);
      // dump(value, 1);
      // ng_log("\n");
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
      // ng_log("Storing local: %d = ", NG_PARAM3(inst));
      // dump(thread->func->locals.data[NG_PARAM3(inst)], 1);
      // ng_log("\n");
      break;
    }
    case OP_SET_LOCAL: {
      thread->closure->locals.data[NG_PARAM2(inst)] = thread->closure->func->consts.data[NG_PARAM3(inst)];
      // ng_log("Setting local: %d = ", NG_PARAM2(inst));
      dump(thread->closure->locals.data[NG_PARAM2(inst)], 1);
      ng_log("\n");
      break;
    }
    case OP_NULL_LOCAL: {
      thread->closure->locals.data[NG_PARAM3(inst)].type = NGNull;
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
      ng_value_t global_name_const = thread->closure->func->consts.data[NG_PARAM3(inst)];
      NG_ASSERT(global_name_const.type == NGString && "Invalid type for global name");
      ng_string_t global_name = ng_str(global_name_const);
      char* slot_key = to_cstr(global_name);
      ng_value_t* global_value = find_value(thread->vm->root_table, slot_key);
      NG_ASSERT(global_value != 0 && "Global not found");
      vm_push(thread, *global_value);
      break;
    }
    case OP_RETURN: {
      int32_t num_returns = thread->closure->expect_return - NG_PARAM3(inst);
      if(num_returns < 0) {
        _vm_pop_n(thread, -num_returns);
      }
      else if(num_returns > 0) {
        for(int32_t i = 0; i<num_returns; i++) {
          vm_push(thread, ng_null());
        }
      }
      if(thread->state==RUNNING && thread->callstack.count==0) {
        thread->state = DEAD;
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
      // ng_log(" goto %d\n", thread->func->pc + _vm_get_jump_amount(inst));
      int jumpAmount = _vm_get_jump_amount(inst);
      thread->closure->pc += jumpAmount;
      break;
    }
    case OP_JUMP_FALSE: {
      ng_value_t cond = _vm_pop(thread);
      // ng_log("if !");
      // dump(cond, 1);
      // ng_log(" goto %d\n", thread->func->pc + _vm_get_jump_amount(inst));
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
      this_table = ng_null();
      ng_value_t index = (NG_PARAM1(inst) & 2) ? thread->closure->func->consts.data[NG_PARAM3(inst)] : _vm_pop(thread);
      ng_value_t value = _vm_pop(thread);
      dump(value, 1);
      ng_log("[");
      dump(index, 1);
      ng_log("] (param1: 0x%x)\n", NG_PARAM1(inst));
      if(value.type == NGDictionary && index.type == NGString) {
        ng_string_t key = ng_str(index);
        char* ckey = to_cstr(key);

        ng_value_t null_value = ng_null();
        ng_value_t* val = 0;
        if((NG_PARAM1(inst) & 1) == 0) {
          val = find_value(value, ckey);
        } else {
          val = find_raw_value(value, ckey);
        }
        if(val == 0) {
          val = &null_value;
        }
        dump(*val, 1);
        if(NG_PARAM1(inst) & 4) {
          this_table = value;
        }
        vm_push(thread, *val);
      } else if(value.type == NGDictionary && index.type == NGNull) {
        vm_push_null(thread);
      } else if(value.type == NGArray && index.type == NGInteger) {
        ng_array_t *arr = ng_arr(value);
        int idx = ng_int(index);
        if(idx < 0 || idx >= arr->size) {
          vm_push_null(thread);
        } else {
          vm_push(thread, ng_arr_v(arr, idx));
        }
      } else if(value.type == NGString && index.type == NGInteger) {
        ng_string_t arr = ng_str(value);
        int idx = ng_int(index);
        NG_ASSERT(idx >= 0 && "Array index out of bounds");
        NG_ASSERT((idx < arr.size) && "Array index out of bounds");
        vm_push(thread, ng_integer(arr.data[idx]));
      } else if(value.type == NGPoint && index.type == NGString) {
        ng_string_t key = ng_str(index);
        char* slot_key = to_cstr(key);
        ng_point_t point = ng_pt(value);
        if(!strcmp(slot_key, "x")) {
          vm_push(thread, ng_float(point.x));
        } else if(!strcmp(slot_key, "y")) {
          vm_push(thread, ng_float(point.y));
        } else {
          NG_ASSERT(0 && "Invalid key for POINT");
        }
      } else if(value.type == NGNull) {
        vm_push(thread, value);
      } else {
        NG_ASSERT(0 && "Invalid types for INDEX");
        ng_log("Invalid types for INDEX:\n");
        ng_log("Value: ");
        dump(value, 1);
        ng_log("\nIndex: ");
        dump(index, 1);
        ng_log("\n");
        vm_push(thread, ng_null());
      }
      
      break;
    }
    case OP_STORE_INDEXED: {
      ng_value_t index = _vm_pop(thread);
      ng_value_t table_value = _vm_pop(thread);
      // TODO: not sure about this: 
      ng_value_t slot_value = (NG_PARAM3(inst) != 2) ? _vm_pop(thread) : ng_null();
      dump(table_value, 1);
      ng_log("[");
      dump(index, 1);
      ng_log("] = ");
      dump(slot_value, 1);
      ng_log("\n");
      if(table_value.type == NGDictionary && index.type == NGString) {
        char* slot_key = to_cstr(ng_str(index));
        if(NG_PARAM3(inst) != 2) {
          NG_ASSERT(table_value.type == NGDictionary && "Invalid type for table in STORE_INDEXED");
          // ng_log("STORE_INDEXED %p key: %s = %u\n", table_value, slot_key, slot_value->type);
          update_value(arena, table_value, slot_key, slot_value, NG_PARAM3(inst) == 1);
        } else {
          ng_dict_rm(arena, ng_dict(table_value), slot_key);
        }
      } else if(table_value.type == NGArray && index.type == NGInteger){
        ng_array_t *arr = ng_arr(table_value);
        ng_arr_set_v(arr, ng_int(index), slot_value);
      } else if(table_value.type == NGNull) {
        // TODO: check to see if it's normal to do nothing
      } else {
        NG_ASSERT(0 && "Invalid types for STORE_INDEXED");
      }
      break;
    }
    case OP_ITERATE: {
      NG_ASSERT(thread->closure->locals.data[NG_PARAM3(inst)].type == NGInteger && "Invalid type for ITERATE counter");
      int n = ng_int(thread->closure->locals.data[NG_PARAM3(inst)]);
      ng_value_t v_arr = _vm_pop(thread);
      if(v_arr.type == NGArray) {
        ng_array_t *arr = ng_arr(v_arr);
        uint32_t count = ng_arr_count(arr);
        NG_ASSERT(arr && "Invalid type for array in ITERATE");
        thread->closure->locals.data[NG_PARAM3(inst)].value.integer += 1;
        if(n < count) {
          vm_push(thread, ng_arr_v(arr, n));
        } else {
          int jumpAmount = _vm_get_jump_amount(inst);
          thread->closure->pc += jumpAmount;
        }
      } else if (v_arr.type == NGDictionary) {
        ng_dictionary_t *dict = ng_dict(v_arr);
        NG_ASSERT(dict && "Invalid type for dictionary in ITERATE");
        char *key = ng_dict_get_key(dict, n);
        thread->closure->locals.data[NG_PARAM3(inst)].value.integer += 1;
        if(key) {
          ng_value_t val = NG_STR(arena, key);
          vm_push(thread, val);
        } else {
          int jumpAmount = _vm_get_jump_amount(inst);
          thread->closure->pc += jumpAmount;
        }
      } else if (v_arr.type == NGNull) {
          int jumpAmount = _vm_get_jump_amount(inst);
          thread->closure->pc += jumpAmount;
      } else {
        NG_ASSERT(0 && "Invalid type for array in ITERATE");
      }
      break;
    }
    case OP_ITERATEKV: {
      NG_ASSERT(thread->closure->locals.data[NG_PARAM3(inst)].type == NGInteger && "Invalid type for ITERATEKV counter");
      int n = ng_int(thread->closure->locals.data[NG_PARAM3(inst)]);
      ng_value_t v_table = _vm_pop(thread);
      if(v_table.type == NGDictionary) {
        ng_dictionary_t *table = ng_dict(v_table);
        NG_ASSERT(table && "Invalid type for table in ITERATEKV");
        char *key = ng_dict_get_key(table, n);
        thread->closure->locals.data[NG_PARAM3(inst)] = ng_integer(n+1);
        if(key) {
          ng_value_t val = ng_dict_get(table, key);
          vm_push(thread, val);
          vm_push(thread, ng_string(arena, (const uint8_t *)key, (uint32_t)strlen(key)));
        } else {
          int jumpAmount = _vm_get_jump_amount(inst);
          thread->closure->pc += jumpAmount;
        }
      } else if(v_table.type == NGArray) {
        ng_array_t *arr = ng_arr(v_table);
        NG_ASSERT(arr && "Invalid type for array in ITERATEKV");
        thread->closure->locals.data[NG_PARAM3(inst)] = ng_integer(n+1);
        if(n < ng_arr_count(arr)) {
          vm_push(thread, ng_arr_v(arr, n));
          vm_push(thread, ng_integer(n));
        } else {
          int jumpAmount = _vm_get_jump_amount(inst);
          thread->closure->pc += jumpAmount;
        }
      } else if(v_table.type == NGNull) {
        int jumpAmount = _vm_get_jump_amount(inst);
        thread->closure->pc += jumpAmount;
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
      ng_string_t name = c.value.ref_value.name;
      ng_value_t b = _vm_get_const(thread->closure->func, NG_PARAM3(inst));
      vm_math_ref(thread, 0x2b, a, &b); // +
      break;
    }
    case OP_DEC_REF: {
      ng_value_t c = _vm_pop(thread);

      NG_ASSERT(c.type == NGReference);
      ng_value_t* a = c.value.ref_value.value;
      ng_string_t name = c.value.ref_value.name;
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
      vm_push(thread, is_true(cond) ? ng_integer(NG_PARAM3(inst)) : ng_integer(NG_PARAM2(inst)));
      break;
    }
    default: {
      ng_log("Opcode not implemented: 0x%X\n", NG_OP(inst));
      NG_ASSERT(0 && "opcode not implemented");
    }
    }
  }
  if((!thread->closure || (thread->closure->pc >= thread->closure->func->insts.count)) && (thread->callstack.count==0)) {
    thread->state = DEAD;
  }
  return 0;
}

uint32_t _vm_thread_slot() {
  for (uint32_t i = 0; i < state_vm.vm->threads.count; i++) {
    if(state_vm.vm->threads.data[i].state == DEAD) {
      return i;
    }
  }
  return state_vm.vm->threads.count;
}

dink_thread_t* vm_new_thread(void) {
  uint32_t slot = _vm_thread_slot();
  NG_ASSERT(slot < MAX_THREADS && "Thread limit reached");
  NG_ASSERT(state_vm.thread_id.next_id < state_vm.thread_id.end);
  dink_thread_t* thread = &state_vm.vm->threads.data[slot];
  if(slot == state_vm.vm->threads.count) {
    state_vm.vm->threads.count++;
  }
  memset(thread, 0, sizeof(dink_thread_t));
  thread->vm = state_vm.vm;
  thread->pauseable = 1;
  thread->state = RUNNING;
  thread->id = state_vm.thread_id.next_id;
  state_vm.thread_id.next_id++;
  return thread;
}

typedef struct func_params {
  ng_value_t data[10];
  uint8_t count;
} func_params;

void vm_run_with_args(dink_func_closure_t *fun, ...) {
  int i = 0;
  va_list args;
  va_start(args, fun);
  ng_value_t* v;
  while((v = va_arg(args, ng_value_t*))) {
    fun->locals.data[i] = *v;
    i++;
  }
  va_end(args);
  fun->pc = 0;
  vm_run_function(state_vm.vm->arena, vm_new_thread(), fun);
}

void vm_run_with_args2(const char* name, ...) {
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
  while((v = va_arg(args, ng_value_t*))) {
    closure->locals.data[i] = *v;
    i++;
  }
  va_end(args);
  closure->pc = 0;
  vm_run_function(state_vm.vm->arena, t, closure);
}

dink_thread_t* vm_get_thread(uint32_t id) {
  if(id >= state_vm.thread_id.start && id < state_vm.thread_id.next_id) {
    for (uint32_t i = 0; i < state_vm.vm->threads.count; i++) {
      dink_thread_t* thread = &state_vm.vm->threads.data[i];
      if(thread->id == id) {
        return thread;
      }
    }
  }
  return 0;
}

void vm_run_threads(float frame_time_s) {
  for (size_t i = 0; i < state_vm.vm->threads.count; i++) {
    dink_thread_t* thread = &state_vm.vm->threads.data[i];
    if(thread->dying) {
      thread->state = DEAD;
      continue;
    }
    // if(thread->paused && thread->state == RUNNING) {
    //     thread->state = PAUSED;
    // }
    if(thread->state == PAUSED) {
        if(thread->break_kind == BK_TIME) {
          thread->break_time -= (float)frame_time_s;
          if(thread->break_time <= 0.0f) {
              thread->break_time = 0.f;
              thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_FRAMES) {
          thread->break_frames -= 1;
          if(thread->break_frames <= 0) {
              thread->break_frames = 0;
              thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_RUNNING) {
          dink_thread_t* t = vm_get_thread(thread->break_id);
          if(!t || t->state == DEAD) {
              thread->break_id = 0;
              thread->state = RUNNING;
          }
        } else if(thread->break_kind == BK_ANIMATING) {
          thread->break_frames = 0;
          thread->state = RUNNING;
        } else if(thread->break_kind == BK_YACKING) {
          thread->break_frames = 0;
          thread->state = RUNNING;
        } else if(thread->break_kind == BK_TALKING) {
          thread->break_frames = 0;
          thread->state = RUNNING;
        } else if(!thread->paused){
          thread->state = RUNNING;
        }
    } else if(thread->state == RUNNING) {
        vm_run_function(state_vm.vm->arena, thread, thread->closure);
    }
  }
}

static void vm_dump_callstack(dink_thread_t* t) {
  printf("Callstack:\n");
  if(!t->callstack.count) return;
  int i = t->callstack.count - 1;
  int line_index = 0;
  for(; i >= 0; i--) {
    const dink_func_closure_t* closure = &t->callstack.data[i];
    const line_info_t* line = &closure->func->line_infos.data[line_index];
    if(closure->pc > line->to) {
      line = &closure->func->line_infos.data[++line_index];
    }
    printf("  %s @ %s(%d) pc: %d\n", closure->func->name, closure->func->script_name, line->line, closure->pc);
  }
}
#define MAX_STACK     (3000)
#define MAX_NAT_FUNCS (200)
#define MAX_THREADS   (100)
#define MAX_CALLSTACK (100)

struct dink_thread_t;
typedef int32_t (*cmdNativeFunc)(struct dink_thread_t *thread, uint32_t num_params);

typedef struct dink_nat_func_t {
  cmdNativeFunc func;
  ng_string_t name;
  int32_t min_params;
  int32_t max_params;
} dink_nat_func_t;

typedef struct dink_vm_t dink_vm_t;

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
  BK_RUNNING
} break_kind_t;

typedef struct dink_thread_t {
  uint32_t id;
  dink_vm_t* vm;
  dink_func_closure_t* func;
  struct 
  {
    ng_value_t *data[MAX_STACK];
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
  uint8_t dying;
  uint8_t global;
} dink_thread_t;

typedef struct dink_threads_t {
  dink_thread_t data[MAX_THREADS];
  uint32_t count;
} dink_threads_t;

typedef struct dink_vm_t {
  arena_t* arena;
  ng_value_t *root_table;
  dink_t *dink;
  struct 
  {
    dink_nat_func_t data[MAX_NAT_FUNCS];
    uint32_t count;
  } nat_funcs;
  dink_threads_t threads;
} dink_vm_t;

typedef struct ng_room ng_room;

dink_vm_t *vm_init(arena_t *arena, dink_t* dink);
void vm_push(dink_thread_t *thread, ng_value_t *value);
void vm_push_null(dink_thread_t *thread);
void vm_add_native_func(const char* name, int32_t min_params, int32_t max_params, cmdNativeFunc func);
void vm_run_function(arena_t* arena, dink_thread_t *thread, dink_func_closure_t* func);
ng_value_t *vm_get(dink_thread_t *thread, int32_t idx);
ng_room *vm_get_room(dink_thread_t *thread, int32_t idx);
entity_t *vm_get_entity(dink_thread_t *thread, int32_t idx);
dink_thread_t* vm_new_thread(void);
void vm_run_threads(float elapsed_s);
dink_func_closure_t* vm_closure(arena_t *arena, dink_func_t* func, dink_func_closure_t* parent_closure, ng_value_t* table);
void dump(ng_value_t *value, int type);
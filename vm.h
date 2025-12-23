#define MAX_STACK 1000
#define MAX_NAT_FUNCS 100

struct dink_vm_t;
typedef int32_t (*cmdNativeFunc)(struct dink_vm_t *vm, uint32_t num_params);

typedef struct dink_nat_func_t {
  cmdNativeFunc func;
  ng_string_t name;
  int32_t min_params;
  int32_t max_params;
} dink_nat_func_t;

typedef struct dink_vm_t {
  struct 
  {
    ng_value_t *data[MAX_STACK];
    uint32_t count;
  } stack;
  dink_consts_t locals;
  arena_t* arena;
  ng_value_t *root_table;
  ng_value_t *table;
  dink_t *dink;
  ng_packs *packs;
  struct 
  {
    dink_nat_func_t data[MAX_NAT_FUNCS];
    uint32_t count;
  } nat_funcs;
} dink_vm_t;

typedef struct ng_room ng_room;

dink_vm_t *vm_init(arena_t *arena, ng_packs *packs, dink_t* dink);
void vm_push(dink_vm_t *vm, ng_value_t *value);
void vm_add_native_func(dink_vm_t* vm, const char* name, int32_t num_params, cmdNativeFunc func);
void vm_run_function(arena_t* arena, dink_vm_t* vm, dink_func_t* func);
ng_value_t *vm_get(dink_vm_t *vm, int32_t idx);
ng_room *vm_get_room(dink_vm_t *vm, int32_t idx);
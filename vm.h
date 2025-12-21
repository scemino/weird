#define MAX_STACK 1000
typedef struct dink_vm_t {
  struct 
  {
    ng_value_t *data[MAX_STACK];
    uint32_t count;
  } stack;
  dink_consts_t locals;
  ng_dictionary_t *root_table;
  ng_dictionary_t *table;
} dink_vm_t;

void vm_run_function(arena_t* arena, dink_vm_t* vm, dink_func_t* func);
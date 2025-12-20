typedef struct dink_vm_t {
  struct 
  {
    ng_value_t *data[100];
    uint32_t count;
  } stack;
  ng_dictionary_t *table;
} dink_vm_t;

void vm_run_function(arena_t* arena, dink_vm_t* vm, dink_func_t* func);
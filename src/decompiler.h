static const char* dcmp_last_script_header = NULL;

static void dcmp_emit_script_header_once(const char* script_name) {
    if (!script_name) {
        return;
    }
    if (dcmp_last_script_header && strcmp(dcmp_last_script_header, script_name) == 0) {
        return;
    }
    fprintf(stdout, "// %s\n", script_name);
    dcmp_last_script_header = script_name;
}
// TODO: this file is a mess, needs to be cleaned up and organized better
#ifdef _WIN32
#include <windows.h>
void make_dir(const char* path) {
    CreateDirectoryA(path, NULL);
}
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
void make_dir(const char* path) {
    mkdir(path, 0755);
}
#else
#error "Platform not supported"
#endif

#define MAX_STACK_SIZE 256

typedef struct dcmp_basic_block dcmp_basic_block;

/// @brief Represents a basic block in a function's control flow graph
typedef struct dcmp_basic_block {
    uint32_t start;                       // The index of the first instruction in the block
    uint32_t end;                         // The index of the instruction after the last instruction in the block (exclusive)
    dcmp_basic_block** successors;        // List of successor blocks in the control flow graph
    dcmp_basic_block** predecessors;      // List of predecessor blocks in the control flow graph
    dcmp_basic_block* idom;               // immediate dominator
    dcmp_basic_block** idom_children;     // children in the dominator tree
    dcmp_basic_block** df;                // dominance frontier
    int postorder_num;
    dcmp_basic_block *ipostdom;           // immediate post-dominator
    dcmp_basic_block** ipostdom_children; // children in the post-dominator tree
    int rev_postorder_num;             // postorder number in the reverse CFG (for post-dominator computation)
} dcmp_basic_block;

// /// @brief Represents an edge in the control flow graph between two basic blocks
// typedef struct dcmp_edge {
//     dcmp_basic_block* from; // The source basic block of the edge
//     dcmp_basic_block* to; // The destination basic block of the edge
// } dcmp_edge;

/// @brief Represents the state of the decompiler while analyzing a function
typedef enum dcmp_loop_kind {
    LOOP_WHILE,     /* while (cond) { ... }            */
    LOOP_DO_WHILE,  /* do { ... } while (cond)         */
    LOOP_FOR,       /* for (init; cond; incr) { ... }  */
    LOOP_INFINITE,  /* do { ... }                      */
    LOOP_FOREACH,     /* foreach (var in iterable) { ... } */
} dcmp_loop_kind;

/// @brief Represents a loop in a function's control flow graph
typedef struct dcmp_loop {
    dcmp_loop_kind    kind;         // The kind of loop (while, do-while, for, infinite)
    dcmp_basic_block  *header;      // The header block of the loop
    dcmp_basic_block  *latch;       // The latch block of the loop
    dcmp_basic_block  *exit;        // The exit block of the loop
    dcmp_basic_block  *body;        // The body block of the loop

    dcmp_basic_block  **blocks;     // List of blocks in the loop
    dcmp_basic_block  *incr_block;  // The increment block of the loop
    uint32_t incr_start_idx;
    uint32_t incr_end_idx;

    // For LOOP_FOR init extraction: the pre-header block (outside the loop)
    // that contains the iterator initialisation.  Pre-marked as emitted so the
    // CFG traversal skips it; the LOOP_FOR emitter handles its content.
    dcmp_basic_block  *pre_header;   // may be NULL
    int               init_start_idx;// index of first instruction of the init expr
    int               init_end_idx;  // index of STORE_LOCAL (exclusive upper bound)
    uint32_t          init_slot;     // local slot being initialised
    uint8_t           init_store_op; // OP_STORE_LOCAL or OP_SET_LOCAL
    uint32_t          init_const_idx;// const index for OP_SET_LOCAL, UINT32_MAX otherwise

    // Set to true when the incr instruction(s) were successfully emitted in the
    // for-header.  When incr_block == body, dcmp_emit_block_inside_loop uses
    // this to stop body emission at incr_start_idx and suppress the trailing
    // backward-jump "continue".
    bool              incr_absorbed; // true when incr is in the for(;;) header
} dcmp_loop;

/// @brief Represents a set of loops found in a function
typedef struct dcmp_loop_set {
    dcmp_loop **loops; // List of loops in the function
} dcmp_loop_set;

/// @brief Represents a back edge in the control flow graph, which indicates the presence of a loop
typedef struct dcmp_back_edge {
    dcmp_basic_block *tail; // The tail block of the back edge (the block that jumps back to the header)
    dcmp_basic_block *header; // The header block of the back edge (the block that is jumped to, which dominates the tail)
} dcmp_back_edge;

typedef struct dcmp_leader {
    uint32_t key; // The index of the instruction that is a leader
    uint32_t value;
} dcmp_leader;

typedef struct dcmp_stack {
    dk_expr* data[MAX_STACK_SIZE];
    uint16_t size;
} dcmp_stack;

/// @brief Represents the state of the decompiler while analyzing a function
typedef struct dcmp_decompiler {
    arena_t* arena;           // Memory arena for allocations
    dink_t* dink;
    dink_func_t* func;        // The function being analyzed
    dcmp_leader* leaders;        // List of leader instruction indices in the function's instruction stream
    dcmp_basic_block* blocks; // List of basic blocks in the function
    dcmp_back_edge* back_edges;    // List of back edges in the function

    dcmp_stack stack;
    dcmp_loop_set loops;
    uint16_t indent;
    FILE* out;
    bool local_declared[256];
    bool local_name_set[256];
    bool local_hidden[256];
    uint16_t local_ssa_version[256];
    bool ssa_enabled;
    ng_string_t local_name[256];
    uint8_t foreach_skip_store_local;
    struct dcmp_decompiler *parent; // Parent decompiler (for nested functions)
} dcmp_decompiler;

typedef enum dcmp_if_kind {
    IF_THEN_ELSE, /* if (c) { A } else { B }  */
    IF_THEN, /* if (c) { A }    */  
    IF_INVERTED,  /* if (!c) { B }  (condition inversée) */
} dcmp_if_kind;

typedef struct dcmp_if_shape {
    dcmp_if_kind kind;
    dcmp_basic_block *then_block;   
    dcmp_basic_block *else_block;   
    dcmp_basic_block *merge;    
    bool negate; // whether the condition needs to be negated (for inverted if)    
    dk_expr *condition;
} dcmp_if_shape;

typedef enum dcmp_color { COLOR_WHITE, COLOR_GREY, COLOR_BLACK } dcmp_color;

typedef struct {
    int   container_slot;   
    int   val_slot;         
    int   key_slot;         
    dk_expr *container_expr;
} ForeachInfo;

static dcmp_decompiler* dcmp_init(arena_t* arena, dink_t* dink, dink_func_t* func);

static void dcmp_find_leaders(dcmp_decompiler* decompiler);
static void dcmp_build_blocks(dcmp_decompiler* decompiler);
static void dcmp_find_back_edges(dcmp_decompiler* decompiler);
static void dcmp_loops_find(dcmp_decompiler* decompiler);

static int dcmp_get_jump_amount(uint32_t inst);
static int dcmp_uint32(const void* a, const void* b);
static dcmp_basic_block* dcmp_build_block(dcmp_decompiler* decompiler, uint32_t index);
static bool dcmp_in_block(dcmp_basic_block** blocks, dcmp_basic_block* block);
static void dcmp_dfs_backedges(dcmp_decompiler* decompiler, dcmp_basic_block* b, dcmp_color *color, uint32_t n);
static void dcmp_dump_blocks(dcmp_decompiler* decompiler, FILE* file);
static bool dcmp_dominates(dcmp_decompiler* decompiler, dcmp_basic_block *d, dcmp_basic_block *n);
static bool dcmp_arrfind(dcmp_basic_block** blocks, dcmp_basic_block* block);
static dcmp_loop *dcmp_natural_loop(dcmp_decompiler* decompiler, dcmp_basic_block *header, dcmp_basic_block *tail);
static void dcmp_classify_loop(dcmp_decompiler* decompiler, dcmp_loop *loop);
static bool is_foreach_header(dcmp_decompiler *decompiler, const dcmp_basic_block*b);
static void dcmp_loops_print(const dcmp_loop_set *ls);
static void dcmp_decompile_func(dink_t* dink, ng_string_t name, ng_string_t guid_name, FILE* file, dcmp_decompiler *parent);
static void dcmp_decompile_root(dink_t* dink, dink_func_t* func, FILE* file);
static void dcmp_decompile(dink_t* dink, uint32_t start, uint32_t end, FILE* file);
static void dcmp_decompile_to_dir(const char* path, const char* dir);
static dk_expr *dcmp_extract_condition(dcmp_decompiler *decompiler, const dcmp_basic_block *header, bool negate);
static void dcmp_emit_indent(dcmp_decompiler *decompiler);
static void dcmp_emit_line(dcmp_decompiler *decompiler, const char *fmt, ...);
static void dcmp_emit_condition(dcmp_decompiler *decompiler, const dcmp_basic_block *header);
static void dcmp_emit_block(dcmp_decompiler *decompiler, dcmp_basic_block *b, dcmp_basic_block *stop, bool* emitted);
static void dcmp_emit_if(dcmp_decompiler* decompiler, dcmp_basic_block *header, dcmp_basic_block *stop, bool *emitted);
static void dcmp_emit_loop(dcmp_decompiler *decompiler, dcmp_basic_block *b, dcmp_loop *l, bool* emitted);
static void emit_foreach(dcmp_decompiler *decompiler, dcmp_loop *l, bool *emitted);
static bool dcmp_block_has_side_effect_setup_before_condition(dcmp_decompiler *decompiler, const dcmp_basic_block *header);
static void dcmp_emit_one(dcmp_decompiler *decompiler, uint32_t opcode);
static void dcmp_print_literal(ng_value_t value);
static void dcmp_print_escaped_string(ng_string_t s);
static void cfg_compute_ipostdom(dcmp_decompiler *decompiler, int* po_counter);
dk_expr* dcmp_stack_pop(dcmp_stack *s);
dk_expr* dcmp_stack_push(dcmp_stack *s, dk_expr *expr);
static void dcmp_print_expr(const dk_expr* expr);
static dink_func_t* dcmp_find_func_by_guid(dcmp_decompiler *decompiler, ng_string_t guid);
static int dcmp_find_func_index_by_guid(dink_t *dink, ng_string_t guid);
static ng_string_t dcmp_local_slot_name(dcmp_decompiler *decompiler, uint32_t slot);
static bool dcmp_op_uses_const_pool(uint8_t op);
static bool dcmp_try_find_root_upvar_name(dink_t *dink, const char *script_name, uint32_t slot, ng_string_t *out);
static void dcmp_print_inline_func_expr(dcmp_decompiler *decompiler, ng_string_t guid);
static ng_string_t dcmp_root_inline_guid_lambda_text(dink_t *dink, ng_string_t guid, uint16_t indent);
static ng_string_t dcmp_root_inline_guid_lambda_full_text(dink_t *dink, ng_string_t guid);
static dk_expr* dcmp_extract_lambda_expr(dcmp_decompiler *decompiler);
static bool dcmp_extract_value_return_expr(dcmp_decompiler *decompiler, const dcmp_basic_block *b, dk_expr **out_expr);
static dk_expr* dcmp_extract_cfg_expr(dcmp_decompiler *decompiler, dcmp_basic_block *entry);
static bool dcmp_is_if_header(const dcmp_basic_block*b, const dink_insts_t *instrs);
static dcmp_if_shape dcmp_classify_if(dcmp_decompiler *decompiler, const dcmp_basic_block *header);
static bool dcmp_header_selector_eq_int_const(dcmp_decompiler *decompiler, const dcmp_basic_block *header, int *out_value);
static dk_expr *dcmp_expr_ternary(dcmp_decompiler *decompiler, dk_expr *cond, dk_expr *then_expr, dk_expr *else_expr);
static bool dcmp_block_is_pure_selector_expr(dcmp_decompiler *decompiler, const dcmp_basic_block *b);
static bool dcmp_extract_block_expr(dcmp_decompiler *decompiler, const dcmp_basic_block *b, dk_expr **out_expr);
static bool dcmp_extract_selector_arm_expr(dcmp_decompiler *decompiler, const dcmp_basic_block *b, const dcmp_basic_block *merge, dk_expr **out_expr);
static bool dcmp_block_terminal_jump_is_backward(dcmp_decompiler *decompiler, const dcmp_basic_block *b);
static bool dcmp_is_value_return_block(dcmp_decompiler *decompiler, const dcmp_basic_block *b);
static dk_expr *dcmp_expr_null(dcmp_decompiler *decompiler);
static dk_expr* expr_bool(dcmp_decompiler* decompiler, bool value);
static dk_expr *dcmp_simplify_condition(dcmp_decompiler* decompiler, dk_expr *exp);
bool loop_has_block(const dcmp_loop *l, const dcmp_basic_block *b);
dk_expr *dcmp_expr_binop(dcmp_decompiler *decompiler, dk_math_op op, dk_expr *left, dk_expr *right);
dk_expr *dcmp_stack_peek(const dcmp_stack *s);
static int find_condition_start(const dcmp_basic_block* header, const dink_insts_t *instrs);
static int emit_instrs_sc(dcmp_decompiler *decompiler, int start, int end);

/// @brief Initialize a decompiler instance
/// @param arena Memory arena to use for allocations
/// @return Pointer to the initialized decompiler
static bool dcmp_is_identifier_string(ng_string_t s) {
    if (s.size == 0 || !s.data) {
        return false;
    }
    char c0 = s.data[0];
    if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_')) {
        return false;
    }
    for (uint32_t i = 1; i < s.size; i++) {
        char c = s.data[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return true;
}

static bool dcmp_string_has_space(ng_string_t s) {
    if (!s.data) {
        return false;
    }
    for (uint32_t i = 0; i < s.size; i++) {
        if (s.data[i] == ' ') {
            return true;
        }
    }
    return false;
}

static bool dcmp_const_string_equals(dcmp_decompiler *decompiler, uint32_t const_index, const char *s) {
    if (const_index >= decompiler->func->consts.count) {
        return false;
    }
    ng_value_t v = decompiler->func->consts.data[const_index];
    if (v.type != NGString) {
        return false;
    }
    ng_string_t sv = *v.value.string;
    size_t n = strlen(s);
    return sv.size == n && memcmp(sv.data, s, n) == 0;
}

static bool dcmp_ng_string_equal(ng_string_t a, ng_string_t b) {
    if (a.size != b.size) {
        return false;
    }
    if (a.size == 0) {
        return true;
    }
    return memcmp(a.data, b.data, a.size) == 0;
}

static bool dcmp_local_name_taken(dcmp_decompiler *decompiler, uint32_t except_slot, ng_string_t name) {
    for (uint32_t s = 1; s < 256; s++) {
        if (s == except_slot || !decompiler->local_name_set[s]) {
            continue;
        }
        if (dcmp_ng_string_equal(decompiler->local_name[s], name)) {
            return true;
        }
    }
    return false;
}

static bool dcmp_slot_has_direct_opcode_name_source(dcmp_decompiler *decompiler, uint32_t slot);

static void dcmp_set_local_slot_name(dcmp_decompiler *decompiler, uint32_t slot, ng_string_t name) {
    if (slot >= 256 || !dcmp_is_identifier_string(name)) {
        return;
    }

    bool name_is_generated = false;
    if (name.size > 5 && memcmp(name.data, "local", 5) == 0) {
        name_is_generated = true;
        for (uint32_t i = 5; i < name.size; i++) {
            char c = name.data[i];
            if (c < '0' || c > '9') {
                name_is_generated = false;
                break;
            }
        }
    }

    if (decompiler->local_name_set[slot]) {
        ng_string_t cur = decompiler->local_name[slot];
        bool cur_is_generated = false;
        if (cur.size > 5 && memcmp(cur.data, "local", 5) == 0) {
            cur_is_generated = true;
            for (uint32_t i = 5; i < cur.size; i++) {
                char c = cur.data[i];
                if (c < '0' || c > '9') {
                    cur_is_generated = false;
                    break;
                }
            }
        }

        // Only hard-protect names that come directly from opcode sources.
        // Otherwise, allow later semantic refinement as long as it is not a downgrade
        // to a generated localN name.
        if (!cur_is_generated) {
            if (dcmp_slot_has_direct_opcode_name_source(decompiler, slot)) {
                return;
            }
            if (name_is_generated) {
                return;
            }
        } else if (name_is_generated) {
            return;
        }
    }

    if (dcmp_local_name_taken(decompiler, slot, name)) {
        name = str_format(decompiler->arena, "%.*s_%u", (int)name.size, name.data, slot);
    }
    decompiler->local_name_set[slot] = true;
    decompiler->local_name[slot] = name;
}

static bool dcmp_const_index_used_in_instructions(dcmp_decompiler *decompiler, uint32_t const_index) {
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint32_t op = inst & 0x3f;
        if (dcmp_op_uses_const_pool(op) && NG_PARAM3(inst) == const_index) {
            return true;
        }
        if (op == OP_ADD_LOCAL && NG_PARAM2(inst) == const_index) {
            return true;
        }
    }
    return false;
}

// Returns true when a const index is used as a symbol name operand
// (e.g. PUSH_VAR/PUSH_GLOBAL/PUSH_FUNCTION), not as data.
static bool dcmp_const_index_used_as_symbol(dcmp_decompiler *decompiler, uint32_t const_index) {
    if (!decompiler || !decompiler->func || const_index >= decompiler->func->consts.count) {
        return false;
    }
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint8_t op = inst & 0x3f;
        if ((op == OP_PUSH_VAR || op == OP_PUSH_GLOBAL || op == OP_PUSH_FUNCTION)
                && NG_PARAM3(inst) == const_index) {
            return true;
        }
    }
    return false;
}

static bool dcmp_is_global_like_name(ng_string_t s) {
    // Reject all names starting with underscore (global state or internal names, not parameters)
    if (s.size >= 1 && s.data[0] == '_') return true;
    return false;
}

static bool dcmp_starts_with(ng_string_t s, const char *prefix) {
    size_t n = strlen(prefix);
    return s.size >= n && memcmp(s.data, prefix, n) == 0;
}

static bool dcmp_ends_with(ng_string_t s, const char *suffix) {
    size_t n = strlen(suffix);
    if (s.size < n) {
        return false;
    }
    return memcmp(s.data + s.size - n, suffix, n) == 0;
}

static bool dcmp_is_generated_local_name(ng_string_t s) {
    if (!dcmp_starts_with(s, "local")) {
        return false;
    }
    if (s.size == 5) {
        return false;
    }
    for (uint32_t i = 5; i < s.size; i++) {
        char c = s.data[i];
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

static ng_string_t dcmp_singularize_name(arena_t *arena, ng_string_t plural) {
    if (plural.size > 1 && plural.data[plural.size - 1] == 's') {
        return str_format(arena, "%.*s", (int)(plural.size - 1), plural.data);
    }
    return plural;
}

static bool dcmp_find_const_ident(dcmp_decompiler *decompiler, const char *ident, ng_string_t *out) {
    for (uint32_t i = 0; i < decompiler->func->consts.count; i++) {
        ng_value_t v = decompiler->func->consts.data[i];
        if (v.type != NGString) {
            continue;
        }
        ng_string_t s = *v.value.string;
        size_t n = strlen(ident);
        if (s.size == n && memcmp(s.data, ident, n) == 0) {
            *out = s;
            return true;
        }
    }
    return false;
}

static bool dcmp_has_call_pattern(dcmp_decompiler *decompiler, uint32_t slot, const char *callee, uint32_t argc) {
    for (uint32_t i = 0; i + 2 < decompiler->func->insts.count; i++) {
        uint32_t i0 = decompiler->func->insts.data[i + 0];
        uint32_t i1 = decompiler->func->insts.data[i + 1];
        uint32_t i2 = decompiler->func->insts.data[i + 2];
        if ((i0 & 0x3f) != OP_PUSH_LOCAL || NG_PARAM3(i0) != slot) {
            continue;
        }
        if ((i1 & 0x3f) != OP_PUSH_VAR) {
            continue;
        }
        uint32_t ci = NG_PARAM3(i1);
        if (!dcmp_const_string_equals(decompiler, ci, callee)) {
            continue;
        }
        if ((i2 & 0x3f) != OP_FCALL || NG_PARAM3(i2) != argc) {
            continue;
        }
        return true;
    }
    return false;
}

static bool dcmp_has_gameprop_key_pattern(dcmp_decompiler *decompiler, uint32_t slot, const char *key) {
    for (uint32_t i = 0; i + 3 < decompiler->func->insts.count; i++) {
        uint32_t i0 = decompiler->func->insts.data[i + 0];
        uint32_t i1 = decompiler->func->insts.data[i + 1];
        uint32_t i2 = decompiler->func->insts.data[i + 2];
        uint32_t i3 = decompiler->func->insts.data[i + 3];
        if ((i0 & 0x3f) != OP_PUSH_CONST) {
            continue;
        }
        if (!dcmp_const_string_equals(decompiler, NG_PARAM3(i0), key)) {
            continue;
        }
        if ((i1 & 0x3f) != OP_PUSH_LOCAL || NG_PARAM3(i1) != slot) {
            continue;
        }
        if ((i2 & 0x3f) != OP_PUSH_VAR && (i2 & 0x3f) != OP_PUSH_GLOBAL) {
            continue;
        }
        if (!dcmp_const_string_equals(decompiler, NG_PARAM3(i2), "gameprop")) {
            continue;
        }
        if ((i3 & 0x3f) != OP_FCALL || NG_PARAM3(i3) != 2) {
            continue;
        }
        return true;
    }
    return false;
}

static uint32_t dcmp_count_local_in_point_calls(dcmp_decompiler *decompiler, uint32_t slot) {
    uint32_t count = 0;
    for (uint32_t i = 2; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_FCALL || NG_PARAM3(inst) != 2) {
            continue;
        }

        uint32_t callee_inst = decompiler->func->insts.data[i - 1];
        uint8_t callee_op = callee_inst & 0x3f;
        if (callee_op != OP_PUSH_VAR && callee_op != OP_PUSH_GLOBAL) {
            continue;
        }
        if (!dcmp_const_string_equals(decompiler, NG_PARAM3(callee_inst), "point")) {
            continue;
        }

        int32_t start = (int32_t)i - 8;
        if (start < 0) start = 0;
        for (int32_t j = (int32_t)i - 2; j >= start; j--) {
            uint32_t prev = decompiler->func->insts.data[j];
            if ((prev & 0x3f) == OP_PUSH_LOCAL && NG_PARAM3(prev) == slot) {
                count++;
                break;
            }
        }
    }
    return count;
}

static uint32_t dcmp_count_push_local_uses(dcmp_decompiler *decompiler, uint32_t slot) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) == OP_PUSH_LOCAL && NG_PARAM3(inst) == slot) {
            count++;
        }
    }
    return count;
}

static uint32_t dcmp_count_store_const_local(dcmp_decompiler *decompiler, uint32_t slot, int32_t value) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint32_t ci = 0xFFFFFFFF;

        if ((inst & 0x3f) == OP_SET_LOCAL) {
            if (NG_PARAM2(inst) != slot) {
                continue;
            }
            ci = NG_PARAM3(inst);
        } else if ((inst & 0x3f) == OP_STORE_LOCAL) {
            if (NG_PARAM3(inst) != slot || i == 0) {
                continue;
            }
            uint32_t prev = decompiler->func->insts.data[i - 1];
            if ((prev & 0x3f) != OP_PUSH_CONST) {
                continue;
            }
            ci = NG_PARAM3(prev);
        } else {
            continue;
        }

        if (ci >= decompiler->func->consts.count) {
            continue;
        }
        ng_value_t cv = decompiler->func->consts.data[ci];
        if (cv.type == NGInteger && cv.value.integer == value) {
            count++;
        }
    }
    return count;
}

static bool dcmp_has_add_local_for_slot(dcmp_decompiler *decompiler, uint32_t slot) {
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) == OP_ADD_LOCAL && NG_PARAM2(inst) == slot) {
            return true;
        }
    }
    return false;
}

static bool dcmp_has_iterate_soon(dcmp_decompiler *decompiler, uint32_t from_idx, uint32_t max_lookahead) {
    uint32_t end = from_idx + max_lookahead;
    if (end > decompiler->func->insts.count) {
        end = decompiler->func->insts.count;
    }
    for (uint32_t i = from_idx; i < end; i++) {
        uint8_t op = decompiler->func->insts.data[i] & 0x3f;
        if (op == OP_ITERATE || op == OP_ITERATEKV) {
            return true;
        }
    }
    return false;
}

static bool dcmp_has_controller_const_window(dcmp_decompiler *decompiler, uint32_t end_idx, uint32_t window) {
    int32_t start = (int32_t)end_idx - (int32_t)window;
    if (start < 0) start = 0;
    bool has_controller = false;
    bool has_controllerui = false;
    for (int32_t i = (int32_t)end_idx; i >= start; i--) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_PUSH_CONST) {
            continue;
        }
        uint32_t ci = NG_PARAM3(inst);
        if (dcmp_const_string_equals(decompiler, ci, "controller")) {
            has_controller = true;
        } else if (dcmp_const_string_equals(decompiler, ci, "controllerui")) {
            has_controllerui = true;
        }
        if (has_controller && has_controllerui) {
            return true;
        }
    }
    return false;
}

static ng_string_t dcmp_normalize_symbol_name(ng_string_t s) {
    while (s.size > 0 && s.data[0] == '_') {
        s.data++;
        s.size--;
    }
    if (s.size > 2 && s.data[1] == '_' && (s.data[0] == 'r' || s.data[0] == 'g')) {
        s.data += 2;
        s.size -= 2;
    }
    return s;
}

static void dcmp_try_infer_local_names_from_direct_source(dcmp_decompiler *decompiler) {
    for (uint32_t i = 1; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }

        uint32_t slot = NG_PARAM3(inst);
        if (slot >= 256) {
            continue;
        }
        if (decompiler->local_name_set[slot] && !dcmp_is_generated_local_name(decompiler->local_name[slot])) {
            continue;
        }

        uint32_t src_inst = decompiler->func->insts.data[i - 1];
        uint8_t src_op = src_inst & 0x3f;
        if (src_op != OP_PUSH_VAR && src_op != OP_PUSH_GLOBAL && src_op != OP_PUSH_FUNCTION && src_op != OP_PUSH_UPVAR) {
            continue;
        }

        if (src_op == OP_PUSH_FUNCTION) {
            uint32_t ci = NG_PARAM3(src_inst);
            if (ci >= decompiler->func->consts.count) {
                continue;
            }
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type != NGString) {
                continue;
            }

            dink_func_t *f = dcmp_find_func_by_guid(decompiler, *cv.value.string);
            if (!f || !f->name) {
                continue;
            }

            ng_string_t candidate = (ng_string_t){ .data = (uint8_t *)f->name, .size = (uint32_t)strlen(f->name) };
            candidate = dcmp_normalize_symbol_name(candidate);
            if (!dcmp_is_identifier_string(candidate)
                    || dcmp_is_generated_local_name(candidate)
                    || dcmp_is_global_like_name(candidate)
                    || str_cequals(candidate, "lamda")) {
                continue;
            }

            dcmp_set_local_slot_name(decompiler, slot, candidate);
            continue;
        }

        if (src_op == OP_PUSH_UPVAR) {
            uint32_t upvar_slot = NG_PARAM3(src_inst);
            uint32_t closure = NG_PARAM2(src_inst);
            dcmp_decompiler *ancestor = decompiler->parent;
            for (uint32_t depth = 1; depth < closure && ancestor; depth++) {
                ancestor = ancestor->parent;
            }

            if (ancestor && upvar_slot < 256 && ancestor->local_name_set[upvar_slot]) {
                ng_string_t candidate = ancestor->local_name[upvar_slot];
                if (!dcmp_is_identifier_string(candidate)
                        || dcmp_is_generated_local_name(candidate)
                        || dcmp_is_global_like_name(candidate)
                        || dcmp_local_name_taken(decompiler, slot, candidate)) {
                    continue;
                }
                dcmp_set_local_slot_name(decompiler, slot, candidate);
                continue;
            }

            bool iterated_soon = false;
            uint32_t iter_idx = 0xFFFFFFFF;
            uint32_t scan_end = i + 1 + 12;
            if (scan_end > decompiler->func->insts.count) scan_end = decompiler->func->insts.count;
            for (uint32_t j = i + 1; j + 1 < scan_end; j++) {
                uint32_t j0 = decompiler->func->insts.data[j];
                uint32_t j1 = decompiler->func->insts.data[j + 1];
                if ((j0 & 0x3f) == OP_PUSH_LOCAL && NG_PARAM3(j0) == slot
                        && ((j1 & 0x3f) == OP_ITERATE || (j1 & 0x3f) == OP_ITERATEKV)) {
                    iterated_soon = true;
                    iter_idx = j + 1;
                    break;
                }
            }
            if (!iterated_soon) {
                continue;
            }

            uint32_t first_body_ci = 0xFFFFFFFF;
            uint32_t body_end = iter_idx + 1 + 30;
            if (body_end > decompiler->func->insts.count) body_end = decompiler->func->insts.count;
            for (uint32_t j = iter_idx + 1; j < body_end; j++) {
                uint32_t ji = decompiler->func->insts.data[j];
                if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
                uint32_t ci = NG_PARAM3(ji);
                if (ci >= decompiler->func->consts.count) continue;
                ng_value_t cv = decompiler->func->consts.data[ci];
                if (cv.type == NGString) {
                    first_body_ci = ci;
                    break;
                }
            }
            if (first_body_ci == 0xFFFFFFFF || first_body_ci == 0) {
                continue;
            }

            ng_string_t best = {0};
            uint32_t best_score = 0;
            for (uint32_t ci = 0; ci < first_body_ci; ci++) {
                if (dcmp_const_index_used_in_instructions(decompiler, ci)) continue;
                ng_value_t cv = decompiler->func->consts.data[ci];
                if (cv.type != NGString) continue;
                ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
                if (!dcmp_is_identifier_string(s)
                        || dcmp_is_generated_local_name(s)
                        || dcmp_is_global_like_name(s)
                        || s.size <= 1) {
                    continue;
                }
                uint32_t score = s.size;
                for (uint32_t c = 0; c < s.size; c++) {
                    if (s.data[c] == '_') {
                        score += 2;
                        break;
                    }
                }
                if (score >= best_score) {
                    best_score = score;
                    best = s;
                }
            }
            if (best.size == 0 || dcmp_local_name_taken(decompiler, slot, best)) {
                continue;
            }
            dcmp_set_local_slot_name(decompiler, slot, best);
            continue;
        }

        uint32_t ci = NG_PARAM3(src_inst);
        if (ci >= decompiler->func->consts.count) {
            continue;
        }
        ng_value_t cv = decompiler->func->consts.data[ci];
        if (cv.type != NGString) {
            continue;
        }

        ng_string_t candidate = dcmp_normalize_symbol_name(*cv.value.string);

        if (slot <= decompiler->func->param_count && ci > 0) {
            uint32_t prev_used_ci = 0xFFFFFFFF;
            for (uint32_t k = 0; k < ci; k++) {
                if (dcmp_const_index_used_in_instructions(decompiler, k)) {
                    prev_used_ci = k;
                }
            }

            uint32_t best_ci = 0xFFFFFFFF;
            uint32_t start = (prev_used_ci == 0xFFFFFFFF) ? 0 : (prev_used_ci + 1);
            for (uint32_t k = start; k < ci; k++) {
                if (dcmp_const_index_used_in_instructions(decompiler, k)) {
                    continue;
                }
                ng_value_t kv = decompiler->func->consts.data[k];
                if (kv.type != NGString) {
                    continue;
                }
                ng_string_t ks = dcmp_normalize_symbol_name(*kv.value.string);
                if (!dcmp_is_identifier_string(ks)
                        || dcmp_is_generated_local_name(ks)
                        || dcmp_is_global_like_name(ks)) {
                    continue;
                }
                best_ci = k;
            }

            if (best_ci != 0xFFFFFFFF) {
                candidate = dcmp_normalize_symbol_name(*decompiler->func->consts.data[best_ci].value.string);
            }
        }

        if (!dcmp_is_identifier_string(candidate)
                || dcmp_is_generated_local_name(candidate)
                || dcmp_is_global_like_name(candidate)) {
            continue;
        }

        dcmp_set_local_slot_name(decompiler, slot, candidate);
    }
}

static void dcmp_try_infer_single_actor_param(dcmp_decompiler *decompiler) {
    if (decompiler->func->param_count != 1 || decompiler->local_name_set[1]) {
        return;
    }
    if (!decompiler->func->name || strstr(decompiler->func->name, "Actor") == 0) {
        return;
    }

    ng_string_t actor_ident = {0};
    if (!dcmp_find_const_ident(decompiler, "actor", &actor_ident)) {
        return;
    }

    dcmp_set_local_slot_name(decompiler, 1, actor_ident);
}

static void dcmp_try_infer_name_actor_params(dcmp_decompiler *decompiler) {
    if (decompiler->func->param_count != 2) {
        return;
    }
    if (decompiler->local_name_set[1] || decompiler->local_name_set[2]) {
        return;
    }

    ng_string_t name_ident = {0};
    ng_string_t actor_ident = {0};
    if (!dcmp_find_const_ident(decompiler, "name", &name_ident)) {
        return;
    }
    if (!dcmp_find_const_ident(decompiler, "actor", &actor_ident)) {
        return;
    }

    // Pattern seen in actor definition helper: is_string(param1) and is_table(param2)
    if (!dcmp_has_call_pattern(decompiler, 1, "is_string", 1)) {
        return;
    }
    if (!dcmp_has_call_pattern(decompiler, 2, "is_table", 1)) {
        return;
    }

    dcmp_set_local_slot_name(decompiler, 1, name_ident);
    dcmp_set_local_slot_name(decompiler, 2, actor_ident);
}

static void dcmp_try_infer_param_names_from_consts(dcmp_decompiler *decompiler) {
    uint32_t pcount = decompiler->func->param_count;
    if (pcount == 0 || pcount > 32) {
        return;
    }
    if (decompiler->func->consts.count > 32) {
        return;
    }

    for (uint32_t slot = 1; slot <= pcount; slot++) {
        if (decompiler->local_name_set[slot]) {
            return;
        }
    }

    ng_string_t cand[32] = {0};
    uint32_t cand_count = 0;

    for (uint32_t i = 0; i < decompiler->func->consts.count; i++) {
        ng_value_t v = decompiler->func->consts.data[i];
        if (v.type != NGString) {
            continue;
        }
        if (dcmp_const_index_used_in_instructions(decompiler, i)) {
            continue;
        }

        ng_string_t s = *v.value.string;
        if (!dcmp_is_identifier_string(s)) {
            continue;
        }
        if (dcmp_is_global_like_name(s)) {
            continue;
        }

        bool dup = false;
        for (uint32_t j = 0; j < cand_count; j++) {
            if (cand[j].size == s.size && memcmp(cand[j].data, s.data, s.size) == 0) {
                dup = true;
                break;
            }
        }
        if (dup) {
            continue;
        }

        cand[cand_count++] = s;
        if (pcount > 1 && cand_count == pcount) {
            break;
        }
    }

    if (pcount == 1) {
        for (uint32_t i = 0; i < cand_count; i++) {
            if (cand[i].size == 5 && memcmp(cand[i].data, "value", 5) == 0) {
                dcmp_set_local_slot_name(decompiler, 1, cand[i]);
                return;
            }
        }

        // Generic fallback for single-parameter functions: if we have orphan
        // identifier candidates, the earliest one is usually the semantic
        // parameter name (e.g. from_door).
        if (cand_count >= 1) {
            dcmp_set_local_slot_name(decompiler, 1, cand[0]);
            return;
        }
    }

    if (cand_count != pcount) {
        return;
    }

    // Map candidate names to parameter slots by first bytecode use order.
    // This follows the observed PUSH_LOCAL access order rather than assuming
    // candidate index i always maps to slot i+1.
    uint32_t slot_order[32] = {0};
    uint32_t slot_order_count = 0;
    for (uint32_t i = 0; i < decompiler->func->insts.count && slot_order_count < pcount; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint8_t op = inst & 0x3f;
        if (op != OP_PUSH_LOCAL && op != OP_PUSH_LOCALREF) {
            continue;
        }
        uint32_t slot = NG_PARAM3(inst);
        if (slot < 1 || slot > pcount) {
            continue;
        }
        bool seen = false;
        for (uint32_t j = 0; j < slot_order_count; j++) {
            if (slot_order[j] == slot) {
                seen = true;
                break;
            }
        }
        if (seen) {
            continue;
        }
        slot_order[slot_order_count++] = slot;
    }

    if (slot_order_count == pcount) {
        for (uint32_t i = 0; i < pcount; i++) {
            dcmp_set_local_slot_name(decompiler, slot_order[i], cand[i]);
        }
        return;
    }

    for (uint32_t i = 0; i < pcount; i++) {
        dcmp_set_local_slot_name(decompiler, i + 1, cand[i]);
    }
}

static void dcmp_try_infer_this_slot_name(dcmp_decompiler *decompiler) {
    if (decompiler->local_name_set[0] && !dcmp_is_generated_local_name(decompiler->local_name[0])) {
        return;
    }

    bool uses_slot0 = false;
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint8_t op = inst & 0x3f;
        if ((op == OP_PUSH_LOCAL || op == OP_PUSH_LOCALREF) && NG_PARAM3(inst) == 0) {
            uses_slot0 = true;
            break;
        }
    }
    if (!uses_slot0) {
        return;
    }

    for (uint32_t i = 0; i < decompiler->func->consts.count; i++) {
        ng_value_t v = decompiler->func->consts.data[i];
        if (v.type != NGString) {
            continue;
        }
        ng_string_t s = dcmp_normalize_symbol_name(*v.value.string);
        if (dcmp_ng_string_equal(s, NG_STRING("this"))) {
            dcmp_set_local_slot_name(decompiler, 0, NG_STRING("this"));
            return;
        }
    }
}

// A slot is considered to have a direct opcode name source when bytecode writes
// to it directly from a named source (global/upvar/local/string const).
// This lets later passes avoid overwriting explicit opcode-derived naming while
// still allowing refinement of heuristic names.
static bool dcmp_slot_has_direct_opcode_name_source(dcmp_decompiler *decompiler, uint32_t slot) {
    if (!decompiler || slot >= 256) {
        return false;
    }

    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint8_t op = inst & 0x3f;

        if (op == OP_STORE_LOCAL && NG_PARAM3(inst) == slot && i > 0) {
            uint32_t prev = decompiler->func->insts.data[i - 1];
            uint8_t pop = prev & 0x3f;
            if (pop == OP_PUSH_VAR || pop == OP_PUSH_GLOBAL || pop == OP_PUSH_UPVAR) {
                return true;
            }
            if (pop == OP_PUSH_CONST) {
                uint32_t ci = NG_PARAM3(prev);
                if (ci < decompiler->func->consts.count) {
                    ng_value_t cv = decompiler->func->consts.data[ci];
                    if (cv.type == NGString) {
                        ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
                        if (dcmp_is_identifier_string(s)
                                && !dcmp_is_generated_local_name(s)
                                && !dcmp_is_global_like_name(s)) {
                            return true;
                        }
                    }
                }
            }
        }

        // OP_SET_LOCAL often stores data constants and is not a reliable direct
        // local-name source for overwrite protection.
    }

    return false;
}

static void dcmp_try_refine_param_names_from_null_fallback(dcmp_decompiler *decompiler) {
    uint32_t pcount = decompiler->func->param_count;
    if (pcount == 0) {
        return;
    }

    for (uint32_t i = 5; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }

        uint32_t slot = NG_PARAM3(inst);
        if (slot == 0 || slot > pcount || slot >= 256) {
            continue;
        }

        uint32_t src_inst = decompiler->func->insts.data[i - 1];
        uint8_t src_op = src_inst & 0x3f;
        if (src_op != OP_PUSH_VAR && src_op != OP_PUSH_GLOBAL) {
            continue;
        }

        // Detect bytecode shape: if (param == null) { param = <source> }
        if ((decompiler->func->insts.data[i - 5] & 0x3f) != OP_PUSH_LOCAL
                || NG_PARAM3(decompiler->func->insts.data[i - 5]) != slot) {
            continue;
        }
        if ((decompiler->func->insts.data[i - 4] & 0x3f) != OP_PUSH_NULL) {
            continue;
        }
        if ((decompiler->func->insts.data[i - 3] & 0x3f) != OP_MATH) {
            continue;
        }
        uint8_t jop = decompiler->func->insts.data[i - 2] & 0x3f;
        if (jop != OP_JUMP_FALSE && jop != OP_JUMP_TOPFALSE) {
            continue;
        }

        uint32_t src_ci = NG_PARAM3(src_inst);
        if (src_ci >= decompiler->func->consts.count || src_ci == 0) {
            continue;
        }
        ng_value_t src_cv = decompiler->func->consts.data[src_ci];
        if (src_cv.type != NGString) {
            continue;
        }
        ng_string_t src_name = dcmp_normalize_symbol_name(*src_cv.value.string);

        uint32_t prev_used_ci = 0xFFFFFFFF;
        for (uint32_t k = 0; k < src_ci; k++) {
            if (dcmp_const_index_used_in_instructions(decompiler, k)) {
                prev_used_ci = k;
            }
        }

        uint32_t best_ci = 0xFFFFFFFF;
        uint32_t start = (prev_used_ci == 0xFFFFFFFF) ? 0 : (prev_used_ci + 1);
        for (uint32_t k = start; k < src_ci; k++) {
            if (dcmp_const_index_used_in_instructions(decompiler, k)) {
                continue;
            }
            ng_value_t kv = decompiler->func->consts.data[k];
            if (kv.type != NGString) {
                continue;
            }
            ng_string_t ks = dcmp_normalize_symbol_name(*kv.value.string);
            if (!dcmp_is_identifier_string(ks)
                    || dcmp_is_generated_local_name(ks)
                    || dcmp_is_global_like_name(ks)) {
                continue;
            }
            best_ci = k;
        }

        if (best_ci == 0xFFFFFFFF) {
            continue;
        }

        ng_string_t chosen = dcmp_normalize_symbol_name(*decompiler->func->consts.data[best_ci].value.string);
        if (!dcmp_is_identifier_string(chosen)
                || dcmp_is_generated_local_name(chosen)
                || dcmp_is_global_like_name(chosen)
                || dcmp_ng_string_equal(chosen, src_name)) {
            continue;
        }

        if (decompiler->local_name_set[slot]
            && !dcmp_is_generated_local_name(decompiler->local_name[slot])
            && dcmp_slot_has_direct_opcode_name_source(decompiler, slot)) {
            continue;
        }

        dcmp_set_local_slot_name(decompiler, slot, chosen);
    }
}

// Convert a CamelCase or mixed identifier to snake_case using the arena.
// e.g. "createTextImage" → "text_image", "findMainVerb" → "main_verb"
// Common factory/finder prefixes (create, find, new, make, build) are stripped first.
static ng_string_t dcmp_callee_to_var_name(arena_t *arena, ng_string_t callee) {
    if (str_cequals(callee, "point")) {
        return NG_STRING("pos");
    }
    if (str_cequals(callee, "strfind") || str_cequals(callee, "strfindi")) {
        return NG_STRING("idx");
    }
    if (str_cequals(callee, "roottable")) {
        return NG_STRING("root_table");
    }

    static const char * const STRIP_PREFIXES[] = {
        "create", "find", "new", "make", "build", NULL
    };

    ng_string_t src = callee;
    bool stripped = false;
    for (int pi = 0; STRIP_PREFIXES[pi]; pi++) {
        size_t plen = strlen(STRIP_PREFIXES[pi]);
        if (src.size > plen && memcmp(src.data, STRIP_PREFIXES[pi], plen) == 0) {
            char next = (char)src.data[plen];
            if (next >= 'A' && next <= 'Z') {
                src.data += plen;
                src.size -= (uint32_t)plen;
                stripped = true;
                break;
            }
        }
    }

    if (!stripped) {
        // Extract the last camelCase component to avoid naming the result the same
        // as its callee (e.g. arraycount()→"count", gametime()→"time").
        uint32_t word_start = 0;
        for (uint32_t t = 1; t < src.size; t++) {
            char c = src.data[t];
            if (c >= 'A' && c <= 'Z') {
                word_start = t;
            }
        }
        if (word_start > 0) {
            src.data += word_start;
            src.size -= word_start;
        }
    }

    // For all-lowercase names with no CamelCase boundary (word_start==0 after the
    // loop above, or stripped==false and the whole src is still the full callee),
    // try matching a common semantic suffix so we don't name the result the same
    // as the callee function.  This is purely structural — no function names are
    // hardcoded, only generic English noun/verb suffixes.
    if (!stripped) {
        static const char * const KNOWN_SUFFIXES[] = {
            "count", "time", "size", "length", "len", "num", "idx", "index",
            "pos", "position", "rect", "val", "value", "result", "flag", "shuffle",
            "state", "mode", "type", "name", "key", "id", NULL
        };
        for (int si = 0; KNOWN_SUFFIXES[si]; si++) {
            size_t slen = strlen(KNOWN_SUFFIXES[si]);
            if (src.size > slen
                    && memcmp(src.data + src.size - slen, KNOWN_SUFFIXES[si], slen) == 0) {
                // Only apply when the full callee and the suffix differ (i.e. callee
                // is a compound like "arraycount", not just "count").
                if (src.size > (uint32_t)slen) {
                    src.data += src.size - slen;
                    src.size  = (uint32_t)slen;
                }
                break;
            }
        }
    }

    // Convert to snake_case (lowercase + '_' before uppercase transitions).
    uint8_t *buf = (uint8_t *)arena_alloc(arena, src.size * 2, 1);
    if (!buf) return callee;

    uint32_t w = 0;
    for (uint32_t t = 0; t < src.size; t++) {
        char c = src.data[t];
        bool is_upper = (c >= 'A' && c <= 'Z');
        if (is_upper && t > 0 && w > 0 && buf[w - 1] != '_') {
            char pch = src.data[t - 1];
            if ((pch >= 'a' && pch <= 'z') || (pch >= '0' && pch <= '9')) {
                buf[w++] = '_';
            }
        }
        if (is_upper) c = (char)(c - 'A' + 'a');
        bool ident = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        if (ident) buf[w++] = (uint8_t)c;
    }

    if (w == 0) return callee;
    ng_string_t result = { .data = buf, .size = w };
    return result;
}

static ng_string_t dcmp_alias_name_for_call_result(dcmp_decompiler *decompiler, ng_string_t callee) {
    return dcmp_callee_to_var_name(decompiler->arena, callee);
}

static void dcmp_try_infer_local_names_from_call_results(dcmp_decompiler *decompiler) {
    for (uint32_t i = 2; i < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }
        if ((decompiler->func->insts.data[i - 1] & 0x3f) != OP_FCALL) {
            continue;
        }

        uint32_t slot = NG_PARAM3(decompiler->func->insts.data[i]);
        if (slot >= 256) {
            continue;
        }
        if (decompiler->local_name_set[slot] && !dcmp_is_generated_local_name(decompiler->local_name[slot])) {
            continue;
        }

        uint32_t call_inst = decompiler->func->insts.data[i - 1];
        uint32_t argc = NG_PARAM3(call_inst);
        uint32_t callee_inst = decompiler->func->insts.data[i - 2];
        uint8_t callee_op = callee_inst & 0x3f;
        ng_string_t callee = {0};
        uint32_t callee_ci = 0xFFFFFFFF;
        if (callee_op == OP_PUSH_VAR || callee_op == OP_PUSH_GLOBAL) {
            callee_ci = NG_PARAM3(callee_inst);
            if (callee_ci >= decompiler->func->consts.count) {
                continue;
            }
            ng_value_t callee_v = decompiler->func->consts.data[callee_ci];
            if (callee_v.type != NGString) {
                continue;
            }
            callee = dcmp_normalize_symbol_name(*callee_v.value.string);
        } else if (callee_op == OP_INDEX && i >= 4) {
            // Method call pattern: PUSH_<obj>, PUSH_CONST("method"), INDEX, FCALL, STORE_LOCAL
            uint32_t key_inst = decompiler->func->insts.data[i - 3];
            if ((key_inst & 0x3f) != OP_PUSH_CONST) {
                continue;
            }
            uint32_t key_ci = NG_PARAM3(key_inst);
            callee_ci = key_ci;
            if (key_ci >= decompiler->func->consts.count) {
                continue;
            }
            ng_value_t key_v = decompiler->func->consts.data[key_ci];
            if (key_v.type != NGString) {
                continue;
            }
            callee = dcmp_normalize_symbol_name(*key_v.value.string);
        } else {
            continue;
        }

        if (!dcmp_is_identifier_string(callee) || dcmp_is_global_like_name(callee)) {
            continue;
        }

        ng_string_t chosen = dcmp_alias_name_for_call_result(decompiler, callee);

        // Generic: when the first argument is an identifier-like string, use it
        // directly as the variable name.  This covers property/preference getters
        // (gameprop, getuserpref, getprivatepref, …) and any similar pattern where
        // the callee takes a key and returns the associated value.
        // We only apply this when `chosen` is still the raw callee name (i.e., the
        // alias table did not provide a better name), to avoid overriding meaningful
        // aliases like "now", "header", etc.
        if (dcmp_ng_string_equal(chosen, callee)) {
            // argc == 1: first arg is the const immediately before callee push (i-3)
            uint32_t first_arg_offset = (argc == 1) ? 3 : (argc == 2 ? 4 : 0);
            if (first_arg_offset > 0 && i >= first_arg_offset
                    && (decompiler->func->insts.data[i - first_arg_offset] & 0x3f) == OP_PUSH_CONST) {
                uint32_t ci = NG_PARAM3(decompiler->func->insts.data[i - first_arg_offset]);
                if (ci < decompiler->func->consts.count) {
                    ng_value_t cv = decompiler->func->consts.data[ci];
                    if (cv.type == NGString && dcmp_is_identifier_string(*cv.value.string)
                            && !dcmp_is_global_like_name(*cv.value.string)) {
                        chosen = *cv.value.string;
                    }
                }
            }
        }

        // For generic "findAll*" style results, prefer a nearby orphan identifier
        // in the callee-const neighborhood (e.g. findAllObjects -> objects).
        if (dcmp_starts_with(chosen, "all_")
                && callee_ci != 0xFFFFFFFF
                && callee_ci + 1 < decompiler->func->consts.count) {
            uint32_t next_used_ci = decompiler->func->consts.count;
            for (uint32_t k = callee_ci + 1; k < decompiler->func->consts.count; k++) {
                if (dcmp_const_index_used_in_instructions(decompiler, k)) {
                    next_used_ci = k;
                    break;
                }
            }

            for (uint32_t k = callee_ci + 1; k < next_used_ci; k++) {
                if (dcmp_const_index_used_in_instructions(decompiler, k)) continue;
                ng_value_t kv = decompiler->func->consts.data[k];
                if (kv.type != NGString) continue;
                ng_string_t ks = dcmp_normalize_symbol_name(*kv.value.string);
                if (!dcmp_is_identifier_string(ks)) continue;
                if (dcmp_is_global_like_name(ks)) continue;
                if (dcmp_is_generated_local_name(ks)) continue;
                chosen = ks;
                break;
            }
        }

        // Generic fallback: when no meaningful alias was found yet, prefer a
        // nearby orphan identifier immediately after the callee's const index.
        // This captures patterns like randomodds(...) -> shouldBird.
        if (dcmp_ng_string_equal(chosen, callee)
                && callee_ci != 0xFFFFFFFF
                && callee_ci + 1 < decompiler->func->consts.count) {
            uint32_t next_used_ci = decompiler->func->consts.count;
            for (uint32_t k = callee_ci + 1; k < decompiler->func->consts.count; k++) {
                if (dcmp_const_index_used_in_instructions(decompiler, k)) {
                    next_used_ci = k;
                    break;
                }
            }

            for (uint32_t k = callee_ci + 1; k < next_used_ci; k++) {
                if (dcmp_const_index_used_in_instructions(decompiler, k)) continue;
                ng_value_t kv = decompiler->func->consts.data[k];
                if (kv.type != NGString) continue;
                ng_string_t ks = dcmp_normalize_symbol_name(*kv.value.string);
                if (!dcmp_is_identifier_string(ks)) continue;
                if (dcmp_is_global_like_name(ks)) continue;
                if (dcmp_is_generated_local_name(ks)) continue;
                if (ks.size <= 1) continue;
                chosen = ks;
                break;
            }
        }

        // Generic metadata override for single-argument calls: compiler-emitted
        // local-name hints are often stored as orphan identifier consts right
        // after the callee symbol. Prefer that local hint in encounter order.
        if (argc == 1 && callee_ci != 0xFFFFFFFF && callee_ci + 1 < decompiler->func->consts.count) {
            uint32_t next_used_ci = decompiler->func->consts.count;
            uint32_t scan_end = i + 1 + 20;
            if (scan_end > decompiler->func->insts.count) scan_end = decompiler->func->insts.count;
            for (uint32_t t = i + 1; t < scan_end; t++) {
                uint32_t ti = decompiler->func->insts.data[t];
                if ((ti & 0x3f) != OP_PUSH_CONST) continue;
                uint32_t ci = NG_PARAM3(ti);
                if (ci >= decompiler->func->consts.count) continue;
                ng_value_t cv = decompiler->func->consts.data[ci];
                if (cv.type == NGString) {
                    next_used_ci = ci;
                    break;
                }
            }

            if (next_used_ci <= callee_ci + 1 || next_used_ci > decompiler->func->consts.count) {
                next_used_ci = decompiler->func->consts.count;
            }

            for (uint32_t k = callee_ci + 1; k < next_used_ci; k++) {
                if (dcmp_const_index_used_as_symbol(decompiler, k)) continue;
                ng_value_t kv = decompiler->func->consts.data[k];
                if (kv.type != NGString) continue;
                ng_string_t ks = dcmp_normalize_symbol_name(*kv.value.string);
                if (!dcmp_is_identifier_string(ks)) continue;
                if (dcmp_is_global_like_name(ks)) continue;
                if (dcmp_is_generated_local_name(ks)) continue;
                chosen = ks;
                break;
            }
        }

        // Generic: when the first argument is a non-identifier string that looks like
        // a file path (contains '/' '\' or '.'), derive a variable name from the
        // basename of that path.  This covers any loader function (loadtsv, loadjson,
        // readfile, …) without naming any of them explicitly.
        //
        // Derivation steps:
        //   1) strip directory prefix
        //   2) strip file extension
        //   3) strip short locale suffix (_en, _fr, _de, …)
        //   4) convert CamelCase to snake_case and keep only [a-z0-9_] chars
        //
        // Before falling back to the path, first check whether the function's const
        // pool contains an orphan identifier ending with "_data" — the compiler often
        // emits the original variable name there.
        if (argc >= 1 && i >= 3
                && (decompiler->func->insts.data[i - 3] & 0x3f) == OP_PUSH_CONST) {
            uint32_t path_ci = NG_PARAM3(decompiler->func->insts.data[i - 3]);
            if (path_ci < decompiler->func->consts.count) {
                ng_value_t pv = decompiler->func->consts.data[path_ci];
                if (pv.type == NGString && !dcmp_is_identifier_string(*pv.value.string)) {
                    ng_string_t p = *pv.value.string;
                    // Only proceed when the argument actually looks like a path.
                    bool has_path_char = false;
                    for (uint32_t t = 0; t < p.size; t++) {
                        if (p.data[t] == '/' || p.data[t] == '\\' || p.data[t] == '.') {
                            has_path_char = true;
                            break;
                        }
                    }
                    if (has_path_char) {
                        // 1) Prefer an orphan identifier ending with "_data" in the pool.
                        ng_string_t data_const = {0};
                        for (uint32_t k = 0; k < decompiler->func->consts.count; k++) {
                            ng_value_t kv = decompiler->func->consts.data[k];
                            if (kv.type != NGString) continue;
                            ng_string_t s = *kv.value.string;
                            if (dcmp_is_identifier_string(s)
                                    && !dcmp_is_global_like_name(s)
                                    && dcmp_ends_with(s, "_data")
                                    && !dcmp_const_index_used_in_instructions(decompiler, k)) {
                                data_const = s;
                                break;
                            }
                        }
                        if (data_const.size > 0) {
                            chosen = data_const;
                        } else {
                            // 2) Derive from the basename of the path argument.
                            uint32_t start = 0;
                            for (uint32_t t = 0; t < p.size; t++) {
                                if (p.data[t] == '/' || p.data[t] == '\\') start = t + 1;
                            }
                            ng_string_t base = { .data = p.data + start, .size = p.size - start };
                            // strip extension
                            for (int32_t t = (int32_t)base.size - 1; t >= 0; t--) {
                                if (base.data[t] == '.') { base.size = (uint32_t)t; break; }
                            }
                            // strip short locale suffix (_en, _fr, _de, …)
                            if (base.size > 3 && base.data[base.size - 3] == '_') {
                                char c1 = base.data[base.size - 2];
                                char c2 = base.data[base.size - 1];
                                if (((c1 >= 'a' && c1 <= 'z') || (c1 >= 'A' && c1 <= 'Z'))
                                        && ((c2 >= 'a' && c2 <= 'z') || (c2 >= 'A' && c2 <= 'Z'))) {
                                    base.size -= 3;
                                }
                            }
                            if (base.size > 0) {
                                uint8_t *buf = (uint8_t *)arena_alloc(decompiler->arena, base.size, 1);
                                if (buf) {
                                    uint32_t w = 0;
                                    for (uint32_t t = 0; t < base.size; t++) {
                                        char c = base.data[t];
                                        bool is_upper = (c >= 'A' && c <= 'Z');
                                        if (is_upper && t > 0 && w > 0 && buf[w - 1] != '_') {
                                            char pch = base.data[t - 1];
                                            if ((pch >= 'a' && pch <= 'z') || (pch >= '0' && pch <= '9')) {
                                                buf[w++] = '_';
                                            }
                                        }
                                        if (is_upper) c = (char)(c - 'A' + 'a');
                                        bool ident = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
                                        buf[w++] = ident ? (uint8_t)c : (uint8_t)'_';
                                    }
                                    ng_string_t derived = { .data = buf, .size = w };
                                    if (w > 0 && dcmp_is_identifier_string(derived)
                                            && !dcmp_is_global_like_name(derived)) {
                                        chosen = derived;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        if (dcmp_is_identifier_string(chosen)
            && !dcmp_is_global_like_name(chosen)
            && dcmp_count_push_local_uses(decompiler, slot) > 0) {
            // Don't name the variable after the callee when no improvement was possible.
            // e.g. arraycount() → "arraycount" or gametime() → "gametime" would shadow
            // the function itself in the output.
            if (!dcmp_ng_string_equal(chosen, callee)) {
                dcmp_set_local_slot_name(decompiler, slot, chosen);
            }
        }
    }
}

// Scan for STORE_LOCAL where the value is a bool-expression (MATH LAND/LOR or comparison)
// e.g. local2 = param0 == "controller" || param0 == "controllerui"
// We can infer meaningful names if the RHS is a call or a string compare pattern.
static void dcmp_try_infer_local_names_from_bool_store(dcmp_decompiler *decompiler) {
    for (uint32_t i = 1; i < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }
        uint32_t slot = NG_PARAM3(decompiler->func->insts.data[i]);
        if (slot >= 256) {
            continue;
        }
        if (decompiler->local_name_set[slot] && !dcmp_is_generated_local_name(decompiler->local_name[slot])) {
            continue;
        }

        uint8_t prev_op = decompiler->func->insts.data[i - 1] & 0x3f;

        // Pattern: controller/controllerui boolean expression assigned to local
        // e.g. local x = param0 == "controller" || param0 == "controllerui"
        if (dcmp_has_controller_const_window(decompiler, i - 1, 12)) {
            dcmp_set_local_slot_name(decompiler, slot, NG_STRING("is_controller"));
        }

        // Pattern: SET_LOCAL (initialised to a constant integer)
        // then STORE_LOCAL (assigned from an integer expression)
        // Used as a loop counter (while slot > N): name it after the counter semantic
        // Look for ADD_LOCAL later on the same slot — it's an integer counter
        if (prev_op == OP_PUSH_CONST) {
            uint32_t ci = NG_PARAM3(decompiler->func->insts.data[i - 1]);
            if (ci < decompiler->func->consts.count) {
                ng_value_t cv = decompiler->func->consts.data[ci];
                if (cv.type == NGInteger) {
                    uint32_t push_uses = dcmp_count_push_local_uses(decompiler, slot);

                    // Reused integer in point(...) calls is often spacing between entries.
                    if (cv.value.integer >= 16 && cv.value.integer <= 200
                            && dcmp_count_local_in_point_calls(decompiler, slot) >= 3) {
                        dcmp_set_local_slot_name(decompiler, slot, NG_STRING("spacing"));
                    }

                    // Fallback spacing heuristic for layouts where point-call detection is noisy.
                    if (cv.value.integer >= 16 && cv.value.integer <= 200 && push_uses >= 4) {
                        dcmp_set_local_slot_name(decompiler, slot, NG_STRING("spacing"));
                    }

                    // Local initialized before foreach internals often holds iterate state.
                    if (cv.value.integer == 0
                            && push_uses <= 1
                            && dcmp_has_iterate_soon(decompiler, i + 1, 24)) {
                        dcmp_set_local_slot_name(decompiler, slot, NG_STRING("iter_state"));
                        decompiler->local_hidden[slot] = true;
                    }

                    // Boolean-ish guard initialized to 1 and toggled to 0 in several branches.
                    if (cv.value.integer == 1
                            && dcmp_count_store_const_local(decompiler, slot, 0) >= 2
                            && !dcmp_has_add_local_for_slot(decompiler, slot)) {
                        dcmp_set_local_slot_name(decompiler, slot, NG_STRING("enabled"));
                    }

                    // Check if there's ADD_LOCAL for this slot later (loop counter)
                    for (uint32_t j = i + 1; j < decompiler->func->insts.count; j++) {
                        uint8_t jop = decompiler->func->insts.data[j] & 0x3f;
                        if (jop == OP_ADD_LOCAL && NG_PARAM2(decompiler->func->insts.data[j]) == slot) {
                            dcmp_set_local_slot_name(decompiler, slot, NG_STRING("i"));
                            break;
                        }
                    }
                }
            }
        }

        // Pattern: PUSH_LOCAL -> STORE_LOCAL (saving a copy of another local)
        // e.g. local local5 = pos  → saved_pos
        if (prev_op == OP_PUSH_LOCAL) {
            uint32_t src_slot = NG_PARAM3(decompiler->func->insts.data[i - 1]);
            if (src_slot < 256 && decompiler->local_name_set[src_slot]
                    && !dcmp_is_generated_local_name(decompiler->local_name[src_slot])) {
                ng_string_t src = decompiler->local_name[src_slot];
                // build "saved_<src>"
                size_t prefix_len = 6; // "saved_"
                uint8_t *buf = (uint8_t *)arena_alloc(decompiler->arena, (uint32_t)(prefix_len + src.size), 1);
                if (buf) {
                    memcpy(buf, "saved_", prefix_len);
                    memcpy(buf + prefix_len, src.data, src.size);
                    ng_string_t saved_name = { .data = buf, .size = (uint32_t)(prefix_len + src.size) };
                    if (!dcmp_local_name_taken(decompiler, slot, saved_name)) {
                        dcmp_set_local_slot_name(decompiler, slot, saved_name);
                    }
                }
            }
        }

        // Pattern: gameprop(string) -> STORE_LOCAL
        if (i >= 2) {
            uint8_t prev2 = decompiler->func->insts.data[i - 2] & 0x3f;
            if (prev_op == OP_FCALL && (prev2 == OP_PUSH_VAR || prev2 == OP_PUSH_GLOBAL)) {
                uint32_t callee_ci = NG_PARAM3(decompiler->func->insts.data[i - 2]);
                if (callee_ci < decompiler->func->consts.count) {
                    ng_value_t callee_v = decompiler->func->consts.data[callee_ci];
                    if (callee_v.type == NGString) {
                        ng_string_t callee = *callee_v.value.string;
                        if (callee.size == 8 && memcmp(callee.data, "gameprop", 8) == 0) {
                            // get key from i-3
                            if (i >= 3) {
                                uint32_t kci = NG_PARAM3(decompiler->func->insts.data[i - 3]);
                                if (kci < decompiler->func->consts.count) {
                                    ng_value_t kv = decompiler->func->consts.data[kci];
                                    if (kv.type == NGString && dcmp_is_identifier_string(*kv.value.string)) {
                                        dcmp_set_local_slot_name(decompiler, slot, *kv.value.string);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

static void dcmp_try_infer_local_names_from_set_local(dcmp_decompiler *decompiler) {
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_SET_LOCAL) {
            continue;
        }

        uint32_t slot = NG_PARAM2(inst);
        uint32_t ci = NG_PARAM3(inst);
        if (slot >= 256 || ci >= decompiler->func->consts.count) {
            continue;
        }
        if (decompiler->local_name_set[slot] && !dcmp_is_generated_local_name(decompiler->local_name[slot])) {
            continue;
        }

        ng_value_t cv = decompiler->func->consts.data[ci];
        if (cv.type != NGInteger) {
            continue;
        }

        uint32_t push_uses = dcmp_count_push_local_uses(decompiler, slot);
        if (cv.value.integer >= 16 && cv.value.integer <= 200 && push_uses >= 4) {
            dcmp_set_local_slot_name(decompiler, slot, NG_STRING("spacing"));
        }
        if (cv.value.integer == 0 && dcmp_has_iterate_soon(decompiler, i + 1, 24)) {
            dcmp_set_local_slot_name(decompiler, slot, NG_STRING("iter_state"));
            decompiler->local_hidden[slot] = true;
        }
        if (cv.value.integer == 1
                && dcmp_count_store_const_local(decompiler, slot, 0) >= 2
                && !dcmp_has_add_local_for_slot(decompiler, slot)) {
            dcmp_set_local_slot_name(decompiler, slot, NG_STRING("enabled"));
        }
    }
}

static dk_math_op dcmp_to_math_op(int opcode);

static void dcmp_try_infer_index_locals_from_arraycount(dcmp_decompiler *decompiler) {
    for (uint32_t i = 4; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }

        uint32_t slot = NG_PARAM3(inst);
        if (slot >= 256) {
            continue;
        }
        if (decompiler->local_name_set[slot] && !dcmp_is_generated_local_name(decompiler->local_name[slot])) {
            continue;
        }

        uint32_t m = decompiler->func->insts.data[i - 1];
        uint32_t c = decompiler->func->insts.data[i - 2];
        uint32_t f = decompiler->func->insts.data[i - 3];
        uint32_t fn = decompiler->func->insts.data[i - 4];

        if ((m & 0x3f) != OP_MATH) {
            continue;
        }
        if (dcmp_to_math_op(NG_PARAM3(m)) != DK_MATH_SUB) {
            continue;
        }
        if ((c & 0x3f) != OP_PUSH_CONST) {
            continue;
        }
        uint32_t ci = NG_PARAM3(c);
        if (ci >= decompiler->func->consts.count) {
            continue;
        }
        ng_value_t cv = decompiler->func->consts.data[ci];
        if (cv.type != NGInteger || cv.value.integer != 1) {
            continue;
        }
        if ((f & 0x3f) != OP_FCALL || NG_PARAM3(f) != 1) {
            continue;
        }
        uint8_t fnop = fn & 0x3f;
        if (fnop != OP_PUSH_VAR && fnop != OP_PUSH_GLOBAL) {
            continue;
        }
        if (!dcmp_const_string_equals(decompiler, NG_PARAM3(fn), "arraycount")) {
            continue;
        }

        dcmp_set_local_slot_name(decompiler, slot, NG_STRING("idx"));
    }
}

static void dcmp_try_infer_local_names_from_usage(dcmp_decompiler *decompiler) {
    for (uint32_t i = 0; i + 1 < decompiler->func->insts.count; i++) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        // Only handle plain ITERATE here; ITERATEKV is handled separately with semantic key/value naming
        if (op != OP_ITERATE) {
            continue;
        }
        if ((decompiler->func->insts.data[i + 1] & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }

        uint32_t val_slot = NG_PARAM3(decompiler->func->insts.data[i + 1]);
        if (val_slot >= 256) {
            continue;
        }
        if (decompiler->local_name_set[val_slot]
                && !dcmp_is_generated_local_name(decompiler->local_name[val_slot])
                && dcmp_slot_has_direct_opcode_name_source(decompiler, val_slot)) {
            continue;
        }

        if (i > 0) {
            uint32_t prev_inst = decompiler->func->insts.data[i - 1];
            uint8_t prev_op = prev_inst & 0x3f;
            if (prev_op == OP_PUSH_LOCAL) {
                uint32_t container_slot = NG_PARAM3(prev_inst);
                    if (container_slot < 256) {
                        ng_string_t container = {0};
                        bool found = false;
                        bool container_from_upvar = false;

                        // Use semantic name if available
                        if (decompiler->local_name_set[container_slot]
                                && !dcmp_is_generated_local_name(decompiler->local_name[container_slot])) {
                            container = decompiler->local_name[container_slot];
                            found = true;
                        }

                        // Trace back to STORE_LOCAL that assigned this slot to find original source.
                        // Do this even when a semantic name already exists, so we can still detect
                        // upvar-backed foreach containers and apply opcode-order const inference first.
                        for (int32_t j = (int32_t)i - 2; j >= 1; j--) {
                            uint32_t ji = decompiler->func->insts.data[j];
                            if ((ji & 0x3f) == OP_STORE_LOCAL && NG_PARAM3(ji) == container_slot) {
                                uint32_t src = decompiler->func->insts.data[j - 1];
                                uint8_t src_op = src & 0x3f;
                                if (src_op == OP_PUSH_VAR || src_op == OP_PUSH_GLOBAL) {
                                    uint32_t ci = NG_PARAM3(src);
                                    if (ci < decompiler->func->consts.count) {
                                        ng_value_t cv = decompiler->func->consts.data[ci];
                                        if (cv.type == NGString) {
                                            container = *cv.value.string;
                                            found = true;
                                        }
                                    }
                                } else if (src_op == OP_PUSH_UPVAR) {
                                    container_from_upvar = true;

                                    uint32_t first_body_ci = 0xFFFFFFFF;
                                    uint32_t scan_end2 = i + 2 + 24;
                                    if (scan_end2 > decompiler->func->insts.count) scan_end2 = decompiler->func->insts.count;
                                    for (uint32_t t = i + 2; t < scan_end2; t++) {
                                        uint32_t ti = decompiler->func->insts.data[t];
                                        if (!dcmp_op_uses_const_pool(ti & 0x3f)) continue;
                                        uint32_t tci = NG_PARAM3(ti);
                                        if (tci >= decompiler->func->consts.count) continue;
                                        ng_value_t tv = decompiler->func->consts.data[tci];
                                        if (tv.type == NGString) {
                                            first_body_ci = tci;
                                            break;
                                        }
                                    }

                                    ng_string_t best = {0};
                                    uint32_t best_score = 0;
                                    if (first_body_ci != 0xFFFFFFFF) {
                                        for (uint32_t tci = 0; tci < first_body_ci && tci < decompiler->func->consts.count; tci++) {
                                            if (dcmp_const_index_used_in_instructions(decompiler, tci)) continue;
                                            ng_value_t tv = decompiler->func->consts.data[tci];
                                            if (tv.type != NGString) continue;
                                            ng_string_t ts = dcmp_normalize_symbol_name(*tv.value.string);
                                            if (!dcmp_is_identifier_string(ts)
                                                    || dcmp_is_generated_local_name(ts)
                                                    || dcmp_is_global_like_name(ts)
                                                    || ts.size <= 1) {
                                                continue;
                                            }
                                            uint32_t score = ts.size;
                                            for (uint32_t c = 0; c < ts.size; c++) {
                                                if (ts.data[c] == '_') {
                                                    score += 2;
                                                    break;
                                                }
                                            }
                                            if (score >= best_score) {
                                                best_score = score;
                                                best = ts;
                                            }
                                        }
                                    }

                                    if (best.size > 0) {
                                        container = best;
                                        found = true;
                                        if (!dcmp_local_name_taken(decompiler, container_slot, best)) {
                                            dcmp_set_local_slot_name(decompiler, container_slot, best);
                                        }
                                    }
                                }
                                break;
                            }
                        }

                        if (found && container.size > 0) {
                            bool named_from_gap = false;
                            if (container_from_upvar && dcmp_count_push_local_uses(decompiler, val_slot) > 0) {
                                uint32_t scan_end3 = i + 2 + 30;
                                if (scan_end3 > decompiler->func->insts.count) scan_end3 = decompiler->func->insts.count;
                                uint32_t prev_used_ci = 0xFFFFFFFF;
                                for (int32_t t = (int32_t)i + 1; t >= 0; t--) {
                                    uint32_t ti = decompiler->func->insts.data[(uint32_t)t];
                                    if (!dcmp_op_uses_const_pool(ti & 0x3f)) continue;
                                    uint32_t tci = NG_PARAM3(ti);
                                    if (tci >= decompiler->func->consts.count) continue;
                                    ng_value_t tv = decompiler->func->consts.data[tci];
                                    if (tv.type == NGString) {
                                        prev_used_ci = tci;
                                        break;
                                    }
                                }

                                for (uint32_t t = i + 2; t < scan_end3; t++) {
                                    uint32_t ti = decompiler->func->insts.data[t];
                                    if (!dcmp_op_uses_const_pool(ti & 0x3f)) continue;
                                    uint32_t used_ci = NG_PARAM3(ti);
                                    if (used_ci >= decompiler->func->consts.count) continue;
                                    ng_value_t usedv = decompiler->func->consts.data[used_ci];
                                    if (usedv.type != NGString) continue;

                                    if (prev_used_ci != 0xFFFFFFFF && used_ci > prev_used_ci + 1) {
                                        for (uint32_t tci = prev_used_ci + 1; tci < used_ci; tci++) {
                                            ng_value_t tv = decompiler->func->consts.data[tci];
                                            if (tv.type != NGString) continue;
                                            if (dcmp_const_index_used_as_symbol(decompiler, tci)) continue;
                                            ng_string_t cand = dcmp_normalize_symbol_name(*tv.value.string);
                                            if (!dcmp_is_identifier_string(cand)
                                                    || dcmp_is_generated_local_name(cand)
                                                    || dcmp_is_global_like_name(cand)
                                                    || cand.size <= 1) {
                                                continue;
                                            }
                                            if (container.size > 0 && dcmp_ng_string_equal(cand, container)) {
                                                continue;
                                            }
                                            if (!dcmp_local_name_taken(decompiler, val_slot, cand)) {
                                                dcmp_set_local_slot_name(decompiler, val_slot, cand);
                                                named_from_gap = true;
                                                break;
                                            }
                                        }
                                    }

                                    if (named_from_gap) {
                                        break;
                                    }
                                    prev_used_ci = used_ci;
                                }
                            }
                            if (named_from_gap) {
                                continue;
                            }

                            // strip leading underscore if present
                            if (container.size > 1 && container.data[0] == '_') {
                                container.data++;
                                container.size--;
                            }
                            ng_string_t singular = dcmp_singularize_name(decompiler->arena, container);
                            if (dcmp_is_identifier_string(singular)
                                    && !dcmp_is_generated_local_name(singular)
                                    && !dcmp_is_global_like_name(singular)) {
                                dcmp_set_local_slot_name(decompiler, val_slot, singular);
                            }
                        }
                    }
            } else if (prev_op == OP_PUSH_VAR || prev_op == OP_PUSH_GLOBAL) {
                uint32_t ci = NG_PARAM3(prev_inst);
                if (ci < decompiler->func->consts.count) {
                    ng_value_t cv = decompiler->func->consts.data[ci];
                    if (cv.type == NGString) {
                        ng_string_t container = *cv.value.string;
                        // strip leading underscore if present
                        if (container.size > 1 && container.data[0] == '_') {
                            container.data++;
                            container.size--;
                        }
                        ng_string_t singular = dcmp_singularize_name(decompiler->arena, container);
                        if (dcmp_is_identifier_string(singular)
                                && !dcmp_is_generated_local_name(singular)
                                && !dcmp_is_global_like_name(singular)) {
                            dcmp_set_local_slot_name(decompiler, val_slot, singular);
                        }
                    }
                }
            }
            // Keep generated fallback when no semantic candidate is found.
        }
    }

    for (uint32_t slot = decompiler->func->param_count + 1; slot < 256; slot++) {
        if (decompiler->local_name_set[slot] && !dcmp_is_generated_local_name(decompiler->local_name[slot])) {
            continue;
        }
        if (dcmp_has_call_pattern(decompiler, slot, "isSavegame", 1)) {
            dcmp_set_local_slot_name(decompiler, slot, NG_STRING("save_slot"));
            continue;
        }
        if (dcmp_has_gameprop_key_pattern(decompiler, slot, "savegame_exists")) {
            dcmp_set_local_slot_name(decompiler, slot, NG_STRING("save_slot"));
            continue;
        }
    }

    for (uint32_t i = 3; i < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }
        uint32_t slot = NG_PARAM3(decompiler->func->insts.data[i]);
        if (slot >= 256) {
            continue;
        }
        if (decompiler->local_name_set[slot] && !dcmp_is_generated_local_name(decompiler->local_name[slot])) {
            continue;
        }

        if ((decompiler->func->insts.data[i - 1] & 0x3f) != OP_INDEX) {
            continue;
        }

        // Pattern: ... INDEX <const-key>; STORE_LOCAL slot
        // Some bytecode encodes the property key directly in OP_INDEX PARAM3.
        {
            uint32_t index_ci = NG_PARAM3(decompiler->func->insts.data[i - 1]);
            if (index_ci < decompiler->func->consts.count) {
                ng_value_t key_v = decompiler->func->consts.data[index_ci];
                if (key_v.type == NGString) {
                    ng_string_t key_name = dcmp_normalize_symbol_name(*key_v.value.string);
                    if (dcmp_is_identifier_string(key_name)
                            && !dcmp_is_generated_local_name(key_name)
                            && !dcmp_is_global_like_name(key_name)
                            && !dcmp_local_name_taken(decompiler, slot, key_name)) {
                        dcmp_set_local_slot_name(decompiler, slot, key_name);
                        continue;
                    }
                }
            }
        }

        // Pattern: ... PUSH_CONST <key>; INDEX; STORE_LOCAL slot
        // Prefer the key name directly (e.g. .hours -> local hours).
        if ((decompiler->func->insts.data[i - 2] & 0x3f) == OP_PUSH_CONST) {
            uint32_t key_ci = NG_PARAM3(decompiler->func->insts.data[i - 2]);
            if (key_ci < decompiler->func->consts.count) {
                ng_value_t key_v = decompiler->func->consts.data[key_ci];
                if (key_v.type == NGString) {
                    ng_string_t key_name = dcmp_normalize_symbol_name(*key_v.value.string);
                    if (dcmp_is_identifier_string(key_name)
                            && !dcmp_is_generated_local_name(key_name)
                            && !dcmp_is_global_like_name(key_name)
                            && !dcmp_local_name_taken(decompiler, slot, key_name)) {
                        dcmp_set_local_slot_name(decompiler, slot, key_name);
                        continue;
                    }
                }
            }
        }

        // container can be at i-3 (index from PUSH_LOCAL/PUSH_CONST at i-2)
        // or at i-2 (index from VAR, so container is one earlier)
        uint32_t container_inst;
        {
            uint8_t prev2 = decompiler->func->insts.data[i - 2] & 0x3f;
            container_inst = (prev2 == OP_PUSH_LOCAL || prev2 == OP_PUSH_CONST || prev2 == OP_PUSH_VAR || prev2 == OP_PUSH_GLOBAL)
                ? decompiler->func->insts.data[i - 3]
                : decompiler->func->insts.data[i - 2];
        }
        uint8_t cop = container_inst & 0x3f;
        if (cop == OP_PUSH_VAR || cop == OP_PUSH_GLOBAL) {
            uint32_t ci = NG_PARAM3(container_inst);
            if (ci >= decompiler->func->consts.count) {
                continue;
            }
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type != NGString) {
                continue;
            }

            ng_string_t c = *cv.value.string;
            // strip leading underscore if present
            if (c.size > 1 && c.data[0] == '_') {
                c.data++;
                c.size--;
            }
            ng_string_t singular = dcmp_singularize_name(decompiler->arena, c);
            if (dcmp_is_identifier_string(singular)
                    && !dcmp_is_generated_local_name(singular)
                    && !dcmp_is_global_like_name(singular)) {
                dcmp_set_local_slot_name(decompiler, slot, singular);
            }
        } else if (cop == OP_PUSH_LOCAL) {
            uint32_t container_slot = NG_PARAM3(container_inst);
            if (container_slot < 256 && decompiler->local_name_set[container_slot]) {
                ng_string_t c = dcmp_normalize_symbol_name(decompiler->local_name[container_slot]);
                ng_string_t singular = dcmp_singularize_name(decompiler->arena, c);
                if (dcmp_is_identifier_string(singular)
                        && !dcmp_is_generated_local_name(singular)
                        && !dcmp_is_global_like_name(singular)) {
                    dcmp_set_local_slot_name(decompiler, slot, singular);
                }
            }
        }
    }
}

// Build a boolean array marking which const pool indices are directly referenced
// by any instruction in this function (as an operand to an opcode that reads the
// const pool).  Indices that are NOT marked are "orphan" constants - typically
// variable-name metadata emitted by the compiler but never executed.
static void dcmp_collect_referenced_consts(dcmp_decompiler *decompiler, bool *out, uint32_t count) {
    memset(out, 0, count * sizeof(bool));
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint8_t op  = inst & 0x3f;
        uint32_t p3 = NG_PARAM3(inst);
        uint32_t p2 = NG_PARAM2(inst);
        switch (op) {
            case OP_PUSH_CONST:
            case OP_PUSH_GLOBAL:
            case OP_PUSH_FUNCTION:
            case OP_PUSH_VAR:
            case OP_PUSH_GLOBALREF:
            case OP_PUSH_LOCALREF:
            case OP_PUSH_VARREF:
            case OP_STORE_ROOT:
            case OP_STORE_VAR:
            case OP_STORE_UPVAR:
            case OP_SET_LOCAL:   // PARAM3 = value const index
                if (p3 < count) out[p3] = true;
                break;
            case OP_ADD_LOCAL:   // uses both PARAM2 and PARAM3 as const indices
                if (p3 < count) out[p3] = true;
                if (p2 < count) out[p2] = true;
                break;
            default:
                break;
        }
    }
}

// Returns true if the given opcode reads an operand from the const pool (PARAM3).
static bool dcmp_op_uses_const_pool(uint8_t op) {
    switch (op) {
        case OP_PUSH_CONST: case OP_PUSH_GLOBAL: case OP_PUSH_FUNCTION:
        case OP_PUSH_VAR:   case OP_PUSH_GLOBALREF: case OP_PUSH_LOCALREF:
        case OP_PUSH_VARREF: case OP_STORE_ROOT: case OP_STORE_VAR:
        case OP_STORE_UPVAR: case OP_SET_LOCAL: case OP_ADD_LOCAL:
            return true;
        default:
            return false;
    }
}

// Pattern A: SET_LOCAL whose value-constant is a non-identifier string is often
//   preceded in the const pool by the variable's name.  If const[value_ci + 1] is
//   an orphan identifier string, use it as the slot name.
//   Example: const[17] = "\n\r\t ", const[18] = "WS" → slot that holds "\n\r\t " gets name "WS".
//
// Pattern D: For a plain ITERATE (not ITERATEKV) whose key slot still has a
//   generated name, the compiler typically places the key variable's name as the
//   last orphan identifier constant in the pool just before the first string
//   literal used in the loop body.  We find that orphan and apply it.
static void dcmp_try_infer_local_names_from_const_pool(dcmp_decompiler *decompiler) {
    uint32_t n = decompiler->func->consts.count;
    if (n < 2) return;

    bool *referenced = (bool *)arena_alloc(decompiler->arena, (uint32_t)(n * sizeof(bool)), 1);
    if (!referenced) return;
    dcmp_collect_referenced_consts(decompiler, referenced, n);

    // ── Pattern A ──────────────────────────────────────────────────────────────
    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_SET_LOCAL) continue;

        uint32_t slot     = NG_PARAM2(inst);
        uint32_t value_ci = NG_PARAM3(inst);
        if (slot >= 256 || value_ci + 1 >= n) continue;

        // Skip slots that already have a meaningful name.
        if (decompiler->local_name_set[slot] &&
                !dcmp_is_generated_local_name(decompiler->local_name[slot])) continue;

        // Skip dead stores: avoid assigning semantic names to slots never read.
        if (dcmp_count_push_local_uses(decompiler, slot) == 0) continue;

        // The value being stored must be a non-identifier string (e.g. "\n\r\t ").
        ng_value_t value_cv = decompiler->func->consts.data[value_ci];
        if (value_cv.type != NGString) continue;
        if (dcmp_is_identifier_string(*value_cv.value.string)) continue;

        // The immediately following const must be an orphan identifier.
        uint32_t name_ci = value_ci + 1;
        if (referenced[name_ci]) continue;
        ng_value_t name_cv = decompiler->func->consts.data[name_ci];
        if (name_cv.type != NGString) continue;
        if (!dcmp_is_identifier_string(*name_cv.value.string)) continue;
        if (dcmp_is_global_like_name(*name_cv.value.string)) continue;
        if (dcmp_is_generated_local_name(*name_cv.value.string)) continue;

        dcmp_set_local_slot_name(decompiler, slot, *name_cv.value.string);
    }

    // ── Pattern D ──────────────────────────────────────────────────────────────
    // NEW_TABLE -> STORE_LOCAL slots are often record/dict temporaries whose
    // semantic name exists as an orphan identifier just before key constants.
    for (uint32_t i = 1; i < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) continue;
        if ((decompiler->func->insts.data[i - 1] & 0x3f) != OP_NEW_TABLE) continue;

        uint32_t slot = NG_PARAM3(decompiler->func->insts.data[i]);
        if (slot >= 256) continue;
        if (decompiler->local_name_set[slot]
                && !dcmp_is_generated_local_name(decompiler->local_name[slot])) continue;
        if (dcmp_count_push_local_uses(decompiler, slot) == 0) continue;

        uint32_t first_key_ci = 0xFFFFFFFF;
        uint32_t key_writes = 0;
        uint32_t scan_end = i + 1 + 120;
        if (scan_end > decompiler->func->insts.count) scan_end = decompiler->func->insts.count;
        for (uint32_t j = i + 1; j < scan_end; j++) {
            if ((decompiler->func->insts.data[j] & 0x3f) != OP_STORE_INDEXED) continue;
            if (j < 2) continue;
            uint32_t maybe_table = decompiler->func->insts.data[j - 2];
            uint32_t maybe_key   = decompiler->func->insts.data[j - 1];
            if ((maybe_table & 0x3f) != OP_PUSH_LOCAL || NG_PARAM3(maybe_table) != slot) continue;
            if ((maybe_key & 0x3f) != OP_PUSH_CONST) continue;
            uint32_t key_ci = NG_PARAM3(maybe_key);
            if (key_ci >= n) continue;
            ng_value_t key_cv = decompiler->func->consts.data[key_ci];
            if (key_cv.type != NGString || !dcmp_is_identifier_string(*key_cv.value.string)) continue;
            key_writes++;
            if (key_ci < first_key_ci) first_key_ci = key_ci;
        }
        if (key_writes < 2 || first_key_ci == 0xFFFFFFFF || first_key_ci == 0) continue;

        uint32_t best_ci = 0xFFFFFFFF;
        for (uint32_t ci = 0; ci < first_key_ci && ci < n; ci++) {
            if (referenced[ci]) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type != NGString) continue;
            ng_string_t s = *cv.value.string;
            if (!dcmp_is_identifier_string(s)) continue;
            if (dcmp_is_global_like_name(s)) continue;
            if (dcmp_is_generated_local_name(s)) continue;
            if (s.size <= 1) continue;
            best_ci = ci;
        }
        if (best_ci == 0xFFFFFFFF) continue;

        ng_string_t name = *decompiler->func->consts.data[best_ci].value.string;
        if (!dcmp_local_name_taken(decompiler, slot, name)) {
            dcmp_set_local_slot_name(decompiler, slot, name);
        }
    }

    // ── Pattern H ──────────────────────────────────────────────────────────────
    // PUSH_UPVAR -> STORE_LOCAL (container), immediately iterated.
    // Infer container/key names from orphan identifier constants near loop body.
    for (uint32_t i = 1; i + 3 < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i - 1] & 0x3f) != OP_PUSH_UPVAR) continue;
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) continue;
        uint32_t container_slot = NG_PARAM3(decompiler->func->insts.data[i]);
        if (container_slot >= 256) continue;

        if ((decompiler->func->insts.data[i + 1] & 0x3f) != OP_PUSH_LOCAL
                || NG_PARAM3(decompiler->func->insts.data[i + 1]) != container_slot) continue;
        if ((decompiler->func->insts.data[i + 2] & 0x3f) != OP_ITERATE) continue;
        if ((decompiler->func->insts.data[i + 3] & 0x3f) != OP_STORE_LOCAL) continue;
        uint32_t key_slot = NG_PARAM3(decompiler->func->insts.data[i + 3]);
        if (key_slot >= 256) continue;

        uint32_t first_body_ci = 0xFFFFFFFF;
        uint32_t scan_end = i + 4 + 30;
        if (scan_end > decompiler->func->insts.count) scan_end = decompiler->func->insts.count;
        for (uint32_t j = i + 4; j < scan_end; j++) {
            uint32_t ji = decompiler->func->insts.data[j];
            if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
            uint32_t ci = NG_PARAM3(ji);
            if (ci >= n) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type == NGString) {
                first_body_ci = ci;
                break;
            }
        }
        if (first_body_ci == 0xFFFFFFFF || first_body_ci == 0) continue;

        ng_string_t best_container = {0};
        uint32_t best_container_score = 0;
        for (uint32_t ci = 0; ci < first_body_ci && ci < n; ci++) {
            if (referenced[ci]) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type != NGString) continue;
            ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
            if (!dcmp_is_identifier_string(s)
                    || dcmp_is_generated_local_name(s)
                    || dcmp_is_global_like_name(s)
                    || s.size <= 1) {
                continue;
            }
            uint32_t score = s.size;
            for (uint32_t c = 0; c < s.size; c++) {
                if (s.data[c] == '_') {
                    score += 2;
                    break;
                }
            }
            if (score >= best_container_score) {
                best_container_score = score;
                best_container = s;
            }
        }

        if (best_container.size > 0
                && (!decompiler->local_name_set[container_slot]
                    || dcmp_is_generated_local_name(decompiler->local_name[container_slot]))) {
            if (!dcmp_local_name_taken(decompiler, container_slot, best_container)) {
                dcmp_set_local_slot_name(decompiler, container_slot, best_container);
            }
        }

        uint32_t best_key_ci = 0xFFFFFFFF;
        uint32_t prev_used_ci = 0xFFFFFFFF;
        for (int32_t j = (int32_t)i + 3; j >= 0; j--) {
            uint32_t ji = decompiler->func->insts.data[(uint32_t)j];
            if (!dcmp_op_uses_const_pool(ji & 0x3f)) {
                continue;
            }
            uint32_t ci = NG_PARAM3(ji);
            if (ci >= n) {
                continue;
            }
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type == NGString) {
                prev_used_ci = ci;
                break;
            }
        }
        for (uint32_t j = i + 4; j < scan_end; j++) {
            uint32_t ji = decompiler->func->insts.data[j];
            if (!dcmp_op_uses_const_pool(ji & 0x3f)) {
                continue;
            }
            uint32_t used_ci = NG_PARAM3(ji);
            if (used_ci >= n) {
                continue;
            }
            ng_value_t used_cv = decompiler->func->consts.data[used_ci];
            if (used_cv.type != NGString) {
                continue;
            }

            if (prev_used_ci != 0xFFFFFFFF && used_ci > prev_used_ci + 1) {
                for (uint32_t ci = prev_used_ci + 1; ci < used_ci; ci++) {
                    ng_value_t cv = decompiler->func->consts.data[ci];
                    if (cv.type != NGString) continue;
                    ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
                    if (!dcmp_is_identifier_string(s)
                            || dcmp_is_generated_local_name(s)
                            || dcmp_is_global_like_name(s)
                            || s.size <= 1) {
                        continue;
                    }
                    if (best_container.size > 0 && dcmp_ng_string_equal(s, best_container)) {
                        continue;
                    }
                    best_key_ci = ci;
                    break;
                }
                if (best_key_ci != 0xFFFFFFFF) {
                    break;
                }
            }
            prev_used_ci = used_ci;
        }

        if (best_key_ci != 0xFFFFFFFF) {
            ng_string_t best_key = dcmp_normalize_symbol_name(*decompiler->func->consts.data[best_key_ci].value.string);
            if (decompiler->local_name_set[key_slot]
                    && !dcmp_is_generated_local_name(decompiler->local_name[key_slot])) {
                continue;
            }
            if (!dcmp_local_name_taken(decompiler, key_slot, best_key)) {
                dcmp_set_local_slot_name(decompiler, key_slot, best_key);
            }
        }
    }

    // ── Pattern F ──────────────────────────────────────────────────────────────
    // Some table locals are named by an orphan identifier const that appears
    // after table-literal setup consts, but before the first semantic const
    // used after the STORE_LOCAL.
    for (uint32_t i = 1; i < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) continue;
        if ((decompiler->func->insts.data[i - 1] & 0x3f) != OP_NEW_TABLE) continue;

        uint32_t slot = NG_PARAM3(decompiler->func->insts.data[i]);
        if (slot >= 256 || slot <= decompiler->func->param_count) continue;
        if (decompiler->local_name_set[slot]
                && !dcmp_is_generated_local_name(decompiler->local_name[slot])) continue;
        if (dcmp_count_push_local_uses(decompiler, slot) == 0) continue;

        uint32_t max_back_ci = 0xFFFFFFFF;
        {
            uint32_t start = (i > 24) ? (i - 24) : 0;
            bool found = false;
            uint32_t best = 0;
            for (uint32_t j = start; j < i; j++) {
                uint32_t ji = decompiler->func->insts.data[j];
                if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
                uint32_t ci = NG_PARAM3(ji);
                if (!found || ci > best) {
                    best = ci;
                    found = true;
                }
            }
            if (found) max_back_ci = best;
        }

        uint32_t first_forward_ci = 0xFFFFFFFF;
        {
            uint32_t end = i + 1 + 40;
            if (end > decompiler->func->insts.count) end = decompiler->func->insts.count;
            for (uint32_t j = i + 1; j < end; j++) {
                uint32_t ji = decompiler->func->insts.data[j];
                if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
                uint32_t ci = NG_PARAM3(ji);
                if (ci >= n) continue;
                ng_value_t cv = decompiler->func->consts.data[ci];
                if (cv.type != NGString) continue;
                first_forward_ci = ci;
                break;
            }
        }
        if (first_forward_ci == 0xFFFFFFFF) continue;

        uint32_t best_ci = 0xFFFFFFFF;
        for (uint32_t ci = 0; ci < first_forward_ci && ci < n; ci++) {
            if (max_back_ci != 0xFFFFFFFF && ci <= max_back_ci) continue;
            if (referenced[ci]) continue;

            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type != NGString) continue;
            ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
            if (!dcmp_is_identifier_string(s)) continue;
            if (dcmp_is_global_like_name(s)) continue;
            if (dcmp_is_generated_local_name(s)) continue;
            if (str_cequals(s, "lamda")) continue;
            if (s.size <= 1) continue;
            best_ci = ci;
        }
        if (best_ci == 0xFFFFFFFF) continue;

        ng_string_t name = dcmp_normalize_symbol_name(*decompiler->func->consts.data[best_ci].value.string);
        if (!dcmp_local_name_taken(decompiler, slot, name)) {
            dcmp_set_local_slot_name(decompiler, slot, name);
        }
    }

    // ── Pattern G ──────────────────────────────────────────────────────────────
    // Generic loop-header shape:
    //   <call result> -> STORE_LOCAL bound_slot
    //   SET_LOCAL idx_slot <-- 1
    //   PUSH_LOCAL idx_slot; PUSH_LOCAL bound_slot; <compare>; JUMP_*
    // Use nearby orphan identifier consts to name idx/bound variables.
    for (uint32_t i = 4; i + 4 < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) continue;
        if ((decompiler->func->insts.data[i + 1] & 0x3f) != OP_SET_LOCAL) continue;
        if ((decompiler->func->insts.data[i + 2] & 0x3f) != OP_PUSH_LOCAL) continue;
        if ((decompiler->func->insts.data[i + 3] & 0x3f) != OP_PUSH_LOCAL) continue;
        if ((decompiler->func->insts.data[i + 4] & 0x3f) != OP_MATH) continue;

        uint32_t bound_slot = NG_PARAM3(decompiler->func->insts.data[i]);
        uint32_t idx_slot = NG_PARAM2(decompiler->func->insts.data[i + 1]);
        if (bound_slot >= 256 || idx_slot >= 256) continue;
        if (bound_slot <= decompiler->func->param_count || idx_slot <= decompiler->func->param_count) continue;
        if (NG_PARAM3(decompiler->func->insts.data[i + 2]) != idx_slot) continue;
        if (NG_PARAM3(decompiler->func->insts.data[i + 3]) != bound_slot) continue;
        if (dcmp_count_push_local_uses(decompiler, bound_slot) == 0
                || dcmp_count_push_local_uses(decompiler, idx_slot) == 0) continue;

        uint32_t first_body_ci = 0xFFFFFFFF;
        uint32_t scan_end = i + 5 + 48;
        if (scan_end > decompiler->func->insts.count) scan_end = decompiler->func->insts.count;
        for (uint32_t j = i + 5; j < scan_end; j++) {
            uint32_t ji = decompiler->func->insts.data[j];
            if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
            uint32_t ci = NG_PARAM3(ji);
            if (ci >= n) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type == NGString) {
                first_body_ci = ci;
                break;
            }
        }
        if (first_body_ci == 0xFFFFFFFF || first_body_ci == 0) continue;

        uint32_t max_back_ci = 0xFFFFFFFF;
        {
            uint32_t start = (i > 28) ? (i - 28) : 0;
            bool found = false;
            uint32_t best = 0;
            for (uint32_t j = start; j < i; j++) {
                uint32_t ji = decompiler->func->insts.data[j];
                if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
                uint32_t ci = NG_PARAM3(ji);
                if (!found || ci > best) {
                    best = ci;
                    found = true;
                }
            }
            if (found) max_back_ci = best;
        }

        uint32_t cand_start = 0;
        if (max_back_ci != 0xFFFFFFFF) {
            cand_start = max_back_ci + 1;
        }
        if (cand_start >= first_body_ci) continue;

        ng_string_t idx_name = {0};
        ng_string_t bound_name = {0};
        for (uint32_t ci = cand_start; ci < first_body_ci && ci < n; ci++) {
            if (dcmp_const_index_used_in_instructions(decompiler, ci)) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type != NGString) continue;
            ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
            if (!dcmp_is_identifier_string(s)) continue;
            if (dcmp_is_global_like_name(s)) continue;
            if (dcmp_is_generated_local_name(s)) continue;

            if (idx_name.size == 0
                    && (s.size == 1
                        || dcmp_ng_string_equal(s, NG_STRING("idx"))
                        || dcmp_ng_string_equal(s, NG_STRING("index")))) {
                idx_name = s;
                continue;
            }
            if (bound_name.size == 0
                    && (dcmp_ends_with(s, "_times")
                        || dcmp_ends_with(s, "count")
                        || dcmp_ends_with(s, "num")
                        || dcmp_ends_with(s, "limit")
                        || dcmp_ends_with(s, "max"))) {
                bound_name = s;
                continue;
            }
            if (bound_name.size == 0 && s.size > 1) {
                bound_name = s;
            }
        }

        if (idx_name.size == 0 && bound_name.size == 0) continue;
        if (idx_name.size > 0) {
                if (decompiler->local_name_set[idx_slot]
                    && !dcmp_is_generated_local_name(decompiler->local_name[idx_slot])
                    && dcmp_slot_has_direct_opcode_name_source(decompiler, idx_slot)) {
                idx_name.size = 0;
            }
            if (idx_name.size > 0 && !dcmp_local_name_taken(decompiler, idx_slot, idx_name)) {
                dcmp_set_local_slot_name(decompiler, idx_slot, idx_name);
            }
        }
        if (bound_name.size > 0 && !dcmp_ng_string_equal(bound_name, idx_name)) {
            if (decompiler->local_name_set[bound_slot]
                    && !dcmp_is_generated_local_name(decompiler->local_name[bound_slot])
                    && dcmp_slot_has_direct_opcode_name_source(decompiler, bound_slot)) {
                bound_name.size = 0;
            }
            if (bound_name.size > 0 && !dcmp_local_name_taken(decompiler, bound_slot, bound_name)) {
                dcmp_set_local_slot_name(decompiler, bound_slot, bound_name);
            }
        }
    }

    // ── Pattern D ──────────────────────────────────────────────────────────────
    for (uint32_t i = 0; i + 1 < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        if ((inst & 0x3f) != OP_ITERATE) continue;
        if ((decompiler->func->insts.data[i + 1] & 0x3f) != OP_STORE_LOCAL) continue;

        uint32_t key_slot = NG_PARAM3(decompiler->func->insts.data[i + 1]);
        if (key_slot >= 256) continue;
        if (dcmp_count_push_local_uses(decompiler, key_slot) == 0) continue;

        ng_string_t container_name = {0};
        if (i > 0 && (decompiler->func->insts.data[i - 1] & 0x3f) == OP_PUSH_LOCAL) {
            uint32_t container_slot = NG_PARAM3(decompiler->func->insts.data[i - 1]);
            if (container_slot < 256 && decompiler->local_name_set[container_slot]) {
                container_name = dcmp_normalize_symbol_name(decompiler->local_name[container_slot]);
            }
        }

        // Find the first const-pool-referencing instruction in the loop body
        // (up to 30 instructions ahead).
        uint32_t first_body_ci = 0xFFFFFFFF;
        uint32_t scan_end = i + 2 + 30;
        if (scan_end > decompiler->func->insts.count) scan_end = decompiler->func->insts.count;
        for (uint32_t j = i + 2; j < scan_end; j++) {
            uint32_t ji = decompiler->func->insts.data[j];
            if (dcmp_op_uses_const_pool(ji & 0x3f)) {
                first_body_ci = NG_PARAM3(ji);
                break;
            }
        }
        if (first_body_ci == 0xFFFFFFFF || first_body_ci == 0) continue;

        uint32_t prev_used_ci = 0xFFFFFFFF;
        for (int32_t j = (int32_t)i + 1; j >= 0; j--) {
            uint32_t ji = decompiler->func->insts.data[(uint32_t)j];
            if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
            uint32_t ci = NG_PARAM3(ji);
            if (ci >= n) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type == NGString) {
                prev_used_ci = ci;
                break;
            }
        }

        // Candidate 1: first orphan identifier const in the local pre-body window
        // [prev_used_ci+1, first_body_ci).
        uint32_t best_before_ci = 0xFFFFFFFF;
        uint32_t before_start = (prev_used_ci == 0xFFFFFFFF) ? 0 : (prev_used_ci + 1);
        for (uint32_t ci = before_start; ci < first_body_ci && ci < n; ci++) {
            if (referenced[ci]) continue;
            if (dcmp_const_index_used_as_symbol(decompiler, ci)) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type != NGString) continue;
            ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
            if (!dcmp_is_identifier_string(s)) continue;
            if (dcmp_is_global_like_name(s)) continue;
            if (dcmp_is_generated_local_name(s)) continue;
            if (container_name.size > 0 && dcmp_ng_string_equal(s, container_name)) continue;
            best_before_ci = ci;
            break;
        }

        // Candidate 2: first orphan identifier const in the gap
        // (first string const used in body, next used const). This catches
        // foreach key names like "key" that are emitted right after a log literal.
        uint32_t best_gap_ci = 0xFFFFFFFF;
        uint32_t first_body_string_ci = 0xFFFFFFFF;
        for (uint32_t j = i + 2; j < scan_end; j++) {
            uint32_t ji = decompiler->func->insts.data[j];
            if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
            uint32_t ci = NG_PARAM3(ji);
            if (ci >= n) continue;
            ng_value_t cv = decompiler->func->consts.data[ci];
            if (cv.type == NGString) {
                first_body_string_ci = ci;
                break;
            }
        }
        if (first_body_string_ci != 0xFFFFFFFF) {
            uint32_t next_used_ci = n;
            for (uint32_t ci = first_body_string_ci + 1; ci < n; ci++) {
                if (referenced[ci]) {
                    next_used_ci = ci;
                    break;
                }
            }
            for (uint32_t ci = first_body_string_ci + 1; ci < next_used_ci; ci++) {
                if (referenced[ci]) continue;
                if (dcmp_const_index_used_as_symbol(decompiler, ci)) continue;
                ng_value_t cv = decompiler->func->consts.data[ci];
                if (cv.type != NGString) continue;
                ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
                if (!dcmp_is_identifier_string(s)) continue;
                if (dcmp_is_global_like_name(s)) continue;
                if (dcmp_is_generated_local_name(s)) continue;
                if (container_name.size > 0 && dcmp_ng_string_equal(s, container_name)) continue;
                best_gap_ci = ci;
                break;
            }
        }

        uint32_t best_ci = (best_before_ci != 0xFFFFFFFF) ? best_before_ci : best_gap_ci;
        if (best_ci == 0xFFFFFFFF) continue;

        ng_string_t name = dcmp_normalize_symbol_name(*decompiler->func->consts.data[best_ci].value.string);

        if (decompiler->local_name_set[key_slot]
            && !dcmp_is_generated_local_name(decompiler->local_name[key_slot])) {
            continue;
        }

        if (!dcmp_local_name_taken(decompiler, key_slot, name)) {
            dcmp_set_local_slot_name(decompiler, key_slot, name);
        }
    }
}

static void dcmp_infer_slot_names_from_bytecode(dcmp_decompiler *decompiler) {
    dcmp_try_infer_this_slot_name(decompiler);
    dcmp_try_infer_single_actor_param(decompiler);
    dcmp_try_infer_name_actor_params(decompiler);
    dcmp_try_infer_param_names_from_consts(decompiler);
    dcmp_try_infer_local_names_from_call_results(decompiler);
    dcmp_try_infer_local_names_from_direct_source(decompiler);
    dcmp_try_infer_local_names_from_usage(decompiler);
    dcmp_try_infer_local_names_from_bool_store(decompiler);
    dcmp_try_infer_local_names_from_set_local(decompiler);
    dcmp_try_infer_index_locals_from_arraycount(decompiler);
    dcmp_try_infer_local_names_from_const_pool(decompiler);
    dcmp_try_refine_param_names_from_null_fallback(decompiler);

    for (uint32_t i = 0; i + 1 < decompiler->func->insts.count; i++) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        if (op != OP_ITERATE && op != OP_ITERATEKV) {
            continue;
        }

        // NOTE: NG_PARAM3(OP_ITERATE/OP_ITERATEKV) is the counter slot, NOT a constant index.
        // Do NOT read it as a constant reference - previous code incorrectly did this.
        
        if ((decompiler->func->insts.data[i + 1] & 0x3f) == OP_STORE_LOCAL) {
            uint32_t val_slot = NG_PARAM3(decompiler->func->insts.data[i + 1]);
            if (op == OP_ITERATEKV && i + 2 < decompiler->func->insts.count
                    && (decompiler->func->insts.data[i + 2] & 0x3f) == OP_STORE_LOCAL) {
                // For ITERATEKV: infer semantic names for key and value from container
                ng_string_t key_name = {0};
                ng_string_t val_name = NG_STRING("value");
                bool container_looks_like_dataset = false;

                uint32_t first_body_string_ci = 0xFFFFFFFF;
                uint32_t scan_end = i + 3 + 30;
                if (scan_end > decompiler->func->insts.count) scan_end = decompiler->func->insts.count;
                for (uint32_t j = i + 3; j < scan_end; j++) {
                    uint32_t ji = decompiler->func->insts.data[j];
                    if (!dcmp_op_uses_const_pool(ji & 0x3f)) continue;
                    uint32_t ci = NG_PARAM3(ji);
                    if (ci >= decompiler->func->consts.count) continue;
                    ng_value_t cv = decompiler->func->consts.data[ci];
                    if (cv.type == NGString) {
                        first_body_string_ci = ci;
                        break;
                    }
                }
                if (first_body_string_ci != 0xFFFFFFFF) {
                    uint32_t next_used_ci = decompiler->func->consts.count;
                    for (uint32_t ci = first_body_string_ci + 1; ci < decompiler->func->consts.count; ci++) {
                        if (dcmp_const_index_used_in_instructions(decompiler, ci)) {
                            next_used_ci = ci;
                            break;
                        }
                    }
                    for (uint32_t ci = first_body_string_ci + 1; ci < next_used_ci; ci++) {
                        if (dcmp_const_index_used_in_instructions(decompiler, ci)) continue;
                        ng_value_t cv = decompiler->func->consts.data[ci];
                        if (cv.type != NGString) continue;
                        ng_string_t cand = dcmp_normalize_symbol_name(*cv.value.string);
                        if (!dcmp_is_identifier_string(cand)
                                || dcmp_is_generated_local_name(cand)
                                || dcmp_is_global_like_name(cand)
                                || cand.size <= 1) {
                            continue;
                        }
                        key_name = cand;
                        break;
                    }
                }
                
                // Try to infer value name from container by looking backward
                if (i > 0) {
                    uint32_t prev_inst = decompiler->func->insts.data[i - 1];
                    uint8_t prev_op = prev_inst & 0x3f;
                    ng_string_t container = {0};
                    
                    if (prev_op == OP_PUSH_LOCAL) {
                        // Container is a local variable
                        uint32_t container_slot = NG_PARAM3(prev_inst);
                        if (decompiler->local_name_set[container_slot]) {
                            container = decompiler->local_name[container_slot];
                        } else {
                            container = dcmp_local_slot_name(decompiler, container_slot);
                        }
                    } else if (prev_op == OP_PUSH_VAR || prev_op == OP_PUSH_GLOBAL) {
                        // Container is a global variable
                        uint32_t ci = NG_PARAM3(prev_inst);
                        if (ci < decompiler->func->consts.count) {
                            ng_value_t cv = decompiler->func->consts.data[ci];
                            if (cv.type == NGString) {
                                container = *cv.value.string;
                            }
                        }
                    } else if (prev_op == OP_PUSH_UPVAR) {
                        uint32_t upvar_slot = NG_PARAM3(prev_inst);
                        container = dcmp_local_slot_name(decompiler, upvar_slot);
                    }
                    
                    // Try to normalize and singularize container name for value variable
                    if (container.size > 0) {
                        ng_string_t normalized = dcmp_normalize_symbol_name(container);
                        if (normalized.size > 0) {
                            if (dcmp_ends_with(normalized, "_data")
                                    || dcmp_ends_with(normalized, "_dat")
                                    || dcmp_ends_with(normalized, "data")) {
                                container_looks_like_dataset = true;
                            }
                            ng_string_t singular = dcmp_singularize_name(decompiler->arena, normalized);
                            if (dcmp_is_identifier_string(singular) && !dcmp_is_global_like_name(singular)) {
                                val_name = singular;
                            }
                        }
                    }
                }

                // Generic bytecode-driven refinement: when iterating a "*_data" container
                // in key/value mode, the value is usually one row of that dataset.
                if (container_looks_like_dataset
                        || dcmp_ng_string_equal(val_name, NG_STRING("value"))
                        || dcmp_ends_with(val_name, "_data")) {
                    if (!dcmp_local_name_taken(decompiler, NG_PARAM3(decompiler->func->insts.data[i + 2]), NG_STRING("row"))) {
                        val_name = NG_STRING("row");
                    }
                }
                
                if (decompiler->local_name_set[val_slot]
                    && !dcmp_is_generated_local_name(decompiler->local_name[val_slot])
                    && dcmp_slot_has_direct_opcode_name_source(decompiler, val_slot)) {
                    key_name.size = 0;
                }

                if (key_name.size > 0 && !dcmp_local_name_taken(decompiler, val_slot, key_name)) {
                    dcmp_set_local_slot_name(decompiler, val_slot, key_name);
                } else if (!dcmp_local_name_taken(decompiler, val_slot, NG_STRING("idx"))) {
                    dcmp_set_local_slot_name(decompiler, val_slot, NG_STRING("idx"));
                }
                uint32_t value_slot = NG_PARAM3(decompiler->func->insts.data[i + 2]);

                if (value_slot < 256
                        && decompiler->local_name_set[value_slot]
                        && !dcmp_is_generated_local_name(decompiler->local_name[value_slot])
                        && dcmp_slot_has_direct_opcode_name_source(decompiler, value_slot)) {
                    val_name = NG_STRING("value");
                }

                if (value_slot < 256
                        && (!decompiler->local_name_set[value_slot]
                            || dcmp_is_generated_local_name(decompiler->local_name[value_slot]))
                        && !dcmp_local_name_taken(decompiler, value_slot, val_name)) {
                    dcmp_set_local_slot_name(decompiler, value_slot, val_name);
                } else if (value_slot < 256
                        && (!decompiler->local_name_set[value_slot]
                            || dcmp_is_generated_local_name(decompiler->local_name[value_slot]))
                        && !dcmp_local_name_taken(decompiler, value_slot, NG_STRING("val"))) {
                    dcmp_set_local_slot_name(decompiler, value_slot, NG_STRING("val"));
                }
            }
            // For plain ITERATE, don't try to infer a semantic name from the slot index
            // Let other inference passes handle naming
        }
    }

    for (uint32_t i = 2; i < decompiler->func->insts.count; i++) {
        if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }
        if ((decompiler->func->insts.data[i - 1] & 0x3f) != OP_FCALL) {
            continue;
        }
        if ((decompiler->func->insts.data[i - 2] & 0x3f) != OP_PUSH_VAR) {
            continue;
        }

        uint32_t callee_const = NG_PARAM3(decompiler->func->insts.data[i - 2]);
        uint32_t slot = NG_PARAM3(decompiler->func->insts.data[i]);

        if (!decompiler->local_name_set[slot] && dcmp_const_string_equals(decompiler, callee_const, "regexcompile")) {
            for (uint32_t k = 0; k < decompiler->func->consts.count; k++) {
                if (dcmp_const_string_equals(decompiler, k, "re")) {
                    dcmp_set_local_slot_name(decompiler, slot, *decompiler->func->consts.data[k].value.string);
                    break;
                }
            }
        }

        if (!decompiler->local_name_set[slot] && dcmp_const_string_equals(decompiler, callee_const, "regexcapture")) {
            for (uint32_t k = 0; k < decompiler->func->consts.count; k++) {
                if (dcmp_const_string_equals(decompiler, k, "a")) {
                    dcmp_set_local_slot_name(decompiler, slot, *decompiler->func->consts.data[k].value.string);
                    break;
                }
            }
        }
    }

    ng_string_t dict_name = {0};
    for (uint32_t k = 0; k < decompiler->func->consts.count; k++) {
        ng_value_t v = decompiler->func->consts.data[k];
        if (v.type != NGString) {
            continue;
        }
        ng_string_t s = *v.value.string;
        if (s.size >= 5 && memcmp(s.data + s.size - 5, "_dict", 5) == 0) {
            dict_name = s;
            break;
        }
    }

    if (dict_name.size > 0) {
        for (uint32_t i = 3; i < decompiler->func->insts.count; i++) {
            if ((decompiler->func->insts.data[i] & 0x3f) != OP_STORE_INDEXED) {
                continue;
            }
            if ((decompiler->func->insts.data[i - 3] & 0x3f) == OP_PUSH_LOCAL) {
                uint32_t table_slot = NG_PARAM3(decompiler->func->insts.data[i - 3]);
                if (!decompiler->local_name_set[table_slot]) {
                    dcmp_set_local_slot_name(decompiler, table_slot, dict_name);
                }
            }
        }
    }
}

static dcmp_decompiler* dcmp_init(arena_t* arena, dink_t* dink, dink_func_t* func) {
    dcmp_decompiler* decompiler = ARENA_ALLOC(arena, dcmp_decompiler);
    decompiler->arena = arena;
    decompiler->dink = dink;
    decompiler->func = func;
    decompiler->leaders = 0;
    decompiler->blocks = 0;
    memset(decompiler->local_declared, 0, sizeof(decompiler->local_declared));
    memset(decompiler->local_name_set, 0, sizeof(decompiler->local_name_set));
    memset(decompiler->local_hidden, 0, sizeof(decompiler->local_hidden));
    memset(decompiler->local_ssa_version, 0, sizeof(decompiler->local_ssa_version));
    decompiler->ssa_enabled = true;
    decompiler->local_declared[0] = true;
    decompiler->foreach_skip_store_local = 0;
    decompiler->parent = NULL;
    for (uint32_t i = 1; i <= func->param_count && i < 256; i++) {
        decompiler->local_declared[i] = true;
    }
    dcmp_infer_slot_names_from_bytecode(decompiler);
    return decompiler;
}

static dcmp_decompiler *dcmp_active_decompiler = 0;

static bool dcmp_symbol_is_local_name(dcmp_decompiler *decompiler, ng_string_t name) {
    if (!decompiler || !name.data) {
        return false;
    }
    for (uint32_t slot = 0; slot < 256; slot++) {
        if (!decompiler->local_name_set[slot]) {
            continue;
        }
        if (dcmp_ng_string_equal(decompiler->local_name[slot], name)) {
            return true;
        }
    }
    return false;
}

static bool dcmp_name_has_numeric_suffix(ng_string_t name) {
    if (name.size < 3) {
        return false;
    }
    int32_t i = (int32_t)name.size - 1;
    if (name.data[i] < '0' || name.data[i] > '9') {
        return false;
    }
    while (i >= 0 && name.data[i] >= '0' && name.data[i] <= '9') {
        i--;
    }
    return i >= 0 && name.data[i] == '_';
}

static ng_string_t dcmp_strip_numeric_suffix(arena_t *arena, ng_string_t name) {
    if (!dcmp_name_has_numeric_suffix(name)) {
        return name;
    }
    int32_t i = (int32_t)name.size - 1;
    while (i >= 0 && name.data[i] >= '0' && name.data[i] <= '9') {
        i--;
    }
    if (i <= 0) {
        return name;
    }
    return str_format(arena, "%.*s", i, name.data);
}

static ng_string_t dcmp_slot_base_name(dcmp_decompiler *decompiler, uint32_t slot) {
    ng_string_t cur = {0};
    if (slot < 256 && decompiler->local_name_set[slot]) {
        cur = decompiler->local_name[slot];
    } else if (slot > 0 && slot <= decompiler->func->param_count) {
        cur = str_format(decompiler->arena, "param%u", slot - 1);
    } else {
        cur = str_format(decompiler->arena, "local%u", slot);
    }
    return dcmp_strip_numeric_suffix(decompiler->arena, cur);
}

static void dcmp_promote_slot_ssa_name(dcmp_decompiler *decompiler, uint32_t slot) {
    if (!decompiler->ssa_enabled || slot >= 256) {
        return;
    }
    ng_string_t base = dcmp_slot_base_name(decompiler, slot);
    uint16_t next_ver = (uint16_t)(decompiler->local_ssa_version[slot] + 1);
    decompiler->local_ssa_version[slot] = next_ver;
    decompiler->local_name_set[slot] = true;
    decompiler->local_name[slot] = str_format(decompiler->arena, "%.*s_%u", (int)base.size, base.data, (uint32_t)next_ver);
}

static bool dcmp_local_needs_decl(dcmp_decompiler *decompiler, uint32_t slot) {
    if (slot >= 256) return false;
    if (decompiler->local_hidden[slot]) {
        decompiler->local_declared[slot] = true;
        return false;
    }
    if (decompiler->local_declared[slot]) return false;
    decompiler->local_declared[slot] = true;
    return slot > decompiler->func->param_count;
}

static void dcmp_emit_hoisted_nested_first_locals(dcmp_decompiler *decompiler) {
    if (!decompiler || stbds_arrlenu(decompiler->blocks) == 0) {
        return;
    }

    bool seen_slot[256] = {0};

    for (uint32_t i = 0; i < decompiler->func->insts.count; i++) {
        uint32_t inst = decompiler->func->insts.data[i];
        uint8_t op = inst & 0x3f;
        uint32_t slot = UINT32_MAX;
        if (op == OP_STORE_LOCAL) {
            slot = NG_PARAM3(inst);
        } else if (op == OP_SET_LOCAL) {
            slot = NG_PARAM2(inst);
        } else if (op == OP_PUSH_LOCAL || op == OP_PUSH_LOCALREF) {
            slot = NG_PARAM3(inst);
        } else if (op == OP_ADD_LOCAL) {
            slot = NG_PARAM2(inst);
        }
        if (slot < 256) {
            seen_slot[slot] = true;
        }
    }

    for (uint32_t slot = decompiler->func->param_count + 1; slot < 256; slot++) {
        if (decompiler->local_hidden[slot] || decompiler->local_declared[slot]) {
            continue;
        }
        if (!seen_slot[slot]) {
            continue;
        }

        ng_string_t slot_name = dcmp_local_slot_name(decompiler, slot);
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "local %.*s = null\n", (int)slot_name.size, slot_name.data);
        decompiler->local_declared[slot] = true;
    }
}

static ng_string_t dcmp_local_slot_name(dcmp_decompiler *decompiler, uint32_t slot) {
    if (slot < 256 && decompiler->local_name_set[slot]) {
        return decompiler->local_name[slot];
    }
    if (slot > 0 && slot <= decompiler->func->param_count) {
        return str_format(decompiler->arena, "param%u", slot - 1);
    }
    return str_format(decompiler->arena, "local%u", slot);
}

// Return a readable name for closure upvars when we can infer one from bytecode.
// Generic pattern handled here:
//   PUSH_UPVAR c,s
//   RETURN
// with exactly one orphan identifier const in the function const-pool.
// This matches tiny getter wrappers like getCollectableKeys/getMasterCollectableList
// without hardcoding any function names.
static ng_string_t dcmp_upvar_slot_name(dcmp_decompiler *decompiler, uint32_t closure, uint32_t slot) {
    if (decompiler->func->insts.count >= 2) {
        uint32_t i0 = decompiler->func->insts.data[0];
        uint32_t i1 = decompiler->func->insts.data[1];
        if ((i0 & 0x3f) == OP_PUSH_UPVAR
                && NG_PARAM2(i0) == closure
                && NG_PARAM3(i0) == slot
                && (i1 & 0x3f) == OP_RETURN) {
            uint32_t n = decompiler->func->consts.count;
            if (n > 0) {
                bool *referenced = (bool *)arena_alloc(decompiler->arena, (uint32_t)(n * sizeof(bool)), 1);
                if (referenced) {
                    dcmp_collect_referenced_consts(decompiler, referenced, n);

                    uint32_t best = 0xFFFFFFFF;
                    for (uint32_t ci = 0; ci < n; ci++) {
                        if (referenced[ci]) continue;
                        ng_value_t cv = decompiler->func->consts.data[ci];
                        if (cv.type != NGString) continue;
                        if (!dcmp_is_identifier_string(*cv.value.string)) continue;
                        if (dcmp_is_global_like_name(*cv.value.string)) continue;
                        if (dcmp_is_generated_local_name(*cv.value.string)) continue;

                        if (best != 0xFFFFFFFF) {
                            best = 0xFFFFFFFF; // ambiguous: more than one candidate
                            break;
                        }
                        best = ci;
                    }

                    if (best != 0xFFFFFFFF) {
                        return *decompiler->func->consts.data[best].value.string;
                    }
                }
            }
        }
    }

    // Walk up the parent chain: closure N = N levels up
    if (slot < 256) {
        dcmp_decompiler *ancestor = decompiler->parent;
        for (uint32_t depth = 1; depth < closure && ancestor; depth++) {
            ancestor = ancestor->parent;
        }
        if (ancestor && closure > 0) {
            // The slot in the ancestor is 1-based (slot 0 = "this", slots 1..param_count = params)
            if (ancestor->local_name_set[slot]) {
                return ancestor->local_name[slot];
            }
            // Fall back to the ancestor's default slot name (param0, param1, localN)
            return dcmp_local_slot_name(ancestor, slot);
        }
    }

    if (closure == 1 && decompiler->dink && decompiler->func && decompiler->func->script_name) {
        ng_string_t root_name = {0};
        if (dcmp_try_find_root_upvar_name(decompiler->dink, decompiler->func->script_name, slot, &root_name)) {
            return root_name;
        }
    }

    return str_format(decompiler->arena, "closure%u_local%u", closure, slot);
}

/// @brief Get the jump amount from a jump instruction
/// @param inst The jump instruction
/// @return The jump amount
static int dcmp_get_jump_amount(uint32_t inst) {
  return (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
}

/// @brief Comparison function for qsort to sort uint32_t values in ascending order
/// @param a Pointer to the first value
/// @param b Pointer to the second value
/// @return Negative value if a < b, zero if a == b, positive value if a > b
static int dcmp_uint32(const void* a, const void* b) {
    uint32_t ua = *(const uint32_t*)a;
    uint32_t ub = *(const uint32_t*)b;
    return (ua > ub) - (ua < ub);
}

static uint32_t dcmp_find_iterate_start(dcmp_decompiler* decompiler, uint32_t index) {
    for (int32_t i = (int32_t)index - 1; i >= 0; i--) {
        uint32_t opcode = decompiler->func->insts.data[i];
        if ((opcode & 0x3f) == OP_STORE_LOCAL) {
            return i;
        }
    }
    return 0;
}

/// @brief Find the leaders in a function's instruction stream
/// @param decompiler The decompiler instance to store the leaders in
static void dcmp_find_leaders(dcmp_decompiler* decompiler) {
    dink_func_t* func = decompiler->func;
    if(func->insts.count == 0) return;
    stbds_hmput(decompiler->leaders, 0, 0);
    for (uint32_t i = 0; i < func->insts.count; i++) {
        uint32_t opcode = func->insts.data[i];
        switch(opcode & 0x3f) {
            case OP_JUMP:
            case OP_JUMP_FALSE:
            case OP_JUMP_TRUE: {
                uint32_t jump_target = i + dcmp_get_jump_amount(opcode) + 1;
                stbds_hmput(decompiler->leaders, jump_target, 0); // jump target
                stbds_hmput(decompiler->leaders, i + 1, 0); // next instruction
                break;
            }
            case OP_ITERATE:
            case OP_ITERATEKV: {
                uint32_t jump_target = i + dcmp_get_jump_amount(opcode) + 1;
                uint32_t iterate_start = dcmp_find_iterate_start(decompiler, i);
                // stbds_hmput(decompiler->leaders, iterate_start, 0);
                stbds_hmput(decompiler->leaders, i + 1, 0); // next instruction
                stbds_hmput(decompiler->leaders, jump_target, 0);
                break;
            }
        }
    }
    qsort(decompiler->leaders, stbds_hmlenu(decompiler->leaders), sizeof(dcmp_leader), dcmp_uint32);
    // fprintf(stdout, "// leaders 2\n");
    // for (uint32_t i = 0; i < stbds_hmlenu(decompiler->leaders); i++) {
    //     fprintf(stdout, "//     leader %u\n", decompiler->leaders[i].key);
    // }
}

/// @brief Build basic blocks from the leaders in a function's instruction stream
/// @param func The function to analyze
/// @param decompiler The decompiler instance to store the basic blocks in
static void dcmp_build_blocks(dcmp_decompiler* decompiler) {
    dink_func_t* func = decompiler->func;
    for (uint32_t i = 0; i < stbds_hmlenu(decompiler->leaders); i++) {
        uint32_t start = decompiler->leaders[i].key;
        uint32_t end = (i + 1 < stbds_hmlenu(decompiler->leaders)) ? decompiler->leaders[i + 1].key : func->insts.count;
        dcmp_basic_block block = {
            .start = start,
            .end = end,
        };
        stbds_arrpush(decompiler->blocks, block);
    }
}

/// @brief Build a basic block from a given index
/// @param decompiler The decompiler instance
/// @param index The index to build the block from
/// @return Pointer to the built basic block
static dcmp_basic_block* dcmp_build_block(dcmp_decompiler* decompiler, uint32_t index) {
    for (uint32_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        if (decompiler->blocks[i].start == index) {
            return &decompiler->blocks[i];
        }
    }
    return 0;
}

/// @brief Check if a block is in a list of blocks
/// @param blocks The list of blocks
/// @param block The block to check
/// @return true if the block is in the list, false otherwise
static bool dcmp_in_block(dcmp_basic_block** blocks, dcmp_basic_block* block) {
    for (uint32_t i = 0; i < stbds_arrlenu(blocks); i++) {
        if(blocks[i] == block) return true;
    }
    return false;
}

/// @brief  Add an edge between two basic blocks in the control flow graph
/// @param decompiler The decompiler instance
/// @param from The source basic block
/// @param to The destination basic block
static void dcmp_add_edge(dcmp_decompiler* decompiler, dcmp_basic_block* from, dcmp_basic_block* to) {
    if (!dcmp_in_block(from->successors, to)) {
        stbds_arrput(from->successors, to);
    }
    if (!dcmp_in_block(to->predecessors, from)) {
        stbds_arrput(to->predecessors, from);
    }
}

/// @brief Connect basic blocks in a function's instruction stream based on jump instructions
/// @param decompiler The decompiler instance
static void dcmp_connect_blocks(dcmp_decompiler* decompiler) {
    for (uint32_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block* block = &decompiler->blocks[i];
        uint32_t last_idx = block->end - 1;
        uint32_t op = decompiler->func->insts.data[last_idx] & 0x3f;
        switch(op) {
            case OP_JUMP: {
                int target = block->end + dcmp_get_jump_amount(decompiler->func->insts.data[last_idx]);
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, target));
                break;
            }
            case OP_JUMP_FALSE:
            case OP_JUMP_TRUE: {
                int target = block->end + dcmp_get_jump_amount(decompiler->func->insts.data[last_idx]);
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, target));
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, block->end));
                break;
            }
            case OP_ITERATE:
            case OP_ITERATEKV: {
                int target = block->end + dcmp_get_jump_amount(decompiler->func->insts.data[last_idx]);
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, target));
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, block->end));
                break;
            }
            case OP_RETURN:
            break;
            default: {
                dcmp_basic_block* end_block = dcmp_build_block(decompiler, block->end);
                if(end_block) {
                    dcmp_add_edge(decompiler, block, end_block);
                }
            }
            break;
        }
    }
}

/// @brief Find the immediate dominator of a basic block by intersecting the dominator paths of its predecessors
/// @param decompiler The decompiler instance
/// @param a The first basic block
/// @param b The second basic block
/// @return The intersected immediate dominator
static dcmp_basic_block* dcmp_intersect(dcmp_decompiler* decompiler, dcmp_basic_block* a, dcmp_basic_block* b) {
    while (a != b) {
        while (a->postorder_num < b->postorder_num) a = a->idom;
        while (b->postorder_num < a->postorder_num) b = b->idom;
    }
    return a;
}

static void dcmp_dfs_po(dcmp_decompiler* decompiler, dcmp_basic_block* b, bool* visited, dcmp_basic_block** po, uint32_t* po_counter, uint32_t n) {
    visited[b->start] = true;
    for (size_t i = 0; i < stbds_arrlenu(b->successors); i++) {
        dcmp_basic_block *s = b->successors[i];
        if ((size_t)s->start < n && !visited[s->start])
            dcmp_dfs_po(decompiler, s, visited, po, po_counter, n);
    }
    b->postorder_num = *po_counter;
    po[(*po_counter)++] = b;
}

static void dcmp_compute_dominators(dcmp_decompiler* decompiler) {
    dcmp_basic_block* entry = &decompiler->blocks[0];
    uint32_t n = decompiler->func->insts.count;

    uint64_t pos = arena_pos(decompiler->arena);
    bool *v = ARENA_ALLOC_ARRAY(decompiler->arena, bool, n);
    dcmp_basic_block **po = ARENA_ALLOC_ARRAY(decompiler->arena, dcmp_basic_block*, n);

    uint32_t po_counter = 0;
    dcmp_dfs_po(decompiler, entry, v, po, &po_counter, n);

    int n_reach = po_counter;

    entry->idom = entry;

    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = n_reach - 1; i >= 0; i--) {
            dcmp_basic_block *b = po[i];
            if (b == entry) continue;

            dcmp_basic_block *new_idom = 0;
            for (size_t p = 0; p < stbds_arrlenu(b->predecessors); p++) {
                dcmp_basic_block *pred = b->predecessors[p];
                if (!pred->idom) continue;
                new_idom = new_idom ? dcmp_intersect(decompiler, pred, new_idom) : pred;
            }
            if (new_idom && new_idom != b->idom) {
                b->idom  = new_idom;
                changed  = true;
            }
        }
    }

    // dominator tree construction
    entry->idom = 0;
    for (int i = 0; i < n_reach; i++) {
        dcmp_basic_block *b = po[i];
        if (b == entry || !b->idom) continue;
        stbds_arrpush(b->idom->idom_children, b);
    }

    arena_restore(decompiler->arena, pos);
}

void dcmp_compute_dominance_frontier(dcmp_decompiler* decompiler) {
    for (size_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (!b || stbds_arrlenu(b->predecessors) < 2) continue;
        for (size_t p = 0; p < stbds_arrlenu(b->predecessors); p++) {
            dcmp_basic_block *runner = b->predecessors[p];
            while (runner && runner != b->idom) {
                if (!dcmp_arrfind(runner->df, b))
                    stbds_arrpush(runner->df, b);
                runner = runner->idom;
            }
        }
    }
}

/// @brief Perform a depth-first search to find back edges in the control flow graph
/// @param decompiler The decompiler instance
/// @param b The starting basic block
/// @param color The color array used to track the state of each block
/// @param out The array to store the found back edges
/// @param n The number of basic blocks
static void dcmp_dfs_backedges(dcmp_decompiler* decompiler, dcmp_basic_block* b, dcmp_color *color, uint32_t n) {
    // fprintf(stderr, "dfs_be: visiter B%d addr=%p successors.size=%zu\n",
    //         b->start, (void*)b, stbds_arrlenu(b->successors));

    color[b->start] = COLOR_GREY;

    for (uint32_t i = 0; i < stbds_arrlenu(b->successors); i++) {
        dcmp_basic_block *succ = b->successors[i];
        // fprintf(stderr, "  → B%d (start=%d)  guard: %d >= %zu ? %s\n",
        //         succ->start, succ->start, succ->start, n,
        //         (size_t)succ->start >= n ? "SKIP" : "ok");
        if (succ->start >= n) continue;
        // fprintf(stderr, "  col[%d] = %d  (WHITE=%d GREY=%d BLACK=%d)\n",
        //         succ->start, color[succ->start], COLOR_WHITE, COLOR_GREY, COLOR_BLACK);

        if (color[succ->start] == COLOR_GREY) {
            // edge from b to succ is a back edge
            dcmp_back_edge edge = (dcmp_back_edge){ .tail = b, .header = succ };
            stbds_arrpush(decompiler->back_edges, edge);
        } else if (color[succ->start] == COLOR_WHITE) {
            dcmp_dfs_backedges(decompiler, succ, color, n);
        }
    }

    color[b->start] = COLOR_BLACK;
}

/// @brief Find back edges in the control flow graph of a function
/// @param decompiler The decompiler instance
static void dcmp_find_back_edges(dcmp_decompiler* decompiler) {

    /* ── Vérification de l'état réel des blocs ── */
    for (size_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (!b) continue;
        // fprintf(stderr, "find_back_edges: B%d addr=%p successors.size=%zu\n",
        //     b->start, (void*)b, stbds_arrlenu(b->successors));
    }

    dink_func_t* func = decompiler->func;
    uint64_t pos = arena_pos(decompiler->arena);
    dcmp_color* color = ARENA_ALLOC_ARRAY(decompiler->arena, dcmp_color, func->insts.count);
    memset(color, 0, sizeof(dcmp_color) * func->insts.count);
    dcmp_dfs_backedges(decompiler, decompiler->blocks, color, func->insts.count);
    arena_restore(decompiler->arena, pos);
}

/// @brief Dump the basic blocks of a function to a file
/// @param decompiler The decompiler instance
/// @param file The file to write the output to
static void dcmp_dump_blocks(dcmp_decompiler* decompiler, FILE* file) {
    return;
    fprintf(file, "// leaders\n");
    for (uint32_t i = 0; i < stbds_hmlenu(decompiler->leaders); i++) {
        fprintf(file, "//     leader %u\n", decompiler->leaders[i].key);
    }
    
    fprintf(file, "// blocks\n");
    for (uint32_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block block = decompiler->blocks[i];
        fprintf(file, "//   block %u\n", block.start);
        for (uint32_t j = block.start; j < block.end; j++) {
            fprintf(file, "//     [%u] 0x%X\n", j, j);
        }
        fprintf(file, "//   block %u predecessors\n", block.start);
        for (uint32_t j = 0; j < stbds_arrlenu(block.predecessors); j++) {
            fprintf(file, "//     predecessor %u\n", block.predecessors[j]->start);
        }
        fprintf(file, "//   block %u successors\n", block.start);
        for (uint32_t j = 0; j < stbds_arrlenu(block.successors); j++) {
            fprintf(file, "//     successor %u\n", block.successors[j]->start);
        }
    }

    fprintf(file, "// back edges\n");
    for (uint32_t i = 0; i < stbds_arrlenu(decompiler->back_edges); i++){
        dcmp_back_edge* edge = &decompiler->back_edges[i];
        fprintf(file, "//   back edge from block %u to block %u\n", edge->tail->start, edge->header->start);
    }
    
    // fprintf(file, "// immediate dominators\n");
    // for (uint32_t i = 0; i < stbds_hmlenu(decompiler->idominators); i++) {
    //     dcmp_dominator_hash_entry* entry = &decompiler->idominators[i];
    //     fprintf(file, "//   block %u is dominated by block %u\n", entry->key->start, entry->value ? entry->value->start : -1);
    // }
    
}

/// @brief Check if a basic block dominates another basic block
/// @param decompiler The decompiler instance
/// @param d The potential dominator block
/// @param n The block to check
/// @return true if d dominates n, false otherwise
static bool dcmp_dominates(dcmp_decompiler* decompiler, dcmp_basic_block *d, dcmp_basic_block *n) {
    // d dominates n if d is on every path from the entry block to n
    dcmp_basic_block* cur = n;
    while (cur != 0) {
        if (cur == d)  return true;
        if (!cur->idom || cur->idom == cur) break;  // root block reached without finding d
        cur = cur->idom;
    }
    return false;
}

/// @brief Check if a block is in a list of blocks
/// @param blocks The list of blocks
/// @param block The block to check
/// @return true if the block is in the list, false otherwise
static bool dcmp_arrfind(dcmp_basic_block** blocks, dcmp_basic_block* block) {
    for (uint32_t i = 0; i < stbds_arrlenu(blocks); i++) {
        if(blocks[i] == block) return true;
    }
    return false;
}

/// @brief Create a natural loop from a header and a tail block
/// @param decompiler The decompiler instance
/// @param header The header block of the loop
/// @param tail The tail block of the loop
/// @return A pointer to the created loop
static dcmp_loop *dcmp_natural_loop(dcmp_decompiler* decompiler, dcmp_basic_block *header, dcmp_basic_block *tail) {
    dcmp_loop *loop = ARENA_ALLOC(decompiler->arena, dcmp_loop);
    memset(loop, 0, sizeof(dcmp_loop));
    loop->header = header;
    loop->latch = tail;
    loop->blocks = 0;
    loop->kind = LOOP_WHILE; // default to while, will be reclassified later
    loop->incr_start_idx = -1;
    loop->incr_end_idx = -1;
    loop->init_slot = UINT32_MAX;
    loop->init_const_idx = UINT32_MAX;

    stbds_arrput(loop->blocks, header);
    if (tail != header) stbds_arrput(loop->blocks, tail);

    dcmp_basic_block *worklist[256];
    int worklist_size = 0;
    if (tail != header) worklist[worklist_size++] = tail;

    while (worklist_size > 0) {
        dcmp_basic_block *current = worklist[--worklist_size];
        for (uint32_t i = 0; i < stbds_arrlenu(current->predecessors); i++) {
            dcmp_basic_block *pred = current->predecessors[i];
            if (pred == header) continue; 
            if (loop_has_block(loop, pred)) continue;
            stbds_arrput(loop->blocks, pred);
            worklist[worklist_size++] = pred;
        }
    }

    // fprintf(stderr, "natural_loop B%d→B%d: n_blocks=%zu blocks=",
    //         header->start, tail->start, stbds_arrlenu(loop->blocks));
    // for (size_t i = 0; i < stbds_arrlenu(loop->blocks); i++)
    //     fprintf(stderr, "B%d ", loop->blocks[i]->start);
    // fprintf(stderr, "\n");

    return loop;
}

bool loop_has_block(const dcmp_loop *l, const dcmp_basic_block *b) {
    for (size_t i = 0; i < stbds_arrlenu(l->blocks); i++)
        if (l->blocks[i] == b) return true;
    return false;
}

static dcmp_basic_block *find_exit_block(const dcmp_loop *l) {
    for (size_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
        dcmp_basic_block *succ = l->header->successors[i];
        if (!loop_has_block(l, succ))
            return succ;
    }
    /* Chercher dans les autres blocs si le header n'a pas de sortie directe */
    for (size_t i = 0; i < stbds_arrlenu(l->blocks); i++) {
        dcmp_basic_block *b = l->blocks[i];
        if (b == l->header) continue;
        for (size_t s = 0; s < stbds_arrlenu(b->successors); s++) {
            dcmp_basic_block *succ = b->successors[s];
            if (!loop_has_block(l, succ))
                return succ;
        }
    }
    return 0;
}

static dcmp_basic_block *find_body_block(const dcmp_loop *l) {
    for (size_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
        dcmp_basic_block *succ = l->header->successors[i];
        if (loop_has_block(l, succ) && succ != l->header)
            return succ;
    }
    return 0;
}

static bool header_has_exit_condition(const dcmp_loop *l) {
    if (stbds_arrlenu(l->header->successors) < 2) return false;
    for (size_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
        dcmp_basic_block *succ = l->header->successors[i];
        if (!loop_has_block(l, succ)) return true;
    }
    return false;
}

static bool latch_has_exit_condition(const dcmp_loop *l) {
    if (stbds_arrlenu(l->latch->successors) < 2) return false;
    for (size_t i = 0; i < stbds_arrlenu(l->latch->successors); i++) {
        dcmp_basic_block *succ = l->latch->successors[i];
        if (!loop_has_block(l, succ)) return true;
    }
    return false;
}

static dcmp_basic_block* find_incr_block(dcmp_decompiler* decompiler, dcmp_loop *l) {
    // fprintf(stderr, "find_incr: loop B%d latch=B%d n_blocks=%zu\n",
    //     l->header->start, l->latch->start, stbds_arrlenu(l->blocks));
    // for (size_t i = 0; i < stbds_arrlenu(l->blocks); i++) {
    //     dcmp_basic_block *b = l->blocks[i];
    //     fprintf(stderr, "  B%d preds:", b->start);
    //     for (size_t p = 0; p < stbds_arrlenu(b->predecessors); p++)
    //         fprintf(stderr, " B%d", ((dcmp_basic_block*)b->predecessors[p])->start);
    //     fprintf(stderr, "  succs:");
    //     for (size_t s = 0; s < stbds_arrlenu(b->successors); s++)
    //         fprintf(stderr, " B%d", ((dcmp_basic_block*)b->successors[s])->start);
    //     fprintf(stderr, "\n");
    //     for (int j = b->start; j < b->end; j++)
    //         fprintf(stderr, "    [%d] op=0x%02X\n", j, decompiler->func->insts.data[j] & 0x3f);
    // }

    for (size_t i = 0; i <stbds_arrlenu(l->blocks); i++) {
        dcmp_basic_block *b = l->blocks[i];
        if (b == l->header) continue;

        /* Doit avoir le header comme seul successeur dans la boucle */
        bool goes_to_header = false;
        for (size_t s = 0; s < stbds_arrlenu(b->successors); s++) {
            if (b->successors[s] == l->header) {
                 goes_to_header = true;
                 break;
            }
        }
        if (!goes_to_header) continue;

        /* Doit être petit (1-2 instructions) */
        for (int j = b->end - 2; j >= (int)b->start; j--) {
            uint32_t op = decompiler->func->insts.data[j] & 0x3f;
            if (op == OP_PUSH_LOCALREF || op == OP_PUSH_VARREF || op == OP_PUSH_GLOBALREF || op == OP_PUSH_UPVARREF || op == OP_PUSH_INDEXREF) {
                l->incr_block = b;
                l->incr_start_idx = j;
                l->incr_end_idx = b->end - 2;
                return b;
            }
            if (op == OP_ADD_LOCAL) {
                l->incr_block = b;
                l->incr_start_idx = j;
                l->incr_end_idx = j;  // single instruction
                return b;
            }
        }
    }
    return 0;
}

static const char* loop_kind_str(dcmp_loop_kind kind) {
    switch (kind) {
        case LOOP_WHILE: return "while";
        case LOOP_DO_WHILE: return "do-while";
        case LOOP_FOR: return "for";
        case LOOP_INFINITE: return "infinite";
        case LOOP_FOREACH: return "foreach";
        default: return "unknown";
    }
}

/// @brief Classify the type of a loop based on its structure
/// @param decompiler The decompiler instance
/// @param loop The loop to classify
static void dcmp_classify_loop(dcmp_decompiler* decompiler, dcmp_loop *l) {
    if (is_foreach_header(decompiler, l->header)) {
        l->kind = LOOP_FOREACH;
        l->exit = find_exit_block(l);
        return;
    }

    l->exit = find_exit_block(l);
    l->body = find_body_block(l);

    /* ── Cas spécial : latch == header (boucle d'un seul bloc) ── */
    if (l->latch == l->header) {
        /*
         * Le seul bloc contient à la fois le corps et la condition.
         * Si la première instruction est un JCMP → while
         * Si la dernière instruction est un JCMP → do-while
         *
         * En pratique dans Squirrel/Dinky : le JCMP est toujours
         * la dernière instruction → do-while.
         *
         * On vérifie quand même en cherchant si des instructions
         * de corps (CALL, STORE...) précèdent le JCMP.
         */
        bool has_body_before_jcmp = false;
        for (int i = l->header->start; i < l->header->end - 1; i++) {
            uint32_t op = decompiler->func->insts.data[i] & 0x3f;
            if (op == OP_CALL || op == OP_FCALL
                    || op == OP_STORE_VAR || op == OP_STORE_LOCAL || op == OP_STORE_ROOT || op == OP_STORE_UPVAR) {
                has_body_before_jcmp = true;
                break;
            }
        }

        l->kind = has_body_before_jcmp ? LOOP_DO_WHILE : LOOP_WHILE;

        // fprintf(stderr, "classify B%d: single-block loop → %s\n",
        //         l->header->start, loop_kind_str(l->kind));
        return;
    }

    /* ── Cas général : latch != header ── */
    bool header_exits = false;
    for (size_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
        dcmp_basic_block *s = l->header->successors[i];
        if (!loop_has_block(l, s)) { header_exits = true; break; }
    }

    bool latch_exits = false;
    for (size_t i = 0; i < stbds_arrlenu(l->latch->successors); i++) {
        dcmp_basic_block *s = l->latch->successors[i];
        if (!loop_has_block(l, s)) { latch_exits = true; break; }
    }

    if (!header_exits && !latch_exits) {
        l->kind = LOOP_INFINITE;
        return;
    }
    if (latch_exits && !header_exits) {
        l->kind = LOOP_DO_WHILE;
        return;
    }

    if (header_exits) {
        bool has_body_before_jcmp = false;
        for (uint32_t i = l->header->start; i < l->header->end - 1; i++) {
            uint32_t op = decompiler->func->insts.data[i] & 0x3f;
            if (op == OP_CALL || op == OP_FCALL
                    || op == OP_STORE_VAR || op == OP_STORE_LOCAL || op == OP_STORE_ROOT || op == OP_STORE_UPVAR) {
                has_body_before_jcmp = true;
                break;
            }
        }
        if (has_body_before_jcmp) {
            l->kind = LOOP_INFINITE;   /* ← corps + break dans le header */
            return;
        }
        dcmp_basic_block *incr = find_incr_block(decompiler, l);
        if (incr) { l->kind = LOOP_FOR; l->incr_block = incr; }
        else        l->kind = LOOP_WHILE;
    }

    // fprintf(stderr, "classify B%d: kind=%s  latch=B%d  exit=%s\n",
    //     l->header->start, loop_kind_str(l->kind),
    //     l->latch->start,
    //     l->exit ? "B" : "NULL");
    // if (l->exit) fprintf(stderr, "B%d\n", l->exit->start);
}

/// @brief Find loops in a function's control flow graph by identifying back edges and constructing natural loops from them
/// @param decompiler The decompiler instance
/// @param loop_set The set of loops to populate
static void dcmp_loops_find(dcmp_decompiler* decompiler) {
    for (uint32_t i = 0; i < stbds_arrlenu(decompiler->back_edges); i++) {
        dcmp_basic_block *tail   = decompiler->back_edges[i].tail;
        dcmp_basic_block *header = decompiler->back_edges[i].header;

        // only consider it a loop if the header dominates the tail
        if (!dcmp_dominates(decompiler, header, tail)) continue;

        dcmp_loop *l = dcmp_natural_loop(decompiler, header, tail);
        dcmp_classify_loop(decompiler, l);
        stbds_arrpush(decompiler->loops.loops, l);
    }
}

/// @brief Print the loops in a loop set
/// @param ls The loop set to print
static void dcmp_loops_print(const dcmp_loop_set *ls) {
    return;
    const char* loop_kind_names[] = { "while", "do-while", "for", "infinite", "foreach" };
    for (uint32_t i = 0; i < stbds_arrlenu(ls->loops); i++) {
        const dcmp_loop *loop = ls->loops[i];
        printf("Loop from block %u to block %u (%s)\n", loop->latch->start, loop->header->start, loop_kind_names[loop->kind]);
    }
}

bool dcmp_loop_has_block(const dcmp_loop *l, const dcmp_basic_block *b) {
    for (uint32_t i = 0; i < stbds_arrlenu(l->blocks); i++)
        if (l->blocks[i] == b) return true;
    return false;
}

dcmp_loop *dcmp_loop_containing(const dcmp_loop_set *ls, const dcmp_basic_block *b) {
    // Return the innermost loop that contains b 
    dcmp_loop *innermost = 0;
    for (uint32_t i = 0; i < stbds_arrlenu(ls->loops); i++) {
        dcmp_loop *l = ls->loops[i];
        if (!dcmp_loop_has_block(l, b)) continue;
        if (!innermost || stbds_arrlenu(l->blocks) < stbds_arrlenu(innermost->blocks))
            innermost = l;
    }
    return innermost;
}

bool dcmp_block_is_loop_header(const dcmp_loop_set *ls, const dcmp_basic_block *b) {
    for (uint32_t i = 0; i < stbds_arrlenu(ls->loops); i++)
        if (ls->loops[i]->header == b) return true;
    return false;
}

static void dcmp_emit_condition(dcmp_decompiler* decompiler, const dcmp_basic_block *header) {
    dk_expr *condition = dcmp_extract_condition(decompiler, header, false);
    dcmp_print_expr(condition);
}

static void dcmp_emit_block_inside_loop(
        dcmp_decompiler *decompiler,
        dcmp_basic_block *b,
        dcmp_basic_block *stop,
        bool *emitted,
        const dcmp_loop *active_loop) {
    while (b && b != stop && !emitted[b->start]) {
        emitted[b->start] = true;

        if (dcmp_block_is_loop_header(&decompiler->loops, b)) {
            dcmp_loop *inner = dcmp_loop_containing(&decompiler->loops, b);
            if (inner && inner->kind == LOOP_FOREACH) {
                emit_foreach(decompiler, inner, emitted);
                b = inner->exit;
                continue;
            }
            if (inner && inner->header == b) {
                if (!active_loop || inner->header != active_loop->header) {
                    dcmp_emit_loop(decompiler, b, inner, emitted);
                    b = inner->exit;
                    continue;
                }
            }
        }

        if (stbds_arrlenu(b->successors) == 2) {
            dcmp_basic_block *if_stop = active_loop ? active_loop->header : stop;
            dcmp_emit_if(decompiler, b, if_stop, emitted);
            return;
        }

        // When the active loop has absorbed the incr into the for-header and
        // this block is the incr_block (body == incr_block case), stop emitting
        // instructions just before the incr instruction so it isn't printed
        // twice and no spurious backward-jump "continue" is emitted.
        uint32_t emit_end = b->end;
        if (active_loop && active_loop->incr_absorbed
                && active_loop->incr_block
                && b->start == active_loop->incr_block->start) {
            emit_end = active_loop->incr_start_idx;
        }

        dcmp_loop *for_from_succ = 0;
        if (stbds_arrlenu(b->successors) == 1) {
            dcmp_basic_block *succ = b->successors[0];
            for (uint32_t li = 0; li < stbds_arrlenu(decompiler->loops.loops); li++) {
                dcmp_loop *cand = decompiler->loops.loops[li];
                if (!cand || cand->kind != LOOP_FOR) continue;
                if (cand->header != succ) continue;
                if (cand->pre_header == b) {
                    if (cand->init_end_idx < cand->init_start_idx) continue;
                    for_from_succ = cand;
                    break;
                }

                if (cand->pre_header) continue;

                uint32_t incr_slot = UINT32_MAX;
                if (cand->incr_start_idx <= cand->incr_end_idx) {
                    uint32_t incr_inst = decompiler->func->insts.data[cand->incr_start_idx];
                    uint32_t incr_op = incr_inst & 0x3f;
                    if (incr_op == OP_PUSH_LOCALREF) {
                        incr_slot = NG_PARAM3(incr_inst);
                    } else if (incr_op == OP_ADD_LOCAL) {
                        incr_slot = NG_PARAM2(incr_inst);
                    }
                }
                if (incr_slot == UINT32_MAX) continue;

                int pred_last = (int)b->end - 1;
                if (pred_last >= (int)b->start
                        && (decompiler->func->insts.data[pred_last] & 0x3f) == OP_JUMP) {
                    pred_last--;
                }
                if (pred_last < (int)b->start) continue;

                uint32_t pred_inst = decompiler->func->insts.data[pred_last];
                uint8_t pred_op = pred_inst & 0x3f;
                if (pred_op != OP_STORE_LOCAL && pred_op != OP_SET_LOCAL) continue;

                uint32_t pred_slot = (pred_op == OP_SET_LOCAL)
                        ? NG_PARAM2(pred_inst)
                        : NG_PARAM3(pred_inst);
                if (pred_slot != incr_slot) continue;

                uint32_t pred_const_idx = UINT32_MAX;
                if (pred_op == OP_STORE_LOCAL && pred_last - 1 >= (int)b->start) {
                    uint32_t prev_inst = decompiler->func->insts.data[pred_last - 1];
                    if ((prev_inst & 0x3f) == OP_PUSH_CONST) {
                        pred_const_idx = NG_PARAM3(prev_inst);
                    }
                }

                int init_start = (int)b->start;
                for (int j = pred_last - 1; j >= (int)b->start; j--) {
                    uint32_t op = decompiler->func->insts.data[j] & 0x3f;
                    if (op == OP_STORE_LOCAL || op == OP_SET_LOCAL
                            || op == OP_NULL_LOCAL
                            || op == OP_STORE_VAR || op == OP_STORE_ROOT
                            || op == OP_STORE_UPVAR || op == OP_STORE_INDEXED) {
                        init_start = j + 1;
                        break;
                    }
                }

                cand->pre_header = b;
                cand->init_start_idx = init_start;
                cand->init_end_idx = pred_last;
                cand->init_slot = pred_slot;
                cand->init_store_op = pred_op;
                cand->init_const_idx = (pred_op == OP_SET_LOCAL)
                        ? NG_PARAM3(pred_inst)
                        : pred_const_idx;
                for_from_succ = cand;
                break;
            }
        }

        if (for_from_succ) {
            if (for_from_succ->init_start_idx > (int)b->start) {
                int before_end = for_from_succ->init_start_idx;
                if (before_end > (int)emit_end) before_end = (int)emit_end;
                if (before_end > (int)b->start)
                    emit_instrs_sc(decompiler, b->start, (uint32_t)before_end);
            }
            if (for_from_succ->init_end_idx + 1 < (int)emit_end) {
                emit_instrs_sc(decompiler, (uint32_t)(for_from_succ->init_end_idx + 1), emit_end);
            }
        } else {
            emit_instrs_sc(decompiler, b->start, emit_end);
        }

        if (dcmp_block_terminal_jump_is_backward(decompiler, b)) {
            // If the active loop absorbed the increment into the for-header and
            // this block IS the incr_block (i.e. body == incr_block), the
            // backward-jump was already counted in the header — suppress the
            // spurious `continue` and stop traversal.
            if (active_loop && active_loop->incr_absorbed
                    && active_loop->incr_block
                    && b->start == active_loop->incr_block->start) {
                break;
            }
            dcmp_emit_line(decompiler, "continue");
            break;
        }

        if (stbds_arrlenu(b->successors) == 1) {
            dcmp_basic_block *next = b->successors[0];
            if (active_loop && next == active_loop->header) {
                break;
            }
            b = next;
        } else {
            break;
        }
    }
}

static void dcmp_emit_loop(dcmp_decompiler *decompiler, dcmp_basic_block *b, dcmp_loop *l, bool* emitted) {
    switch (l->kind) {

        case LOOP_WHILE:
            dcmp_emit_indent(decompiler);
            printf("while (");
            dcmp_emit_condition(decompiler, l->header);
            printf(") {\n");
            decompiler->indent++;
            dcmp_emit_block(decompiler, l->body, l->header, emitted);
            decompiler->indent--;
            dcmp_emit_indent(decompiler);
            printf("}\n");
            break;

        case LOOP_DO_WHILE: {
            dcmp_emit_indent(decompiler);
            printf("do {\n");
            emitted[l->header->start] = true;
            decompiler->indent++;

            if (l->latch == l->header) {
                uint32_t last_op = decompiler->func->insts.data[l->header->end - 1] & 0x3f;
                dcmp_basic_block *body_start = l->body;
                if (!body_start || body_start == l->header) {
                    for (size_t bi = 0; bi < stbds_arrlenu(l->blocks); bi++) {
                        dcmp_basic_block *cand = l->blocks[bi];
                        if (cand && cand != l->header) {
                            body_start = cand;
                            break;
                        }
                    }
                }
                if (body_start && body_start != l->header && !emitted[body_start->start]) {
                    dcmp_emit_block(decompiler, body_start, l->header, emitted);
                }
                emit_instrs_sc(decompiler, l->header->start, l->header->end - 1);
                decompiler->indent--;
                dcmp_emit_indent(decompiler);
                if (last_op == OP_JUMP) {
                    /* Boucle infinie Dinky : pas de clause while */
                    printf("}\n");
                } else {
                    dk_expr *cond = decompiler->stack.size > 0
                        ? dcmp_stack_pop(&decompiler->stack)
                        : expr_bool(decompiler, true);
                    cond = dcmp_simplify_condition(decompiler, cond);
                    printf("} while (");
                    dcmp_print_expr(cond);
                    printf(")\n");
                }
            } else {
                dcmp_emit_block(decompiler, l->header, l->latch, emitted);

                emit_instrs_sc(decompiler, l->header->start, l->header->end - 1);

                dk_expr *cond = decompiler->stack.size > 0
                    ? dcmp_stack_pop(&decompiler->stack)
                    : expr_bool(decompiler, true);
                cond        = dcmp_simplify_condition(decompiler, cond);
                emitted[l->latch->start] = true;
                
                decompiler->indent--;
                dcmp_emit_indent(decompiler);
                printf("} while (");
                dcmp_print_expr(cond);
                printf(");\n");
            }

            if (l->exit && !emitted[l->exit->start])
                dcmp_emit_block(decompiler, l->exit, 0, emitted);
            break;
        }
        case LOOP_FOR: {
            // ── Init ───────────────────────────────────────────────────────────
            // If the pre_header was pre-marked (its STORE_LOCAL is the iterator
            // initialisation), extract the expression and emit it in the for header.
            dk_expr *init_expr = NULL;
            if (l->pre_header && l->init_end_idx > l->init_start_idx) {
                int base = decompiler->stack.size;
                emit_instrs_sc(decompiler, l->init_start_idx, l->init_end_idx);
                if (decompiler->stack.size == base + 1) {
                    init_expr = dcmp_stack_pop(&decompiler->stack);
                } else {
                    decompiler->stack.size = base;  // restore on failure
                }
            }

            dcmp_emit_indent(decompiler);

            if ((init_expr || l->init_store_op == OP_SET_LOCAL || l->init_const_idx != UINT32_MAX)
                    && l->init_slot != UINT32_MAX) {
                ng_string_t slot_name = dcmp_local_slot_name(decompiler, l->init_slot);
                bool needs_decl = dcmp_local_needs_decl(decompiler, l->init_slot);
                printf("for (%s%.*s = ", needs_decl ? "local " : "",
                       (int)slot_name.size, slot_name.data);
                if (init_expr) {
                    dcmp_print_expr(init_expr);
                } else if (l->init_const_idx < decompiler->func->consts.count) {
                    dcmp_print_literal(decompiler->func->consts.data[l->init_const_idx]);
                } else {
                    printf("0");
                }
            } else {
                printf("for (");
            }
            printf("; ");

            // ── Condition ──────────────────────────────────────────────────────
            dk_expr *cond = dcmp_extract_condition(decompiler, l->header, false);
            cond = dcmp_simplify_condition(decompiler, cond);
            dcmp_print_expr(cond);
            emitted[l->header->start] = true;

            // ── Increment ──────────────────────────────────────────────────────
            // Detect the common PUSH_LOCALREF/VARREF/GLOBALREF + DEC_REF/INC_REF
            // pattern and emit  `varname--` / `varname++` directly.
            bool incr_in_header = false;
            if (l->incr_block && l->incr_start_idx <= l->incr_end_idx) {
                uint32_t inst0 = decompiler->func->insts.data[l->incr_start_idx];
                uint32_t op0   = inst0 & 0x3f;
                if ((op0 == OP_PUSH_LOCALREF
                        || op0 == OP_PUSH_VARREF
                        || op0 == OP_PUSH_GLOBALREF)
                        && l->incr_start_idx + 1 <= l->incr_end_idx) {
                    uint32_t op1 = decompiler->func->insts.data[l->incr_start_idx + 1] & 0x3f;
                    if (op1 == OP_DEC_REF || op1 == OP_INC_REF) {
                        int base = decompiler->stack.size;
                        dcmp_emit_one(decompiler, inst0); // pushes ref expr
                        if (decompiler->stack.size == base + 1) {
                            dk_expr *ref = dcmp_stack_pop(&decompiler->stack);
                            printf("; ");
                            dcmp_print_expr(ref);
                            printf("%s", (op1 == OP_DEC_REF) ? "--" : "++");
                            incr_in_header = true;
                        } else {
                            decompiler->stack.size = base;
                        }
                    } else if (op1 == OP_MATH_REF) {
                        int base = decompiler->stack.size;
                        dcmp_emit_one(decompiler, inst0); // pushes ref expr
                        dcmp_emit_one(decompiler, decompiler->func->insts.data[l->incr_start_idx + 1]);
                        if (decompiler->stack.size == base + 1) {
                            dk_expr *incr_expr = dcmp_stack_pop(&decompiler->stack);
                            printf("; ");
                            dcmp_print_expr(incr_expr);
                            incr_in_header = true;
                        } else {
                            decompiler->stack.size = base;
                        }
                    }
                }
                // Handle ADD_LOCAL pattern: emit  varname += N
                if (!incr_in_header && op0 == OP_ADD_LOCAL) {
                    uint32_t slot = NG_PARAM2(inst0);
                    ng_value_t v  = decompiler->func->consts.data[NG_PARAM3(inst0)];
                    ng_string_t slot_name = dcmp_local_slot_name(decompiler, slot);
                    printf("; %.*s += %d", (int)slot_name.size, slot_name.data, ng_int(v));
                    incr_in_header = true;
                }
                // Fallback: try existing pure-selector path
                if (!incr_in_header) {
                    dcmp_basic_block incr_expr_block = {
                        .start = l->incr_start_idx,
                        .end   = l->incr_end_idx + 1,
                    };
                    dk_expr *incr_expr = 0;
                    if (dcmp_block_is_pure_selector_expr(decompiler, &incr_expr_block)
                            && dcmp_extract_block_expr(decompiler, &incr_expr_block, &incr_expr)
                            && incr_expr) {
                        printf("; ");
                        dcmp_print_expr(incr_expr);
                        incr_in_header = true;
                    }
                }
            }
            if (!incr_in_header) {
                printf(";");
            }
            printf(") {\n");

            decompiler->indent++;

            // Record whether incr was absorbed into the header.
            l->incr_absorbed = incr_in_header;

            // When the incr is already in the header, pre-mark its block so the
            // body traversal doesn't re-emit it (which would produce a spurious
            // `idx--` statement and/or a `continue`).
            if (incr_in_header && l->incr_block) {
                if (!l->body || l->body->start != l->incr_block->start)
                    emitted[l->incr_block->start] = true;
            }

            // Emit the full loop region through CFG traversal.
            dcmp_basic_block *loop_entry = l->body ? l->body : (incr_in_header ? 0 : l->incr_block);
            if (loop_entry) {
                dcmp_emit_block_inside_loop(decompiler, loop_entry, l->header, emitted, l);
            }
            if (l->incr_block) {
                emitted[l->incr_block->start] = true;
            }

            decompiler->indent--;
            dcmp_emit_indent(decompiler);
            printf("}\n");

            if (l->exit && !emitted[l->exit->start]) {
                dcmp_emit_block(decompiler, l->exit, 0, emitted);
            }
            break;
        }
        case LOOP_FOREACH:
            break; // TODO
        case LOOP_INFINITE:
            dcmp_emit_indent(decompiler);
            printf("do {\n");
            decompiler->indent++;

            /*
            * Vérifier si le header contient lui-même le break
            * (successeur direct vers l'exit).
            */
            bool header_has_break = false;
            for (size_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
                dcmp_basic_block *s = l->header->successors[i];
                if (s == l->exit) { header_has_break = true; break; }
            }

            if (header_has_break) {
                /* Réutiliser l'extracteur standard pour les headers mixtes. */
                dk_expr *cond = dcmp_extract_condition(decompiler, l->header, false);
                cond = dcmp_simplify_condition(decompiler, cond);

                dcmp_emit_indent(decompiler);
                printf("if (");
                dcmp_print_expr(cond);
                printf(") {\n");
                decompiler->indent++;

               /*
                * ★ FIX : le bloc exit peut contenir du corps avant de sortir.
                * Ex : print("break at...") avant le break réel.
                *
                * Chercher le vrai exit = successeur de l->exit hors boucle.
                */
                dcmp_basic_block *break_body  = l->exit;   /* bloc vers lequel le JCMP saute */
                dcmp_basic_block *real_exit   = 0;

                if (break_body) {
                    /* Si break_body a un successeur hors boucle → vrai exit */
                    for (size_t i = 0; i < stbds_arrlen(break_body->successors); i++) {
                        dcmp_basic_block *s = break_body->successors[i];
                        if (!loop_has_block(l, s)) {
                            real_exit = s;
                            break;
                        }
                    }
                }

                if (break_body && real_exit) {
                    /*
                    * break_body contient des instructions avant de sortir —
                    * les émettre dans le if, puis émettre break.
                    */
                    dcmp_emit_block(decompiler, break_body, real_exit, emitted);
                    dcmp_emit_indent(decompiler);
                    printf("break;\n");

                    /* Mettre à jour l->exit pour la continuation après la boucle */
                    l->exit = real_exit;

                } else if (break_body && !real_exit) {
                    /*
                    * break_body n'a pas de successeur hors boucle —
                    * c'est un RETURN ou THROW : émettre son contenu.
                    */
                    dcmp_emit_block(decompiler, break_body, 0, emitted);
                    /* Pas de break — le return/throw suffit */

                } else {
                    /* Pas de break_body — break direct */
                    dcmp_emit_indent(decompiler);
                    printf("break;\n");
                }

                decompiler->indent--;
                dcmp_emit_indent(decompiler);
                printf("}\n");

                /*
                * Émettre le reste du corps (blocs entre header et latch)
                * si le latch n'est pas le seul autre bloc.
                */
                if (l->latch != l->header) {
                    dcmp_basic_block *after_header = 0;
                    for (size_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
                        dcmp_basic_block *s = l->header->successors[i];
                        if (s != l->exit && loop_has_block(l, s)) {
                            after_header = s; break;
                        }
                    }
                    if (after_header)
                        dcmp_emit_block(decompiler, after_header, l->header, emitted);
                }

            } else {
                /* Cas général — break dans un bloc intermédiaire */
                if (!l->exit) {
                    /*
                     * Le header est déjà marqué emitted par dcmp_emit_block()
                     * avant l'appel à dcmp_emit_loop(). Pour les boucles infinies
                     * sans exit, on doit quand même le parcourir structurellement.
                     */
                    emitted[l->header->start] = false;
                    dcmp_emit_block_inside_loop(decompiler, l->header, 0, emitted, l);
                } else {
                    dcmp_emit_block(decompiler, l->header, l->exit, emitted);
                }
            }

            decompiler->indent--;
            dcmp_emit_indent(decompiler);
            printf("}\n");

            if (l->exit && !emitted[l->exit->start])
                dcmp_emit_block(decompiler, l->exit, 0, emitted);
            break;
    }
}

static void dcmp_set_value(dk_const_expr* expr, ng_value_t value) {
    switch(value.type) {
        case NGNull:
             expr->type = DK_CONST_NULL;
             break;
        case NGInteger:
            expr->type = DK_CONST_INT;
            expr->int_value = value.value.integer;
            break;
        case NGFloat:
            expr->type = DK_CONST_FLOAT;
            expr->float_value = value.value.fvalue;
            break;
        case NGString:
            expr->type = DK_CONST_STRING;
            expr->string = *value.value.string;
            break;
        default: NG_ASSERT(0 && "Unsupported constant type");
    }
}

static void dcmp_print_integer_literal(int32_t value) {
    if (value > 1000 || value < -1000) {
        printf("0x%X", (uint32_t)value);
    } else {
        printf("%d", value);
    }
}

static bool dcmp_extract_value_return_expr(dcmp_decompiler *decompiler, const dcmp_basic_block *b, dk_expr **out_expr) {
    if (!b || b->end <= b->start) {
        return false;
    }

    uint32_t ret_idx = b->end;
    for (uint32_t i = b->end; i > b->start; i--) {
        uint32_t inst = decompiler->func->insts.data[i - 1];
        if ((inst & 0x3f) != OP_RETURN) {
            return false;
        }
        if (NG_PARAM3(inst) != 0) {
            ret_idx = i - 1;
            break;
        }
    }
    if (ret_idx == b->end) {
        return false;
    }

    dcmp_basic_block body = *b;
    body.end = ret_idx;
    return dcmp_block_is_pure_selector_expr(decompiler, &body)
        && dcmp_extract_block_expr(decompiler, &body, out_expr);
}

static dk_expr* dcmp_extract_cfg_expr(dcmp_decompiler *decompiler, dcmp_basic_block *entry) {
    if (!entry) {
        return 0;
    }

    if (entry->end == entry->start + 1
            && (decompiler->func->insts.data[entry->start] & 0x3f) == OP_JUMP
            && stbds_arrlenu(entry->successors) == 1) {
        return dcmp_extract_cfg_expr(decompiler, entry->successors[0]);
    }

    int base = decompiler->stack.size;
    dk_expr *expr = 0;

    if (dcmp_extract_value_return_expr(decompiler, entry, &expr)) {
        decompiler->stack.size = base;
        return expr;
    }

    if (dcmp_block_is_pure_selector_expr(decompiler, entry)
            && dcmp_extract_block_expr(decompiler, entry, &expr)) {
        decompiler->stack.size = base;
        return expr;
    }

    if (!dcmp_is_if_header(entry, &decompiler->func->insts)) {
        decompiler->stack.size = base;
        return 0;
    }

    dcmp_basic_block header_expr = *entry;
    header_expr.end--;
    if (!dcmp_block_is_pure_selector_expr(decompiler, &header_expr)) {
        decompiler->stack.size = base;
        return 0;
    }

    dcmp_if_shape shape = dcmp_classify_if(decompiler, entry);
    dk_expr *cond = dcmp_extract_condition(decompiler, entry, shape.negate);
    if (!cond) {
        decompiler->stack.size = base;
        return 0;
    }
    cond = dcmp_simplify_condition(decompiler, cond);

    if (shape.kind == IF_THEN && shape.then_block && shape.merge) {
        dk_expr *then_expr = dcmp_extract_cfg_expr(decompiler, shape.then_block);
        dk_expr *else_expr = dcmp_extract_cfg_expr(decompiler, shape.merge);
        decompiler->stack.size = base;
        return (then_expr && else_expr) ? dcmp_expr_ternary(decompiler, cond, then_expr, else_expr) : 0;
    }
    if (shape.kind == IF_THEN_ELSE
            && shape.then_block
            && shape.else_block
            && shape.merge
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge
            && stbds_arrlenu(shape.else_block->successors) == 1
            && shape.else_block->successors[0] == shape.merge) {
        dk_expr *then_expr = dcmp_extract_cfg_expr(decompiler, shape.then_block);
        dk_expr *else_expr = dcmp_extract_cfg_expr(decompiler, shape.else_block);
        decompiler->stack.size = base;
        return (then_expr && else_expr) ? dcmp_expr_ternary(decompiler, cond, then_expr, else_expr) : 0;
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && dcmp_is_value_return_block(decompiler, shape.merge)
            && shape.then_block
            && shape.else_block
            && stbds_arrlenu(shape.then_block->successors) <= 1
            && stbds_arrlenu(shape.else_block->successors) <= 1
            && dcmp_block_is_pure_selector_expr(decompiler, shape.then_block)
            && dcmp_block_is_pure_selector_expr(decompiler, shape.else_block)) {
        dk_expr *then_expr = 0;
        dk_expr *else_expr = 0;
        decompiler->stack.size = base;
        if (dcmp_extract_block_expr(decompiler, shape.then_block, &then_expr)
                && dcmp_extract_block_expr(decompiler, shape.else_block, &else_expr)) {
            decompiler->stack.size = base;
            return dcmp_expr_ternary(decompiler, cond, then_expr, else_expr);
        }
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && dcmp_is_value_return_block(decompiler, shape.merge)
            && shape.then_block
            && shape.else_block
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge
            && dcmp_is_if_header(shape.else_block, &decompiler->func->insts)) {
        dcmp_if_shape inner = dcmp_classify_if(decompiler, shape.else_block);
        if (inner.merge == shape.merge) {
            dk_expr *then_expr = 0;
            dk_expr *else_expr = 0;
            decompiler->stack.size = base;
            if (dcmp_extract_selector_arm_expr(decompiler, shape.then_block, shape.merge, &then_expr)) {
                else_expr = dcmp_extract_cfg_expr(decompiler, shape.else_block);
            }
            decompiler->stack.size = base;
            if (then_expr && else_expr) {
                return dcmp_expr_ternary(decompiler, cond, then_expr, else_expr);
            }
        }
    }

    decompiler->stack.size = base;
    return 0;
}

static dk_expr* dcmp_extract_lambda_expr(dcmp_decompiler *decompiler) {
    if (stbds_arrlenu(decompiler->blocks) == 0) {
        return 0;
    }

    return dcmp_extract_cfg_expr(decompiler, &decompiler->blocks[0]);
}

static dink_func_t* dcmp_find_func_by_guid(dcmp_decompiler *decompiler, ng_string_t guid) {
    if (!decompiler || !decompiler->dink) {
        return 0;
    }

    for (uint32_t i = 1; i < decompiler->dink->funcs.count; i++) {
        dink_func_t *func = &decompiler->dink->funcs.data[i];
        if (str_cequals(guid, func->uid)) {
            return func;
        }
    }

    return 0;
}

static void dcmp_print_inline_func_params(dcmp_decompiler *decompiler, const dink_func_t *func) {
    fprintf(stdout, "@(");
    for (uint32_t narg = 0; narg < func->param_count; narg++) {
        ng_string_t arg_name = dcmp_local_slot_name(decompiler, narg + 1);
        fprintf(stdout, "%.*s", (int)arg_name.size, arg_name.data);

        uint32_t def_count = func->param_defaults.count;
        if (def_count > func->param_count) {
            def_count = func->param_count;
        }
        if (def_count > 0) {
            uint32_t first_default_param = func->param_count - def_count;
            if (narg >= first_default_param) {
                uint32_t def_index = narg - first_default_param;
                uint32_t def_const_index = func->param_defaults.data[def_index];
                fprintf(stdout, " = ");
                if (def_const_index == 0xFFFFFFFF || def_const_index >= func->consts.count) {
                    fprintf(stdout, "null");
                } else {
                    dcmp_print_literal(func->consts.data[def_const_index]);
                }
            }
        }

        if (narg + 1 < func->param_count) {
            fprintf(stdout, ", ");
        }
    }
    fprintf(stdout, ")");
}

static char *dcmp_capture_inline_func_body(dcmp_decompiler *nested, arena_t *arena) {
    if (stbds_arrlenu(nested->blocks) == 0) {
        return 0;
    }

    fflush(stdout);
    int saved_stdout = dup(fileno(stdout));
    if (saved_stdout < 0) {
        return 0;
    }

    FILE *capture = tmpfile();
    if (!capture) {
        close(saved_stdout);
        return 0;
    }

    if (dup2(fileno(capture), fileno(stdout)) < 0) {
        fclose(capture);
        close(saved_stdout);
        return 0;
    }

    bool *emitted = ARENA_ALLOC_ARRAY(arena, bool, nested->func->insts.count);
    memset(emitted, 0, sizeof(bool) * nested->func->insts.count);

    dcmp_decompiler *prev = dcmp_active_decompiler;
    dcmp_active_decompiler = nested;
    dcmp_emit_block(nested, &nested->blocks[0], 0, emitted);
    dcmp_active_decompiler = prev;

    fflush(stdout);
    dup2(saved_stdout, fileno(stdout));
    close(saved_stdout);

    if (fseek(capture, 0, SEEK_END) != 0) {
        fclose(capture);
        return 0;
    }

    long size = ftell(capture);
    if (size < 0) {
        fclose(capture);
        return 0;
    }
    rewind(capture);

    char *buffer = malloc((size_t)size + 1);
    if (!buffer) {
        fclose(capture);
        return 0;
    }

    size_t read_size = fread(buffer, 1, (size_t)size, capture);
    buffer[read_size] = 0;
    fclose(capture);
    return buffer;
}

static char *dcmp_extract_single_return_body_expr(const char *body) {
    if (!body) {
        return 0;
    }

    const char *start = body;
    while (*start == ' ' || *start == '\t' || *start == '\n' || *start == '\r') {
        start++;
    }

    const char *end = start + strlen(start);
    while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n' || end[-1] == '\r')) {
        end--;
    }

    if ((size_t)(end - start) < 7 || strncmp(start, "return ", 7) != 0) {
        return 0;
    }

    for (const char *cursor = start; cursor < end; cursor++) {
        if (*cursor == '\n' || *cursor == '\r') {
            return 0;
        }
    }

    start += 7;
    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
        end--;
    }

    size_t expr_size = (size_t)(end - start);
    char *expr = malloc(expr_size + 1);
    if (!expr) {
        return 0;
    }
    memcpy(expr, start, expr_size);
    expr[expr_size] = 0;
    return expr;
}

static void dcmp_print_inline_func_expr(dcmp_decompiler *decompiler, ng_string_t guid) {
    dink_func_t *func = dcmp_find_func_by_guid(decompiler, guid);
    if (!func) {
        fprintf(stdout, "%.*s", guid.size, guid.data);
        return;
    }

    arena_t* arena = arena_init(MB(4));
    dcmp_decompiler* nested = dcmp_init(arena, decompiler->dink, func);
    nested->indent = decompiler->indent + 1;
    nested->parent = decompiler;

    dcmp_find_leaders(nested);
    dcmp_build_blocks(nested);
    dcmp_connect_blocks(nested);
    dcmp_compute_dominators(nested);
    dcmp_compute_dominance_frontier(nested);

    int po_counter = 0;
    cfg_compute_ipostdom(nested, &po_counter);

    dcmp_find_back_edges(nested);
    dcmp_loops_find(nested);
    stbds_arrfree(nested->back_edges);

    dk_expr *lambda_expr = dcmp_extract_lambda_expr(nested);
    if (lambda_expr) {
        dcmp_print_inline_func_params(nested, func);
        fprintf(stdout, " ");

        dcmp_decompiler *prev = dcmp_active_decompiler;
        dcmp_active_decompiler = nested;
        dcmp_print_expr(lambda_expr);
        dcmp_active_decompiler = prev;

        arena_reset(arena);
        return;
    }

    char *captured_body = dcmp_capture_inline_func_body(nested, arena);
    char *single_return_expr = dcmp_extract_single_return_body_expr(captured_body);
    if (single_return_expr) {
        dcmp_print_inline_func_params(nested, func);
        fprintf(stdout, " %s", single_return_expr);
        free(single_return_expr);
        free(captured_body);
        arena_reset(arena);
        return;
    }

    dcmp_print_inline_func_params(nested, func);
    fprintf(stdout, " {\n");
    if (captured_body) {
        fputs(captured_body, stdout);
        free(captured_body);
    } else {
        bool *emitted = ARENA_ALLOC_ARRAY(arena, bool, func->insts.count);
        memset(emitted, 0, sizeof(bool) * func->insts.count);
        dcmp_decompiler *prev = dcmp_active_decompiler;
        dcmp_active_decompiler = nested;
        dcmp_emit_block(nested, &nested->blocks[0], 0, emitted);
        dcmp_active_decompiler = prev;
    }

    for (uint16_t i = 0; i < decompiler->indent; i++) {
        fprintf(stdout, "    ");
    }
    fprintf(stdout, "}");
    free(single_return_expr);
    arena_reset(arena);
}

static void dcmp_print_expr(const dk_expr* expr) {
    if (!expr) {
        fprintf(stdout, "null");
        return;
    }

    switch(expr->type) {
        case DK_EXPR_CONST:
            if (!expr->const_expr) {
                fprintf(stdout, "null");
                break;
            }
            switch(expr->const_expr->type) {
                case DK_CONST_NULL:
                     printf("null");
                     break;
                case DK_CONST_INT:
                    dcmp_print_integer_literal(expr->const_expr->int_value);
                    break;
                case DK_CONST_FLOAT:
                    printf("%g", expr->const_expr->float_value);
                    break;
                case DK_CONST_STRING:
                    dcmp_print_escaped_string(expr->const_expr->string);
                    break;
                default: NG_ASSERT(0 && "Unsupported constant type");
            }
            break;
        case DK_EXPR_SYMBOL:
            if (!expr->symbol) {
                fprintf(stdout, "null");
                break;
            }
            printf("%.*s", (int)expr->symbol->name.size, expr->symbol->name.data);
            break;
        case DK_EXPR_ARRAY:
            if (!expr->array) {
                fprintf(stdout, "[]");
                break;
            }
            fprintf(stdout, "[");
            for (uint32_t i = 0; i < expr->array->element_count; i++) {
                dcmp_print_expr(expr->array->elements[i]);
                if(i < expr->array->element_count-1) {
                    fprintf(stdout, ", ");
                }
            }
            fprintf(stdout, "]");
            break;
        case DK_EXPR_TABLE:
            if (!expr->table) {
                fprintf(stdout, "{}");
                break;
            }
            fprintf(stdout, "{");
            for (uint32_t i = 0; i < expr->table->element_count; i++) {
                ng_string_t key = expr->table->keys[i];
                fprintf(stdout, "%.*s: ", (int)key.size, key.data);
                dcmp_print_expr(expr->table->values[i]);
                if(i < expr->table->element_count-1) {
                    fprintf(stdout, ", ");
                }
            }
            fprintf(stdout, "}");
            break;
        case DK_EXPR_MATH: {
            if (!expr->math_expr) {
                fprintf(stdout, "null");
                break;
            }
            dk_math_op op = expr->math_expr->op;
            static const char* op_names[] = { "+", "-", "~", "*", "*=", "%=", "&=", "|=", "^=", "/", "/=", "%", "!", "&&", "&", "||", "|", "==", "!=", ".", "<<", ">>", "<", "<=", ">", ">=", "^", "in", "++", "--", "+=", "-=", "*=", "/="};
            // TODO: handle operator precedence and associativity properly, here we just parenthesize everything for simplicity
            if(op == DK_MATH_DOT) {
                dcmp_print_expr(expr->math_expr->left);
                if(expr->math_expr->right->type == DK_EXPR_CONST) {
                    dk_const_expr *c = expr->math_expr->right->const_expr;
                    if (c->type == DK_CONST_STRING) {
                        if (!dcmp_string_has_space(c->string)) {
                            printf(".%.*s", (int)c->string.size, c->string.data);
                        } else {
                            printf("[");
                            dcmp_print_expr(expr->math_expr->right);
                            printf("]");
                        }
                    } else {
                        printf("[");
                        dcmp_print_expr(expr->math_expr->right);
                        printf("]");
                    }
                } else if(expr->math_expr->right->type == DK_EXPR_SYMBOL) {
                    ng_string_t s = expr->math_expr->right->symbol->name;
                    bool as_dot = !dcmp_string_has_space(s)
                        && !dcmp_symbol_is_local_name(dcmp_active_decompiler, s);
                    if (as_dot) {
                        printf(".%.*s", (int)s.size, s.data);
                    } else {
                        printf("[%.*s]", (int)s.size, s.data);
                    }
                } else {
                    printf("[");
                    dcmp_print_expr(expr->math_expr->right);
                    printf("]");
                }
            } else if(op == DK_MATH_NOT) {
                printf("!");
                dcmp_print_expr(expr->math_expr->left);
            } else if(op == DK_MATH_UMINUS) {
                printf("-");
                dcmp_print_expr(expr->math_expr->left);
            } else {
                dcmp_print_expr(expr->math_expr->left);
                printf(" %s ", op_names[op]); // This is a simplification, real code would need to map opcodes to operators
                dcmp_print_expr(expr->math_expr->right);
            }
            break;
        }
        case DK_EXPR_FUNC_CALL:
            dcmp_print_expr(expr->func_call->target);
            printf("(");
            for (uint32_t i = 0; i < expr->func_call->arg_count; i++) {
                if (i != 0) printf(", ");
                dcmp_print_expr(expr->func_call->args[i]);
            }
            printf(")");
            break;
        case DK_EXPR_FUNC_DEF:
            if (dcmp_active_decompiler) {
                dcmp_print_inline_func_expr(dcmp_active_decompiler, expr->func_def_expr->guid);
            } else {
                fprintf(stdout, "%.*s", expr->func_def_expr->guid.size, expr->func_def_expr->guid.data);
            }
            break;
        case DK_EXPR_TERNARY:
            printf("(");
            dcmp_print_expr(expr->ternary_expr->condition);
            printf(" ? ");
            dcmp_print_expr(expr->ternary_expr->then_branch);
            printf(" : ");
            dcmp_print_expr(expr->ternary_expr->else_branch);
            printf(")");
            break;
        default: NG_ASSERT(0 && "Unsupported expression type");
    }
}

static dk_math_op dcmp_to_math_op(int opcode) {
    // TODO:  &=, |=
    switch(opcode) {
        case 0x25: return DK_MATH_MODEQUALS;
        case '&': return DK_MATH_ANDEQUALS;
        case 0x2b: return DK_MATH_PLUSEQ;
        case 0x2d: return DK_MATH_MINUSEQ;
        case '*': return DK_MATH_MULEQ;
        case '/': return DK_MATH_DIVEQ;
        case 0x38: return DK_MATH_ADD;
        case 0x39: return DK_MATH_SUB;
        case 0x3A: return DK_MATH_MUL;
        case 0x3B: return DK_MATH_DIV;
        case 0x3C: return DK_MATH_LSHIFT;
        case 0x3D: return DK_MATH_RSHIFT;
        case 0x3E: return DK_MATH_MOD;
        case 0x3F: return DK_MATH_EQUALS;
        case 0x40: return DK_MATH_NOT_EQUALS;
        case 0x41: return DK_MATH_LESS;
        case 0x42: return DK_MATH_GREATER;
        case 0x43: return DK_MATH_LESSEQUALS;
        case 0x44: return DK_MATH_GREATEREQUALS;
        case 0x45: return DK_MATH_AND;
        case 0x46: return DK_MATH_OR;
        case 0x47: return DK_MATH_IN;
        case '|': return DK_MATH_OREQUALS;
        default: NG_ASSERT(0 && "Unsupported opcode");
             return 0;
    }
}

static bool dcmp_is_conditional_jump(uint32_t op) {
    return op == OP_JUMP_FALSE || op == OP_JUMP_TRUE;
}

static bool dcmp_is_if_header(const dcmp_basic_block*b, const dink_insts_t *instrs) {
    if (stbds_arrlenu(b->successors) != 2) return false;

    // last instruction has to be a conditional jump
    uint32_t last = instrs->data[b->end - 1];
    return dcmp_is_conditional_jump(last& 0x3f);
}

static bool is_foreach_header(dcmp_decompiler *decompiler, const dcmp_basic_block*b) {
    /*
     * Un header foreach se termine par OP_ITERATE
     * (deux successeurs : corps et sortie).
     */
    if ( stbds_arrlenu(b->successors) != 2) return false;
    uint32_t last = decompiler->func->insts.data[b->end - 1] & 0x3f;
    return last == OP_ITERATE || last == OP_ITERATEKV;
}

static dcmp_basic_block *dcmp_find_merge(dcmp_basic_block *header) {
    dcmp_basic_block *merge = header->ipostdom;

    // fprintf(stderr, "emit_if B%d: merge=B%d  then=B%d  else=B%d\n",
    //     header->start,
    //     merge ? merge->start : -1,
    //     then_b ? then_b->start : -1,
    //     else_b ? else_b->start : -1);

    return merge;
}

static bool dcmp_reaches_block_without(
        const dcmp_basic_block *from,
        const dcmp_basic_block *target,
        const dcmp_basic_block *avoid,
        int max_nodes) {
    if (!from || !target) {
        return false;
    }
    if (from == target) {
        return true;
    }

    const int CAP = 256;
    const dcmp_basic_block *queue[256];
    int head = 0;
    int tail = 0;
    queue[tail++] = from;

    while (head < tail && head < max_nodes) {
        const dcmp_basic_block *cur = queue[head++];
        for (size_t i = 0; i < stbds_arrlenu(cur->successors); i++) {
            const dcmp_basic_block *succ = cur->successors[i];
            if (!succ || succ == avoid) {
                continue;
            }
            if (succ == target) {
                return true;
            }
            bool seen = false;
            for (int q = 0; q < tail; q++) {
                if (queue[q] == succ) {
                    seen = true;
                    break;
                }
            }
            if (!seen && tail < CAP) {
                queue[tail++] = succ;
            }
        }
    }

    return false;
}

static dcmp_basic_block *dcmp_find_common_reachable_join(
        dcmp_basic_block *a,
        dcmp_basic_block *b,
        dcmp_basic_block *avoid,
        int max_nodes) {
    if (!a || !b) {
        return 0;
    }

    const int CAP = 256;
    dcmp_basic_block *queue[256];
    int head = 0;
    int tail = 0;
    queue[tail++] = a;

    while (head < tail && head < max_nodes) {
        dcmp_basic_block *cur = queue[head++];
        if (cur && cur != a && cur != b && cur != avoid) {
            if (dcmp_reaches_block_without(b, cur, avoid, max_nodes)) {
                return cur;
            }
        }
        if (!cur) {
            continue;
        }
        for (size_t i = 0; i < stbds_arrlenu(cur->successors); i++) {
            dcmp_basic_block *succ = cur->successors[i];
            if (!succ || succ == avoid) {
                continue;
            }
            bool seen = false;
            for (int q = 0; q < tail; q++) {
                if (queue[q] == succ) {
                    seen = true;
                    break;
                }
            }
            if (!seen && tail < CAP) {
                queue[tail++] = succ;
            }
        }
    }

    return 0;
}

static bool dcmp_block_terminal_jump_is_backward(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *b) {
    if (!decompiler || !b || b->end <= b->start) {
        return false;
    }
    uint32_t inst = decompiler->func->insts.data[b->end - 1];
    if ((inst & 0x3f) != OP_JUMP) {
        return false;
    }
    int jump_amount = dcmp_get_jump_amount(inst);
    int target = (int)b->end + jump_amount;
    return target < (int)b->start;
}

static bool dcmp_block_all_paths_back_exit(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *b,
        const dcmp_basic_block *loop_header,
        int depth) {
    if (!decompiler || !b || depth <= 0) {
        return false;
    }
    if (dcmp_block_terminal_jump_is_backward(decompiler, b)) {
        return true;
    }

    size_t succ_count = stbds_arrlenu(b->successors);
    if (succ_count == 0) {
        return false;
    }

    for (size_t i = 0; i < succ_count; i++) {
        dcmp_basic_block *succ = b->successors[i];
        if (!succ) {
            return false;
        }
        if (loop_header && succ == loop_header) {
            continue;
        }
        if (!dcmp_block_all_paths_back_exit(decompiler, succ, loop_header, depth - 1)) {
            return false;
        }
    }
    return true;
}

// static dk_expr* detect_short_circuit(dcmp_decompiler* decompiler, dcmp_basic_block *header, bool* emitted, dcmp_basic_block **out_last_header) {
//     *out_last_header = header;
    
//     if(stbds_arrlenu(header->successors) != 2) return 0;
//     dcmp_basic_block *succ0 = header->successors[0];  /* fall-through */
//     dcmp_basic_block *succ1 = header->successors[1];  /* cible du saut */

//     uint32_t jmp_op = decompiler->func->insts.data[header->end - 1] & 0x3f;

//     if (jmp_op == OP_JUMP_TOPFALSE) {
//         dcmp_basic_block *inner     = succ0;
//         dcmp_basic_block *then_b    = succ1;

//         if (dcmp_is_if_header(inner, decompiler->func->insts.data) 
//                 && !emitted[inner->start]) {
            
//             emitted[header->start] = true;
//             emit_instrs_sc(decompiler, header->start, header->end - 1);
//             dk_expr *a = dcmp_stack_peek(&decompiler->stack);

//             /* Chaîner récursivement pour a && b && c ... */
//             dcmp_basic_block *inner_last = 0;
//             dk_expr *b_chain = detect_short_circuit(decompiler, inner, emitted, &inner_last);
//             if(b_chain) {
//                 /* Si on a détecté un chaînage, c'est lui qui est le vrai "b" du && */
//                 *out_last_header = inner_last;
//                 return dcmp_expr_binop(decompiler, DK_MATH_LAND, a, b_chain);
//             } else {
//                 emit_instrs_sc(decompiler, then_b->start, then_b->end);
//                 dk_expr *b = dcmp_stack_peek(&decompiler->stack);
//                 emitted[then_b->start] = true;
//                 *out_last_header = then_b;
//                 return dcmp_expr_binop(decompiler, DK_MATH_LAND, a, b);
//             }
//         }
//     }

//     if (jmp_op == OP_JUMP_TOPTRUE) {
//         dcmp_basic_block *inner     = succ0;
//         dcmp_basic_block *then_b    = succ1;

//         if (dcmp_is_if_header(inner, decompiler->func->insts.data) && !emitted[inner->start]) {
//             /* Construire a || b */
//             emitted[header->start] = true;
//             emit_instrs_sc(decompiler, header->start, header->end - 1);
//             dk_expr *a = dcmp_stack_peek(&decompiler->stack);
            
//             /* Chaîner récursivement pour a || b || c ... */
//             dcmp_basic_block *inner_last = 0;
//             dk_expr *b_chain = detect_short_circuit(decompiler, inner, emitted, &inner_last);

//             if (b_chain) {
//                 *out_last_header = inner_last;
//                 return dcmp_expr_binop(decompiler, DK_MATH_LOR, a, b_chain);
//             } else {
//                 emit_instrs_sc(decompiler, then_b->start, then_b->end);
//                 dk_expr *b = dcmp_stack_peek(&decompiler->stack);
//                 emitted[then_b->start] = true;
//                 *out_last_header = then_b;
//                 return dcmp_expr_binop(decompiler, DK_MATH_LOR, a, b);
//             }
//         }
//     }

//     return 0;
// }

dk_expr *dcmp_stack_peek(const dcmp_stack *s) {
    return s->size > 0 ? s->data[s->size - 1] : 0;
}

dk_expr* dcmp_stack_pop(dcmp_stack *s) {
    NG_ASSERT(s->size > 0 && "Stack underflow");
    return s->size > 0 ? s->data[--s->size] : 0;
}

dk_expr* dcmp_stack_push(dcmp_stack *s, dk_expr *expr) {
    NG_ASSERT(s->size < MAX_STACK_SIZE && "Stack overflow");
    s->data[s->size++] = expr;
    return expr;
}

static void dcmp_emit_indent(dcmp_decompiler *decompiler) {
    for (int i = 0; i < decompiler->indent; i++)
        fprintf(stdout, "    ");
}

static void dcmp_emit_line(dcmp_decompiler *decompiler, const char *fmt, ...) {
    dcmp_emit_indent(decompiler);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
    fprintf(stdout, "\n");
}

static dcmp_if_shape dcmp_classify_if(dcmp_decompiler *decompiler, const dcmp_basic_block *header) {
    dcmp_if_shape shape = {0};
    size_t num_successors = stbds_arrlenu(header->successors);
    NG_ASSERT(num_successors >= 1);
    dcmp_basic_block  *succ0 = header->successors[0]; // jump target if condition is true
    dcmp_basic_block  *succ1 = num_successors > 1 ? header->successors[1] : 0; // fallthrough block if condition is false

    uint32_t jmp_op = decompiler->func->insts.data[header->end - 1] & 0x3f;
    dcmp_basic_block *jump_succ = 0;
    dcmp_basic_block *fallthrough_succ = 0;
    if (num_successors == 2 && (jmp_op == OP_JUMP_TRUE || jmp_op == OP_JUMP_FALSE)) {
        int jump_amount = dcmp_get_jump_amount(decompiler->func->insts.data[header->end - 1]);
        uint32_t fallthrough_idx = header->end;
        uint32_t jump_target_a = header->end + jump_amount;
        uint32_t jump_target_b = (header->end - 1) + jump_amount;
        uint32_t jump_target_c = header->end + jump_amount + 1;
        for (size_t i = 0; i < num_successors; i++) {
            dcmp_basic_block *s = header->successors[i];
            if (!s) continue;
            if (!jump_succ
                    && (s->start == jump_target_a
                        || s->start == jump_target_b
                        || s->start == jump_target_c)) {
                jump_succ = s;
            }
            if (!fallthrough_succ && s->start == fallthrough_idx) fallthrough_succ = s;
        }
    }
    dcmp_basic_block *then_b, *else_b;

    if (jmp_op == OP_JUMP_TRUE) {
        then_b = (fallthrough_succ && jump_succ) ? fallthrough_succ : succ1;
        else_b = (fallthrough_succ && jump_succ) ? jump_succ : succ0;
        shape.negate = true;
    } else if (jmp_op == OP_JUMP_FALSE) {
        then_b = (fallthrough_succ && jump_succ) ? fallthrough_succ : succ1;
        else_b = (fallthrough_succ && jump_succ) ? jump_succ : succ0;
        shape.negate = false;
    } else {
        then_b = succ1;
        else_b = succ0;
    }

    dcmp_basic_block *merge = dcmp_find_merge(header);
    bool then_back_exit = then_b && dcmp_block_all_paths_back_exit(decompiler, then_b, header, 8);
    bool else_back_exit = else_b && dcmp_block_all_paths_back_exit(decompiler, else_b, header, 8);

    // Loop-local pattern: one branch is a continue (backward jump) and the
    // other continues forward. Structurally this is IF_THEN with the forward
    // branch as merge.
    if (then_back_exit != else_back_exit) {
        merge = then_back_exit ? else_b : then_b;
    }

    // If one branch is a loop-continue (backward jump), forcing a structural
    // merge from ipostdom often produces a spurious else/else-if chain.
    if ((then_back_exit && else_back_exit) && merge && merge != header) {
        merge = 0;
    }

    // In loops, ipostdom can collapse to the loop header itself; that value is
    // not a usable structural merge for the current if.
    if (merge == header) {
        merge = 0;
    }

    int32_t selector_value = 0;
    bool selector_header = dcmp_header_selector_eq_int_const(decompiler, header, &selector_value);
    if (!merge && selector_header && then_b && else_b) {
        if (dcmp_reaches_block_without(then_b, else_b, header, 128)) {
            merge = else_b;
        } else if (dcmp_reaches_block_without(else_b, then_b, header, 128)) {
            merge = then_b;
        }
    }
    if (!merge && selector_header && then_b && else_b) {
        if (stbds_arrlenu(then_b->successors) == 1) {
            dcmp_basic_block *cand = then_b->successors[0];
            if (cand && cand != header && dcmp_reaches_block_without(else_b, cand, header, 128)) {
                merge = cand;
            }
        }
    }
    if (!merge && selector_header && then_b && else_b) {
        if (stbds_arrlenu(else_b->successors) == 1) {
            dcmp_basic_block *cand = else_b->successors[0];
            if (cand && cand != header && dcmp_reaches_block_without(then_b, cand, header, 128)) {
                merge = cand;
            }
        }
    }
    if (!merge && selector_header && then_b && else_b) {
        merge = dcmp_find_common_reachable_join(then_b, else_b, header, 128);
    }

    // If one branch reaches the other without cycling through the current
    // header, treat the reached branch as merge (classic if-then shape).
    if (!merge && then_b && else_b && !then_back_exit && !else_back_exit) {
        if (dcmp_reaches_block_without(then_b, else_b, header, 128)) {
            merge = else_b;
        } else if (dcmp_reaches_block_without(else_b, then_b, header, 128)) {
            merge = then_b;
        }
    }

    // Fallback: in some loop-local CFGs ipostdom can be missing even when both
    // branches immediately reconverge. Recover that local merge conservatively.
        if (!merge && then_b && else_b
            && !then_back_exit && !else_back_exit
            && stbds_arrlenu(then_b->successors) == 1
            && stbds_arrlenu(else_b->successors) == 1
            && then_b->successors[0] == else_b->successors[0]
            && then_b->successors[0] != header) {
        merge = then_b->successors[0];
    }

    // If one branch flows directly to a candidate block and the other branch
    // can reach that same block without cycling through the header, treat it
    // as the structural merge.
    if (!merge && then_b && else_b && !then_back_exit && !else_back_exit) {
        if (stbds_arrlenu(then_b->successors) == 1) {
            dcmp_basic_block *cand = then_b->successors[0];
            if (cand && cand != header && dcmp_reaches_block_without(else_b, cand, header, 128)) {
                merge = cand;
            }
        }
    }
    if (!merge && then_b && else_b && !then_back_exit && !else_back_exit) {
        if (stbds_arrlenu(else_b->successors) == 1) {
            dcmp_basic_block *cand = else_b->successors[0];
            if (cand && cand != header && dcmp_reaches_block_without(then_b, cand, header, 128)) {
                merge = cand;
            }
        }
    }

    // General fallback: find a common reconvergence block reachable from both
    // branches without looping through the current header.
    if (!merge && then_b && else_b && !then_back_exit && !else_back_exit) {
        merge = dcmp_find_common_reachable_join(then_b, else_b, header, 128);
    }

    // Strong local fallback: if both branches immediately reconverge to the
    // same successor, use that successor as merge even when branch-level
    // back-exit analysis is inconclusive inside loops.
    if (!merge && then_b && else_b
            && stbds_arrlenu(then_b->successors) == 1
            && stbds_arrlenu(else_b->successors) == 1
            && then_b->successors[0] == else_b->successors[0]
            && then_b->successors[0] != header) {
        merge = then_b->successors[0];
    }

    // Preserve selector chains of the form:
    //   if (selector == A) { exprA } else if (selector == B) { exprB }
    // where one branch was tentatively chosen as merge. These should stay as a
    // full IF_THEN_ELSE so later selector-collapse logic can rebuild a ternary.
    if (else_b == merge && then_b && else_b && dcmp_is_if_header(else_b, &decompiler->func->insts)) {
        dcmp_if_shape nested = dcmp_classify_if(decompiler, else_b);
        int32_t outer_v = 0;
        int32_t inner_v = 0;
        if (nested.kind == IF_THEN
                && nested.merge
                && nested.then_block
                && stbds_arrlenu(then_b->successors) == 1
                && then_b->successors[0] == nested.merge
                && dcmp_header_selector_eq_int_const(decompiler, header, &outer_v)
                && dcmp_header_selector_eq_int_const(decompiler, else_b, &inner_v)
                && outer_v != inner_v) {
            shape.kind = IF_THEN_ELSE;
            shape.then_block = then_b;
            shape.else_block = else_b;
            shape.merge = nested.merge;
            return shape;
        }
    }
    if (then_b == merge && then_b && else_b && dcmp_is_if_header(then_b, &decompiler->func->insts)) {
        dcmp_if_shape nested = dcmp_classify_if(decompiler, then_b);
        int32_t outer_v = 0;
        int32_t inner_v = 0;
        if (nested.kind == IF_THEN
                && nested.merge
                && nested.then_block
                && stbds_arrlenu(else_b->successors) == 1
                && else_b->successors[0] == nested.merge
                && dcmp_header_selector_eq_int_const(decompiler, header, &outer_v)
                && dcmp_header_selector_eq_int_const(decompiler, then_b, &inner_v)
                && outer_v != inner_v) {
            shape.kind = IF_THEN_ELSE;
            shape.then_block = else_b;
            shape.else_block = then_b;
            shape.merge = nested.merge;
            shape.negate = !shape.negate;
            return shape;
        }
    }

    // Classify the if shape based on the presence of then and else blocks and their relation to the merge
    if (then_b == merge) {
        // then block falls through to merge, else block jumps to merge
        shape.kind       = IF_THEN;
        shape.then_block = else_b;
        shape.else_block = 0;
        shape.negate     = !shape.negate;
    } else if (else_b == merge) {
        // else block falls through to merge, then block jumps to merge
        shape.kind       = IF_THEN;
        shape.then_block = then_b;
        shape.else_block = 0;
    } else {
        // both then and else blocks jump to merge, so it's a full if-then-else
        shape.kind       = IF_THEN_ELSE;
        shape.then_block = then_b;
        shape.else_block = else_b;
    }

    shape.merge = merge;

    // fprintf(stderr, "find_merge B%d: then=B%d else=B%d → merge=%s\n",
    //     header->start,
    //     then_b->start, else_b->start,
    //     shape.merge ? "B" : "NULL");
    // if (shape.merge)
    //     fprintf(stderr, "B%d\n", shape.merge->start);

    // fprintf(stderr, "classify_if B%d: jmp_op=0x%02X then=B%d else=B%d negate=%d\n",
    //     header->start, jmp_op,
    //     then_b->start, else_b->start, shape.negate);

    return shape;
}

dk_expr *dcmp_expr_binop(dcmp_decompiler *decompiler, dk_math_op op, dk_expr *left, dk_expr *right) {
    dk_expr *e    = ARENA_ALLOC(decompiler->arena, dk_expr);
    e->type       = DK_EXPR_MATH;
    e->math_expr  = ARENA_ALLOC(decompiler->arena, dk_math_expr);
    e->math_expr->op = op;
    e->math_expr->left  = left;
    e->math_expr->right = right;
    return e;
}

static dk_expr *dcmp_expr_ternary(dcmp_decompiler *decompiler, dk_expr *cond, dk_expr *then_expr, dk_expr *else_expr) {
    dk_expr *e = ARENA_ALLOC(decompiler->arena, dk_expr);
    e->type = DK_EXPR_TERNARY;
    e->ternary_expr = ARENA_ALLOC(decompiler->arena, dk_ternary_expr);
    e->ternary_expr->condition = cond;
    e->ternary_expr->then_branch = then_expr;
    e->ternary_expr->else_branch = else_expr;
    return e;
}

static bool dcmp_block_is_pure_selector_expr(dcmp_decompiler *decompiler, const dcmp_basic_block *b) {
    uint32_t i = b->start;
    while (i < b->end) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        switch (op) {
            case OP_JUMP_TOPFALSE:
            case OP_JUMP_TOPTRUE:
                // These opcodes are always followed by a POP (part of &&/|| short-circuit).
                // emit_instrs_sc handles both together, so skip them as a pair.
                i += 2;
                continue;
            case OP_PUSH_CONST:
            case OP_PUSH_VAR:
            case OP_PUSH_LOCAL:
            case OP_PUSH_NULL:
            case OP_PUSH_GLOBAL:
            case OP_PUSH_UPVAR:
            case OP_PUSH_UPVARREF:
            case OP_PUSH_LOCALREF:
            case OP_PUSH_VARREF:
            case OP_PUSH_GLOBALREF:
            case OP_DUP_TOP:
            case OP_INDEX:
            case OP_PUSH_INDEXREF:
            case OP_TERNARY:
            case OP_MATH:
            case OP_UNOT:
            case OP_UMINUS:
            case OP_FCALL:
            case OP_JUMP:
                break;
            default:
                return false;
        }
        i++;
    }
    return true;
}

static bool dcmp_extract_block_expr(dcmp_decompiler *decompiler, const dcmp_basic_block *b, dk_expr **out_expr) {
    int base = decompiler->stack.size;
    emit_instrs_sc(decompiler, b->start, b->end);
    if (decompiler->stack.size != base + 1) {
        decompiler->stack.size = base;
        return false;
    }
    *out_expr = dcmp_stack_pop(&decompiler->stack);
    decompiler->stack.size = base;
    return true;
}

static bool dcmp_extract_selector_arm_expr(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *b,
        const dcmp_basic_block *merge,
        dk_expr **out_expr) {
    if (!decompiler || !b || !merge || !out_expr) {
        return false;
    }
    if (stbds_arrlenu(b->successors) != 1 || b->successors[0] != merge) {
        return false;
    }

    int expr_start = (int)b->start;
    int expr_end = (int)b->end;

    if (expr_start < expr_end
            && (decompiler->func->insts.data[expr_start] & 0x3f) == OP_POP) {
        expr_start++;
    }
    if (expr_start < expr_end
            && (decompiler->func->insts.data[expr_end - 1] & 0x3f) == OP_JUMP) {
        expr_end--;
    }
    if (expr_start >= expr_end) {
        return false;
    }

    int base = decompiler->stack.size;
    (void)emit_instrs_sc(decompiler, expr_start, expr_end);
    if (decompiler->stack.size != base + 1) {
        decompiler->stack.size = base;
        return false;
    }
    *out_expr = dcmp_stack_pop(&decompiler->stack);
    decompiler->stack.size = base;
    return true;
}

static dk_expr *dcmp_simplify_condition(dcmp_decompiler* decompiler, dk_expr *exp) {
    if(exp->type != DK_EXPR_MATH || exp->math_expr->op != DK_MATH_NOT || exp->math_expr->left->type != DK_EXPR_MATH)
        return exp;

     dk_math_expr *math_expr = exp->math_expr->left;  
    
    // !(a == b)  →  a != b
    if (math_expr->op == DK_MATH_EQUALS)
        return dcmp_expr_binop(decompiler, DK_MATH_NOT_EQUALS, math_expr->left, math_expr->right);

    // !(a < b)   →  a >= b
    if (math_expr->op == DK_MATH_LESS)
        return dcmp_expr_binop(decompiler, DK_MATH_GREATEREQUALS, math_expr->left, math_expr->right);

    // !(a > b)   →  a <= b
    if (math_expr->op == DK_MATH_GREATER)
        return dcmp_expr_binop(decompiler, DK_MATH_LESSEQUALS, math_expr->left, math_expr->right);

    // !!x        →  x
    if (math_expr->op == DK_MATH_NOT)
        return math_expr->left;

    return exp;
}

static bool dcmp_expr_same_selector(const dk_expr *a, const dk_expr *b) {
    if (!a || !b || a->type != b->type) {
        return false;
    }
    if (a->type == DK_EXPR_SYMBOL && a->symbol && b->symbol) {
        return a->symbol->name.size == b->symbol->name.size
            && memcmp(a->symbol->name.data, b->symbol->name.data, a->symbol->name.size) == 0;
    }
    if (a->type == DK_EXPR_MATH && a->math_expr && b->math_expr
            && a->math_expr->op == DK_MATH_DOT && b->math_expr->op == DK_MATH_DOT) {
        return dcmp_expr_same_selector(a->math_expr->left, b->math_expr->left)
            && dcmp_expr_same_selector(a->math_expr->right, b->math_expr->right);
    }
    if (a->type == DK_EXPR_CONST && b->type == DK_EXPR_CONST
            && a->const_expr && b->const_expr
            && a->const_expr->type == DK_CONST_STRING
            && b->const_expr->type == DK_CONST_STRING) {
        return a->const_expr->string.size == b->const_expr->string.size
            && memcmp(a->const_expr->string.data, b->const_expr->string.data, a->const_expr->string.size) == 0;
    }
    return false;
}

static bool dcmp_expr_is_selector_cmp_string(const dk_expr *e, dk_expr **selector, ng_string_t *str_value, bool *is_eq) {
    if (!e || e->type != DK_EXPR_MATH || !e->math_expr) {
        return false;
    }
    bool eq = false;
    if (e->math_expr->op == DK_MATH_EQUALS) { eq = true; }
    else if (e->math_expr->op == DK_MATH_NOT_EQUALS) { eq = false; }
    else { return false; }
    dk_expr *l = e->math_expr->left;
    dk_expr *r = e->math_expr->right;
    if (l && r && l->type == DK_EXPR_CONST && l->const_expr && l->const_expr->type == DK_CONST_STRING) {
        *selector = r; *str_value = l->const_expr->string; *is_eq = eq; return true;
    }
    if (l && r && r->type == DK_EXPR_CONST && r->const_expr && r->const_expr->type == DK_CONST_STRING) {
        *selector = l; *str_value = r->const_expr->string; *is_eq = eq; return true;
    }
    return false;
}

static bool dcmp_expr_is_selector_eq_string(const dk_expr *e, dk_expr **selector, ng_string_t *str_value) {
    if (!e || e->type != DK_EXPR_MATH || !e->math_expr || e->math_expr->op != DK_MATH_EQUALS) {
        return false;
    }
    dk_expr *l = e->math_expr->left;
    dk_expr *r = e->math_expr->right;
    if (l && r && l->type == DK_EXPR_CONST && l->const_expr && l->const_expr->type == DK_CONST_STRING) {
        *selector = r;
        *str_value = l->const_expr->string;
        return true;
    }
    if (l && r && r->type == DK_EXPR_CONST && r->const_expr && r->const_expr->type == DK_CONST_STRING) {
        *selector = l;
        *str_value = r->const_expr->string;
        return true;
    }
    return false;
}

static bool dcmp_expr_is_selector_eq_int(const dk_expr *e, dk_expr **selector, int32_t *int_value) {
    if (!e || e->type != DK_EXPR_MATH || !e->math_expr || e->math_expr->op != DK_MATH_EQUALS) {
        return false;
    }
    dk_expr *l = e->math_expr->left;
    dk_expr *r = e->math_expr->right;
    if (l && r && l->type == DK_EXPR_CONST && l->const_expr && l->const_expr->type == DK_CONST_INT) {
        *selector = r;
        *int_value = l->const_expr->int_value;
        return true;
    }
    if (l && r && r->type == DK_EXPR_CONST && r->const_expr && r->const_expr->type == DK_CONST_INT) {
        *selector = l;
        *int_value = r->const_expr->int_value;
        return true;
    }
    return false;
}

static bool dcmp_header_dup_top_eq_int_const(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *header,
        int32_t *out_value) {
    if (!decompiler || !header || !out_value) {
        return false;
    }
    if ((header->end - header->start) < 4) {
        return false;
    }
    uint32_t i0 = decompiler->func->insts.data[header->start + 0];
    uint32_t i1 = decompiler->func->insts.data[header->start + 1];
    uint32_t i2 = decompiler->func->insts.data[header->start + 2];
    if ((i0 & 0x3f) != OP_DUP_TOP || (i1 & 0x3f) != OP_PUSH_CONST || (i2 & 0x3f) != OP_MATH || NG_PARAM3(i2) != 0x3f) {
        return false;
    }
    uint32_t ci = NG_PARAM3(i1);
    if (ci >= decompiler->func->consts.count) {
        return false;
    }
    ng_value_t v = decompiler->func->consts.data[ci];
    if (v.type != NGInteger) {
        return false;
    }
    *out_value = v.value.integer;
    return true;
}

static bool dcmp_header_selector_eq_int_const(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *header,
        int32_t *out_value) {
    if (!decompiler || !header || !out_value) {
        return false;
    }
    if ((int)header->end - (int)header->start < 4) {
        return false;
    }
    int jump_idx = (int)header->end - 1;
    uint32_t jump_op = decompiler->func->insts.data[jump_idx] & 0x3f;
    if (jump_op != OP_JUMP_FALSE && jump_op != OP_JUMP_TRUE) {
        return false;
    }
    int test_idx = jump_idx - 3;
    if (test_idx < (int)header->start) {
        return false;
    }
    uint32_t i0 = decompiler->func->insts.data[test_idx + 0];
    uint32_t i1 = decompiler->func->insts.data[test_idx + 1];
    uint32_t i2 = decompiler->func->insts.data[test_idx + 2];
    if ((i0 & 0x3f) != OP_DUP_TOP || (i1 & 0x3f) != OP_PUSH_CONST || (i2 & 0x3f) != OP_MATH || NG_PARAM3(i2) != 0x3f) {
        return false;
    }
    uint32_t ci = NG_PARAM3(i1);
    if (ci >= decompiler->func->consts.count) {
        return false;
    }
    ng_value_t v = decompiler->func->consts.data[ci];
    if (v.type != NGInteger) {
        return false;
    }
    *out_value = v.value.integer;
    return true;
}

static bool dcmp_expr_is_const_null(const dk_expr *e) {
    return e
        && e->type == DK_EXPR_CONST
        && e->const_expr
        && e->const_expr->type == DK_CONST_NULL;
}

/* Build a dk_expr* CONST/SYMBOL/NULL from a single PUSH_* instruction. */
static dk_expr *dcmp_make_expr_from_single_push(dcmp_decompiler *decompiler, uint32_t inst) {
    uint32_t op = inst & 0x3f;
    if (op == OP_PUSH_LOCAL || op == OP_PUSH_VAR || op == OP_PUSH_GLOBAL) {
        ng_string_t name = {0};
        if (op == OP_PUSH_LOCAL) {
            name = dcmp_local_slot_name(decompiler, NG_PARAM3(inst));
        } else {
            uint32_t ci = NG_PARAM3(inst);
            if (ci >= decompiler->func->consts.count) return NULL;
            ng_value_t v = decompiler->func->consts.data[ci];
            if (v.type != NGString) return NULL;
            name = ng_str(v);
        }
        dk_expr *e = ARENA_ALLOC(decompiler->arena, dk_expr);
        e->type = DK_EXPR_SYMBOL;
        e->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
        e->symbol->name = name;
        return e;
    }
    if (op == OP_PUSH_CONST) {
        uint32_t ci = NG_PARAM3(inst);
        if (ci >= decompiler->func->consts.count) return NULL;
        dk_expr *e = ARENA_ALLOC(decompiler->arena, dk_expr);
        e->type = DK_EXPR_CONST;
        e->const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
        dcmp_set_value(e->const_expr, decompiler->func->consts.data[ci]);
        return e;
    }
    if (op == OP_PUSH_NULL) {
        return dcmp_expr_null(decompiler);
    }
    return NULL;
}

/* Build a dk_expr* SYMBOL from a PUSH_LOCAL, PUSH_VAR, or PUSH_GLOBAL instruction. */
static dk_expr *dcmp_make_symbol_from_push(dcmp_decompiler *decompiler, uint32_t inst) {
    uint32_t op = inst & 0x3f;
    ng_string_t name = {0};
    if (op == OP_PUSH_LOCAL) {
        name = dcmp_local_slot_name(decompiler, NG_PARAM3(inst));
    } else if (op == OP_PUSH_VAR || op == OP_PUSH_GLOBAL) {
        uint32_t ci = NG_PARAM3(inst);
        if (ci >= decompiler->func->consts.count) return NULL;
        ng_value_t v = decompiler->func->consts.data[ci];
        if (v.type != NGString) return NULL;
        name = ng_str(v);
    } else {
        return NULL;
    }
    dk_expr *e = ARENA_ALLOC(decompiler->arena, dk_expr);
    e->type = DK_EXPR_SYMBOL;
    e->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
    e->symbol->name = name;
    return e;
}

/*
 * Reconstruct the selector expression from instructions immediately preceding
 * the DUP_TOP at instruction index dup_idx.
 *
 * Case A: PUSH_X; INDEX(embedded_key); DUP_TOP  (NG_PARAM1(INDEX) & 2 is set)
 * Case B: PUSH_X; PUSH_CONST key; INDEX; DUP_TOP (NG_PARAM1(INDEX) & 2 not set)
 * Case C: PUSH_X; DUP_TOP -- simple variable selector
 */
static dk_expr *dcmp_reconstruct_selector_before_dup(dcmp_decompiler *decompiler, int dup_idx) {
    const dink_insts_t *insts = &decompiler->func->insts;
    if (dup_idx < 1 || (uint32_t)dup_idx >= insts->count) return NULL;
    uint32_t prev1 = insts->data[dup_idx - 1];

    /* Case A: PUSH_X; INDEX(embedded_key); DUP_TOP */
    if ((prev1 & 0x3f) == OP_INDEX && (NG_PARAM1(prev1) & 2) && dup_idx >= 2) {
        uint32_t prev2 = insts->data[dup_idx - 2];
        dk_expr *obj = dcmp_make_symbol_from_push(decompiler, prev2);
        if (!obj) return NULL;
        uint32_t key_ci = NG_PARAM3(prev1);
        if (key_ci >= decompiler->func->consts.count) return NULL;
        ng_value_t kv = decompiler->func->consts.data[key_ci];
        dk_expr *key = ARENA_ALLOC(decompiler->arena, dk_expr);
        key->type = DK_EXPR_CONST;
        key->const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
        dcmp_set_value(key->const_expr, kv);
        dk_expr *dot = ARENA_ALLOC(decompiler->arena, dk_expr);
        dot->type = DK_EXPR_MATH;
        dot->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        dot->math_expr->op = DK_MATH_DOT;
        dot->math_expr->left = obj;
        dot->math_expr->right = key;
        return dot;
    }

    /* Case B: PUSH_X; PUSH_CONST key; INDEX; DUP_TOP */
    if ((prev1 & 0x3f) == OP_INDEX && !(NG_PARAM1(prev1) & 2) && dup_idx >= 3) {
        uint32_t prev2 = insts->data[dup_idx - 2];
        uint32_t prev3 = insts->data[dup_idx - 3];
        if ((prev2 & 0x3f) != OP_PUSH_CONST) return NULL;
        dk_expr *obj = dcmp_make_symbol_from_push(decompiler, prev3);
        if (!obj) return NULL;
        uint32_t key_ci = NG_PARAM3(prev2);
        if (key_ci >= decompiler->func->consts.count) return NULL;
        ng_value_t kv = decompiler->func->consts.data[key_ci];
        dk_expr *key = ARENA_ALLOC(decompiler->arena, dk_expr);
        key->type = DK_EXPR_CONST;
        key->const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
        dcmp_set_value(key->const_expr, kv);
        dk_expr *dot = ARENA_ALLOC(decompiler->arena, dk_expr);
        dot->type = DK_EXPR_MATH;
        dot->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        dot->math_expr->op = DK_MATH_DOT;
        dot->math_expr->left = obj;
        dot->math_expr->right = key;
        return dot;
    }

    /* Case C: simple variable push before DUP_TOP */
    if ((prev1 & 0x3f) == OP_FCALL) {
        uint32_t raw_arg_count = NG_PARAM3(prev1);
        if (dup_idx >= (int)raw_arg_count + 2) {
            int target_idx = dup_idx - 2;
            int arg_start = target_idx - (int)raw_arg_count;
            if (arg_start >= 0) {
                dk_expr *target = dcmp_make_expr_from_single_push(decompiler, insts->data[target_idx]);
                if (target) {
                    dk_expr *call = ARENA_ALLOC(decompiler->arena, dk_expr);
                    call->type = DK_EXPR_FUNC_CALL;
                    call->func_call = ARENA_ALLOC(decompiler->arena, dk_func_call_expr);
                    call->func_call->target = target;
                    call->func_call->arg_count = raw_arg_count > 10 ? 10 : raw_arg_count;
                    bool ok = true;
                    for (uint32_t j = 0; j < call->func_call->arg_count; j++) {
                        dk_expr *arg = dcmp_make_expr_from_single_push(decompiler, insts->data[arg_start + (int)j]);
                        if (!arg) {
                            ok = false;
                            break;
                        }
                        call->func_call->args[j] = arg;
                    }
                    if (ok) {
                        return call;
                    }
                }
            }
        }
    }

    /* Case D: simple variable push before DUP_TOP */
    return dcmp_make_symbol_from_push(decompiler, prev1);
}

/*
 * Reconstruct the selector expression from the tail of a predecessor block when
 * the current block starts with DUP_TOP and the stack value being duplicated was
 * produced by the predecessor.
 */
static dk_expr *dcmp_reconstruct_selector_from_block_tail(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *block) {
    const dink_insts_t *insts = &decompiler->func->insts;
    if (!decompiler || !block || block->end <= block->start || (uint32_t)block->end > insts->count) {
        return NULL;
    }

    int tail_idx = block->end - 1;
    uint32_t tail = insts->data[tail_idx];

    if ((tail & 0x3f) == OP_INDEX && (NG_PARAM1(tail) & 2) && tail_idx >= block->start + 1) {
        uint32_t obj_inst = insts->data[tail_idx - 1];
        dk_expr *obj = dcmp_make_symbol_from_push(decompiler, obj_inst);
        if (!obj) return NULL;
        uint32_t key_ci = NG_PARAM3(tail);
        if (key_ci >= decompiler->func->consts.count) return NULL;
        dk_expr *key = ARENA_ALLOC(decompiler->arena, dk_expr);
        key->type = DK_EXPR_CONST;
        key->const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
        dcmp_set_value(key->const_expr, decompiler->func->consts.data[key_ci]);
        return dcmp_expr_binop(decompiler, DK_MATH_DOT, obj, key);
    }

    if ((tail & 0x3f) == OP_INDEX && !(NG_PARAM1(tail) & 2) && tail_idx >= block->start + 2) {
        uint32_t key_inst = insts->data[tail_idx - 1];
        uint32_t obj_inst = insts->data[tail_idx - 2];
        if ((key_inst & 0x3f) != OP_PUSH_CONST) return NULL;
        dk_expr *obj = dcmp_make_symbol_from_push(decompiler, obj_inst);
        if (!obj) return NULL;
        uint32_t key_ci = NG_PARAM3(key_inst);
        if (key_ci >= decompiler->func->consts.count) return NULL;
        dk_expr *key = ARENA_ALLOC(decompiler->arena, dk_expr);
        key->type = DK_EXPR_CONST;
        key->const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
        dcmp_set_value(key->const_expr, decompiler->func->consts.data[key_ci]);
        return dcmp_expr_binop(decompiler, DK_MATH_DOT, obj, key);
    }

    if ((tail & 0x3f) == OP_FCALL) {
        uint32_t raw_arg_count = NG_PARAM3(tail);
        int target_idx = tail_idx - 1;
        int arg_start = target_idx - (int)raw_arg_count;
        if (arg_start >= block->start) {
            dk_expr *target = dcmp_make_expr_from_single_push(decompiler, insts->data[target_idx]);
            if (target) {
                dk_expr *call = ARENA_ALLOC(decompiler->arena, dk_expr);
                call->type = DK_EXPR_FUNC_CALL;
                call->func_call = ARENA_ALLOC(decompiler->arena, dk_func_call_expr);
                call->func_call->target = target;
                call->func_call->arg_count = raw_arg_count > 10 ? 10 : raw_arg_count;
                bool ok = true;
                for (uint32_t j = 0; j < call->func_call->arg_count; j++) {
                    dk_expr *arg = dcmp_make_expr_from_single_push(decompiler, insts->data[arg_start + (int)j]);
                    if (!arg) {
                        ok = false;
                        break;
                    }
                    call->func_call->args[j] = arg;
                }
                if (ok) {
                    return call;
                }
            }
        }
    }

    return dcmp_make_symbol_from_push(decompiler, tail);
}

/*
 * Look for a switch-like selector expression in a block's instructions.
 * Pattern A: PUSH_X PUSH_CONST MATH(==) JUMP
 * Pattern B: PUSH_X DUP_TOP PUSH_CONST MATH(==) JUMP
 * Pattern C: DUP_TOP <push_any> MATH(==) JUMP at i > scan_start
 */
static bool dcmp_header_extract_selector_expr(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *block,
        dk_expr **out_expr) {
    if (!decompiler || !block || !out_expr) return false;

    const dink_insts_t *insts = &decompiler->func->insts;
    if (block->start < 0 || block->end <= block->start || (uint32_t)block->end > insts->count) {
        return false;
    }

    int scan_start = block->start;
    int scan_end = block->end;
    if ((uint32_t)scan_end > insts->count) scan_end = (int)insts->count;

    for (int i = scan_start; i < scan_end; i++) {
        if ((uint32_t)i + 3 >= insts->count) break;
        uint32_t s0 = insts->data[i + 0];
        uint32_t s1 = insts->data[i + 1];
        uint32_t s2 = insts->data[i + 2];
        uint32_t s3 = insts->data[i + 3];
        uint32_t op0 = (s0 & 0x3f);
        uint32_t op1 = (s1 & 0x3f);
        uint32_t op2 = (s2 & 0x3f);
        uint32_t op3 = (s3 & 0x3f);

        /* Pattern A: PUSH_X PUSH_CONST MATH(==) JUMP */
        if ((op0 == OP_PUSH_LOCAL || op0 == OP_PUSH_VAR || op0 == OP_PUSH_GLOBAL)
                && op1 == OP_PUSH_CONST
                && op2 == OP_MATH && NG_PARAM3(s2) == 0x3f
                && (op3 == OP_JUMP_FALSE || op3 == OP_JUMP_TRUE)) {
            dk_expr *sym = dcmp_make_symbol_from_push(decompiler, s0);
            if (sym) { *out_expr = sym; return true; }
        }

        /* Pattern B: PUSH_X DUP_TOP PUSH_CONST MATH(==) JUMP */
        if ((uint32_t)i + 4 < insts->count) {
            uint32_t s4 = insts->data[i + 4];
            if ((op0 == OP_PUSH_LOCAL || op0 == OP_PUSH_VAR || op0 == OP_PUSH_GLOBAL)
                    && op1 == OP_DUP_TOP
                    && op2 == OP_PUSH_CONST
                    && op3 == OP_MATH && NG_PARAM3(s3) == 0x3f
                    && ((s4 & 0x3f) == OP_JUMP_FALSE || (s4 & 0x3f) == OP_JUMP_TRUE)) {
                dk_expr *sym = dcmp_make_symbol_from_push(decompiler, s0);
                if (sym) { *out_expr = sym; return true; }
            }
        }

        /* Pattern C: DUP_TOP <push_any> MATH(==) JUMP at i > scan_start */
        {
            bool s1_is_push = (op1 == OP_PUSH_CONST || op1 == OP_PUSH_VAR || op1 == OP_PUSH_GLOBAL
                               || op1 == OP_PUSH_LOCAL || op1 == OP_PUSH_NULL
                               || op1 == OP_PUSH_UPVAR || op1 == OP_PUSH_FUNCTION);
            if (op0 == OP_DUP_TOP
                    && s1_is_push
                    && op2 == OP_MATH && NG_PARAM3(s2) == 0x3f
                    && (op3 == OP_JUMP_FALSE || op3 == OP_JUMP_TRUE)) {
                if (i > scan_start) {
                    dk_expr *sel = dcmp_reconstruct_selector_before_dup(decompiler, i);
                    if (sel) { *out_expr = sel; return true; }
                }
            }
        }

        /* Pattern D: DUP_TOP ... MATH(==) JUMP, where comparison RHS is not a single PUSH. */
        if (op0 == OP_DUP_TOP && i > scan_start) {
            bool has_eq_jump = false;
            int look_end = i + 10;
            if (look_end > scan_end - 1) look_end = scan_end - 1;
            for (int j = i + 1; j + 1 < look_end; j++) {
                uint32_t sj = insts->data[j];
                uint32_t sj1 = insts->data[j + 1];
                if ((sj & 0x3f) == OP_MATH && NG_PARAM3(sj) == 0x3f
                        && (((sj1 & 0x3f) == OP_JUMP_FALSE) || ((sj1 & 0x3f) == OP_JUMP_TRUE))) {
                    has_eq_jump = true;
                    break;
                }
            }
            if (has_eq_jump) {
                dk_expr *sel = dcmp_reconstruct_selector_before_dup(decompiler, i);
                if (sel) { *out_expr = sel; return true; }
            }
        }
    }
    return false;
}

/* Walk predecessor blocks backward to find the selector expression. */
static bool dcmp_find_selector_expr_backward(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *block,
        int depth,
        dk_expr **out_expr) {
    if (!decompiler || !block || !out_expr || depth <= 0) return false;

    if (dcmp_header_extract_selector_expr(decompiler, block, out_expr)) {
        return true;
    }

    if (block->start >= 0 && (uint32_t)block->start < decompiler->func->insts.count) {
        uint32_t first = decompiler->func->insts.data[block->start] & 0x3f;
        if (first == OP_DUP_TOP) {
            dk_expr *tail_expr = NULL;
            for (size_t pi = 0; pi < stbds_arrlenu(block->predecessors); pi++) {
                dcmp_basic_block *pred = block->predecessors[pi];
                dk_expr *pred_expr = dcmp_reconstruct_selector_from_block_tail(decompiler, pred);
                if (!pred_expr) {
                    continue;
                }
                if (!tail_expr) {
                    tail_expr = pred_expr;
                } else if (!dcmp_expr_same_selector(tail_expr, pred_expr)) {
                    tail_expr = NULL;
                    break;
                }
            }
            if (tail_expr) {
                *out_expr = tail_expr;
                return true;
            }
        }
    }

    dk_expr *found_expr = NULL;
    for (size_t pi = 0; pi < stbds_arrlenu(block->predecessors); pi++) {
        dcmp_basic_block *pred = block->predecessors[pi];
        dk_expr *pred_expr = NULL;
        if (!dcmp_find_selector_expr_backward(decompiler, pred, depth - 1, &pred_expr)) {
            continue;
        }
        if (!found_expr) {
            found_expr = pred_expr;
        } else if (!dcmp_expr_same_selector(found_expr, pred_expr)) {
            return false;
        }
    }
    if (found_expr) {
        *out_expr = found_expr;
    }
    return found_expr != NULL;
}

static bool dcmp_expr_is_symbol_null_name(const dk_expr *e) {
    if (!e || e->type != DK_EXPR_SYMBOL || !e->symbol) {
        return false;
    }
    return e->symbol->name.size == 4
        && memcmp(e->symbol->name.data, "null", 4) == 0;
}

static bool dcmp_expr_is_nullish(const dk_expr *e) {
    return dcmp_expr_is_const_null(e) || dcmp_expr_is_symbol_null_name(e);
}

static bool dcmp_condition_has_single_nullish_side(const dk_expr *cond) {
    if (!cond || cond->type != DK_EXPR_MATH || !cond->math_expr) {
        return false;
    }
    if (cond->math_expr->op != DK_MATH_EQUALS && cond->math_expr->op != DK_MATH_NOT_EQUALS) {
        return false;
    }
    bool l_null = dcmp_expr_is_nullish(cond->math_expr->left);
    bool r_null = dcmp_expr_is_nullish(cond->math_expr->right);
    return l_null != r_null;
}

static void dcmp_condition_replace_nullish_side(dk_expr *cond, dk_expr *selector) {
    if (!selector || !dcmp_condition_has_single_nullish_side(cond)) {
        return;
    }
    if (dcmp_expr_is_nullish(cond->math_expr->left)) {
        cond->math_expr->left = selector;
    } else {
        cond->math_expr->right = selector;
    }
}

static dk_expr *dcmp_condition_selector_candidate(dk_expr *cond) {
    if (!cond || cond->type != DK_EXPR_MATH || !cond->math_expr) {
        return NULL;
    }
    if (cond->math_expr->op != DK_MATH_EQUALS && cond->math_expr->op != DK_MATH_NOT_EQUALS) {
        return NULL;
    }
    dk_expr *l = cond->math_expr->left;
    dk_expr *r = cond->math_expr->right;
    if (dcmp_expr_is_nullish(l) && !dcmp_expr_is_nullish(r)) return r;
    if (dcmp_expr_is_nullish(r) && !dcmp_expr_is_nullish(l)) return l;
    if (l && r && l->type == DK_EXPR_SYMBOL && r->type != DK_EXPR_SYMBOL) return l;
    if (l && r && r->type == DK_EXPR_SYMBOL && l->type != DK_EXPR_SYMBOL) return r;
    return NULL;
}

static void dcmp_try_recover_nullish_selector_in_condition(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *header,
        dk_expr *cond) {
    if (!decompiler || !cond || cond->type != DK_EXPR_MATH || !cond->math_expr) {
        return;
    }
    if (cond->math_expr->op != DK_MATH_EQUALS && cond->math_expr->op != DK_MATH_NOT_EQUALS) {
        return;
    }

    dk_expr *l = cond->math_expr->left;
    dk_expr *r = cond->math_expr->right;
    bool l_null = dcmp_expr_is_nullish(l);
    bool r_null = dcmp_expr_is_nullish(r);
    if (l_null == r_null) {
        return;
    }

    dk_expr *sel_expr = NULL;
    if (header) {
        (void)dcmp_find_selector_expr_backward(decompiler, header, 32, &sel_expr);
    }
    if (!sel_expr) {
        return;
    }

    if (l_null) {
        cond->math_expr->left = sel_expr;
    } else {
        cond->math_expr->right = sel_expr;
    }
}

static bool dcmp_expr_has_side_effect(const dk_expr *expr) {
    if (!expr) {
        return false;
    }

    switch (expr->type) {
        case DK_EXPR_FUNC_CALL:
            return true;
        case DK_EXPR_MATH:
            if (!expr->math_expr) {
                return false;
            }
            if (expr->math_expr->op == DK_MATH_PLUSEQ
                    || expr->math_expr->op == DK_MATH_MINUSEQ
                    || expr->math_expr->op == DK_MATH_MULEQ
                    || expr->math_expr->op == DK_MATH_DIVEQ
                    || expr->math_expr->op == DK_MATH_MODEQUALS
                    || expr->math_expr->op == DK_MATH_ANDEQUALS
                    || expr->math_expr->op == DK_MATH_OREQUALS
                    || expr->math_expr->op == DK_MATH_XOREQUALS) {
                return true;
            }
            // Unary ops (NOT, UMINUS) only have a left operand; right is uninitialized.
            if (expr->math_expr->op == DK_MATH_NOT
                    || expr->math_expr->op == DK_MATH_UMINUS) {
                return expr->math_expr->left && dcmp_expr_has_side_effect(expr->math_expr->left);
            }
            return (expr->math_expr->left  && dcmp_expr_has_side_effect(expr->math_expr->left))
                || (expr->math_expr->right && dcmp_expr_has_side_effect(expr->math_expr->right));
        case DK_EXPR_TERNARY:
            if (!expr->ternary_expr) {
                return false;
            }
            return dcmp_expr_has_side_effect(expr->ternary_expr->condition)
                || dcmp_expr_has_side_effect(expr->ternary_expr->then_branch)
                || dcmp_expr_has_side_effect(expr->ternary_expr->else_branch);
        default:
            return false;
    }
}

static bool dcmp_eval_const_truth(const dk_expr *expr, bool *out_truth) {
    if (!expr || !out_truth) {
        return false;
    }

    if (expr->type == DK_EXPR_CONST && expr->const_expr) {
        switch (expr->const_expr->type) {
            case DK_CONST_NULL:
                *out_truth = false;
                return true;
            case DK_CONST_INT:
                *out_truth = expr->const_expr->int_value != 0;
                return true;
            case DK_CONST_FLOAT:
                *out_truth = expr->const_expr->float_value != 0.0f;
                return true;
            case DK_CONST_STRING:
                *out_truth = expr->const_expr->string.size > 0;
                return true;
            default:
                return false;
        }
    }

    if (expr->type != DK_EXPR_MATH || !expr->math_expr) {
        return false;
    }

    if (expr->math_expr->op == DK_MATH_NOT) {
        bool inner = false;
        if (!dcmp_eval_const_truth(expr->math_expr->left, &inner)) {
            return false;
        }
        *out_truth = !inner;
        return true;
    }

    if ((expr->math_expr->op == DK_MATH_EQUALS || expr->math_expr->op == DK_MATH_NOT_EQUALS)
            && expr->math_expr->left
            && expr->math_expr->right
            && expr->math_expr->left->type == DK_EXPR_CONST
            && expr->math_expr->right->type == DK_EXPR_CONST
            && expr->math_expr->left->const_expr
            && expr->math_expr->right->const_expr) {
        dk_const_expr *l = expr->math_expr->left->const_expr;
        dk_const_expr *r = expr->math_expr->right->const_expr;
        bool eq = false;

        if (l->type == DK_CONST_NULL && r->type == DK_CONST_NULL) {
            eq = true;
        } else if (l->type == DK_CONST_INT && r->type == DK_CONST_INT) {
            eq = l->int_value == r->int_value;
        } else if (l->type == DK_CONST_FLOAT && r->type == DK_CONST_FLOAT) {
            eq = l->float_value == r->float_value;
        } else if (l->type == DK_CONST_INT && r->type == DK_CONST_FLOAT) {
            eq = (float)l->int_value == r->float_value;
        } else if (l->type == DK_CONST_FLOAT && r->type == DK_CONST_INT) {
            eq = l->float_value == (float)r->int_value;
        } else if (l->type == DK_CONST_STRING && r->type == DK_CONST_STRING) {
            eq = l->string.size == r->string.size
                && memcmp(l->string.data, r->string.data, l->string.size) == 0;
        }

        *out_truth = (expr->math_expr->op == DK_MATH_EQUALS) ? eq : !eq;
        return true;
    }

    return false;
}

static bool dcmp_is_genuine_else(dcmp_basic_block *header, dcmp_basic_block *else_b, dcmp_basic_block *merge) {
    if (!merge) return false;

    bool direct_from_header = false;
    for (size_t i = 0; i < stbds_arrlenu(else_b->predecessors); i++) {
        if (else_b->predecessors[i] == header) {
            direct_from_header = true;
            break;
        }
    }
    if (!direct_from_header) {
        return false;
    }

    for (size_t i = 0; i < stbds_arrlenu(else_b->predecessors); i++) {
        dcmp_basic_block *pred = else_b->predecessors[i];
        if (pred == header) continue;

        /* Remonter les idom depuis pred jusqu'à trouver header ou la racine */
        dcmp_basic_block *cur      = pred;
        bool   dominated = false;

        while (cur) {
            if (cur == header) { dominated = true; break; }
            /* ★ S'arrêter si on atteint la racine (idom == NULL ou idom == cur) */
            if (cur->idom == NULL || cur->idom == cur) break;
            cur = cur->idom;
        }

        if (!dominated) return false;
    }
    return true;
}

static bool dcmp_block_always_exits(const dcmp_basic_block *b, const dink_insts_t *instrs) {
    if (b->end <= b->start) return false;
    uint32_t inst = instrs->data[b->end - 1];
    uint32_t last = inst & 0x3f;
    if (last == OP_RETURN) {
        return true;
    }
    // In loop bodies, a backward unconditional jump is a structural "continue"
    // and should be treated as an exiting branch for if reconstruction.
    if (last == OP_JUMP) {
        int jump_amount = dcmp_get_jump_amount(inst);
        int target = (int)b->end + jump_amount;
        if (target <= (int)b->start) {
            return true;
        }
    }
    return false;
}

/* Returns true if a block has no emittable statements — only control-flow
 * jumps that will be suppressed by emit_instrs_sc(). */
static bool dcmp_block_is_empty_branch(dcmp_decompiler *decompiler, const dcmp_basic_block *b) {
    for (uint32_t i = b->start; i < b->end; i++) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        switch (op) {
            case OP_JUMP:
            case OP_JUMP_TRUE:
            case OP_JUMP_FALSE:
            case OP_JUMP_TOPTRUE:
            case OP_JUMP_TOPFALSE:
            case OP_POP:
            case OP_NULL_LOCAL:
                break;
            default:
                return false;
        }
    }
    return true;
}

static bool dcmp_branch_effectively_empty(
        dcmp_decompiler *decompiler,
        dcmp_basic_block *start,
        dcmp_basic_block *stop) {
    dcmp_basic_block *cur = start;
    for (int guard = 0; guard < 32 && cur && cur != stop; guard++) {
        if (!dcmp_block_is_empty_branch(decompiler, cur)) {
            return false;
        }
        if (stbds_arrlenu(cur->successors) != 1) {
            return false;
        }
        cur = cur->successors[0];
    }
    return cur == stop;
}

// Looser than dcmp_block_is_empty_branch: accepts stack-only ops that do not
// emit statements in output. Use only for emission suppression heuristics.
static bool dcmp_block_is_visual_empty_branch(dcmp_decompiler *decompiler, const dcmp_basic_block *b) {
    for (uint32_t i = b->start; i < b->end; i++) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        switch (op) {
            case OP_JUMP:
            case OP_JUMP_TRUE:
            case OP_JUMP_FALSE:
            case OP_JUMP_TOPTRUE:
            case OP_JUMP_TOPFALSE:
            case OP_POP:
            case OP_NULL_LOCAL:
            case OP_DUP_TOP:
            case OP_PUSH_CONST:
            case OP_PUSH_VAR:
            case OP_PUSH_LOCAL:
            case OP_PUSH_NULL:
            case OP_PUSH_GLOBAL:
            case OP_PUSH_UPVAR:
            case OP_PUSH_UPVARREF:
            case OP_PUSH_LOCALREF:
            case OP_PUSH_VARREF:
            case OP_PUSH_GLOBALREF:
            case OP_PUSH_FUNCTION:
            case OP_MATH:
            case OP_INDEX:
                break;
            default:
                return false;
        }
    }
    return true;
}

static bool dcmp_branch_effectively_visual_empty(
        dcmp_decompiler *decompiler,
        dcmp_basic_block *start,
        dcmp_basic_block *stop) {
    dcmp_basic_block *cur = start;
    for (int guard = 0; guard < 32 && cur && cur != stop; guard++) {
        if (!dcmp_block_is_visual_empty_branch(decompiler, cur)) {
            return false;
        }
        if (stbds_arrlenu(cur->successors) != 1) {
            return false;
        }
        cur = cur->successors[0];
    }
    return cur == stop;
}

static bool dcmp_block_has_statement_effect(dcmp_decompiler *decompiler, const dcmp_basic_block *b) {
    if (!decompiler || !b) {
        return false;
    }
    for (uint32_t i = b->start; i < b->end; i++) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        switch (op) {
            case OP_STORE_LOCAL:
            case OP_SET_LOCAL:
            case OP_STORE_ROOT:
            case OP_STORE_VAR:
            case OP_STORE_UPVAR:
            case OP_STORE_INDEXED:
            case OP_CALL:
            case OP_FCALL:
            case OP_RETURN:
            case OP_NEW_THIS_SLOT:
            case OP_ADD_LOCAL:
                return true;
            default:
                break;
        }
    }
    return false;
}

static bool dcmp_branch_has_any_statement_effect(
        dcmp_decompiler *decompiler,
        dcmp_basic_block *start,
        dcmp_basic_block *stop,
        int depth) {
    if (!decompiler || !start || start == stop || depth <= 0) {
        return false;
    }
    if (dcmp_block_has_statement_effect(decompiler, start)) {
        return true;
    }
    for (size_t i = 0; i < stbds_arrlenu(start->successors); i++) {
        dcmp_basic_block *succ = start->successors[i];
        if (!succ || succ == start || succ == stop) {
            continue;
        }
        if (dcmp_branch_has_any_statement_effect(decompiler, succ, stop, depth - 1)) {
            return true;
        }
    }
    return false;
}

static bool dcmp_branch_has_statement_effect(
        dcmp_decompiler *decompiler,
        dcmp_basic_block *start,
        dcmp_basic_block *stop) {
    dcmp_basic_block *cur = start;
    for (int guard = 0; guard < 64 && cur && cur != stop; guard++) {
        if (dcmp_block_has_statement_effect(decompiler, cur)) {
            return true;
        }
        if (stbds_arrlenu(cur->successors) != 1) {
            return false;
        }
        cur = cur->successors[0];
    }
    return false;
}

static bool dcmp_branch_has_unemitted_nonempty(
        dcmp_decompiler *decompiler,
        dcmp_basic_block *start,
        dcmp_basic_block *stop,
        bool *emitted,
        int depth) {
    if (!decompiler || !start || start == stop || depth <= 0) {
        return false;
    }
    if (!emitted[start->start] && !dcmp_block_is_empty_branch(decompiler, start)) {
        return true;
    }
    for (size_t i = 0; i < stbds_arrlenu(start->successors); i++) {
        dcmp_basic_block *succ = start->successors[i];
        if (!succ || succ == stop || succ == start) {
            continue;
        }
        if (dcmp_branch_has_unemitted_nonempty(decompiler, succ, stop, emitted, depth - 1)) {
            return true;
        }
    }
    return false;
}

static bool dcmp_branch_linear_reaches(
        dcmp_basic_block *start,
        dcmp_basic_block *target,
        int guard_limit) {
    if (!start || !target || guard_limit <= 0) {
        return false;
    }
    dcmp_basic_block *cur = start;
    for (int guard = 0; guard < guard_limit && cur && cur != target; guard++) {
        if (stbds_arrlenu(cur->successors) != 1) {
            return false;
        }
        dcmp_basic_block *next = cur->successors[0];
        if (!next || next == cur) {
            return false;
        }
        cur = next;
    }
    return cur == target;
}

// Some CFG shapes wrap an if-header in one or more empty trampoline blocks.
// Resolve those wrappers so we can emit a proper `else if` chain.
static dcmp_basic_block *dcmp_resolve_elif_header(dcmp_decompiler *decompiler, dcmp_basic_block *b) {
    dcmp_basic_block *cur = b;
    for (int guard = 0; guard < 8 && cur; guard++) {
        if (dcmp_is_if_header(cur, &decompiler->func->insts)) {
            return cur;
        }
        if (!dcmp_block_is_empty_branch(decompiler, cur)) {
            return 0;
        }
        if (stbds_arrlenu(cur->successors) != 1) {
            return 0;
        }
        cur = cur->successors[0];
    }
    return 0;
}

static bool dcmp_is_value_return_block(dcmp_decompiler *decompiler, const dcmp_basic_block *b) {
    if (!decompiler || !b || b->end <= b->start) return false;

    uint32_t ret_idx = b->end;
    for (uint32_t i = b->end; i > b->start; i--) {
        uint32_t inst = decompiler->func->insts.data[i - 1];
        if ((inst & 0x3f) != OP_RETURN) {
            return false;
        }
        if (NG_PARAM3(inst) != 0) {
            ret_idx = i - 1;
            break;
        }
    }
    if (ret_idx == b->end) {
        return false;
    }

    dcmp_basic_block body = *b;
    body.end = ret_idx;
    return dcmp_block_is_pure_selector_expr(decompiler, &body);
}

static bool dcmp_block_set_local_const_to_merge(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *b,
        const dcmp_basic_block *merge,
        uint32_t *out_slot,
        ng_value_t *out_value) {
    if (!decompiler || !b || !merge || !out_slot || !out_value) {
        return false;
    }
    if (stbds_arrlenu(b->successors) != 1 || b->successors[0] != merge) {
        return false;
    }

    uint32_t i = b->start;
    if (i >= b->end) {
        return false;
    }
    uint32_t first = decompiler->func->insts.data[i];
    if ((first & 0x3f) != OP_SET_LOCAL) {
        return false;
    }
    uint32_t slot = NG_PARAM2(first);
    uint32_t const_idx = NG_PARAM3(first);
    if (const_idx >= decompiler->func->consts.count) {
        return false;
    }
    i++;

    if (i < b->end) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        if (op == OP_JUMP) {
            i++;
        }
    }

    if (i != b->end) {
        return false;
    }

    *out_slot = slot;
    *out_value = decompiler->func->consts.data[const_idx];
    return true;
}

static bool dcmp_eval_stack_expr_range(dcmp_decompiler *decompiler, int start, int end, int base, dk_expr **out_expr) {
    int saved = decompiler->stack.size;
    decompiler->stack.size = base;
    (void)emit_instrs_sc(decompiler, start, end);
    if (decompiler->stack.size != base + 1) {
        decompiler->stack.size = saved;
        return false;
    }
    *out_expr = dcmp_stack_pop(&decompiler->stack);
    decompiler->stack.size = saved;
    return true;
}

static int emit_instrs_sc(dcmp_decompiler *decompiler, int start, int end) {
    /* Vérifier les valeurs réelles dans votre bytecode */
// fprintf(stderr, "SC opcodes: TOPTRUE=0x%02X TOPFALSE=0x%02X\n",
//         OP_JUMP_TOPTRUE, OP_JUMP_TOPFALSE);
// fprintf(stderr, "Instr [3]: op=0x%02X iarg=%d\n",
//         decompiler->func->insts.data[3] & 0x3f, NG_PARAM3(decompiler->func->insts.data[3]));
// fprintf(stderr, "Instr [8]: op=0x%02X iarg=%d\n",
//         decompiler->func->insts.data[8] & 0x3f, NG_PARAM3(decompiler->func->insts.data[8]));

    int i = start;
    while (i < end) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;

        // Bytecode pattern: selector mapping via duplicated top and two conditional arms.
        // Rebuild as ternary to avoid spurious nested if/else in output.
        if (op == OP_DUP_TOP && (i + 11) < end && decompiler->stack.size > 0) {
            int cmp1_idx = i + 2;
            int jf1_idx = i + 3;
            uint32_t cmp1 = decompiler->func->insts.data[cmp1_idx];
            uint32_t jf1 = decompiler->func->insts.data[jf1_idx];
            if (((decompiler->func->insts.data[i + 1] & 0x3f) == OP_PUSH_CONST)
                    && ((cmp1 & 0x3f) == OP_MATH) && NG_PARAM3(cmp1) == 0x3f
                    && ((jf1 & 0x3f) == OP_JUMP_FALSE)
                    && ((decompiler->func->insts.data[i + 4] & 0x3f) == OP_POP)) {
                int else_test_start = jf1_idx + 1 + dcmp_get_jump_amount(jf1);
                if ((else_test_start + 4) < end
                        && (decompiler->func->insts.data[else_test_start] & 0x3f) == OP_DUP_TOP
                        && (decompiler->func->insts.data[else_test_start + 1] & 0x3f) == OP_PUSH_CONST
                        && (decompiler->func->insts.data[else_test_start + 2] & 0x3f) == OP_MATH
                        && NG_PARAM3(decompiler->func->insts.data[else_test_start + 2]) == 0x3f
                        && (decompiler->func->insts.data[else_test_start + 3] & 0x3f) == OP_JUMP_FALSE
                        && (decompiler->func->insts.data[else_test_start + 4] & 0x3f) == OP_POP) {
                    int j_then_idx = else_test_start - 1;
                    if (j_then_idx > i + 4 && (decompiler->func->insts.data[j_then_idx] & 0x3f) == OP_JUMP) {
                        int join = j_then_idx + 1 + dcmp_get_jump_amount(decompiler->func->insts.data[j_then_idx]);
                        int else_expr_start = else_test_start + 3 + 1 + dcmp_get_jump_amount(decompiler->func->insts.data[else_test_start + 3]);
                        int then_expr_start = i + 5;
                        int then_expr_end = j_then_idx;
                        int else_expr_end = join;
                        int else_true_expr_start = else_test_start + 5;
                        if (else_test_start == j_then_idx + 1
                                && then_expr_start < then_expr_end
                                && join <= end) {
                            if (else_expr_start >= else_expr_end
                                    && else_true_expr_start < else_expr_end) {
                                else_expr_start = else_true_expr_start;
                            }
                            if (else_expr_start < else_expr_end) {
                            int base = decompiler->stack.size;
                            dk_expr *selector = dcmp_stack_peek(&decompiler->stack);
                            dk_expr *then_expr = 0;
                            dk_expr *else_expr = 0;

                            if (dcmp_eval_stack_expr_range(decompiler, then_expr_start, then_expr_end, base, &then_expr)
                                    && dcmp_eval_stack_expr_range(decompiler, else_expr_start, else_expr_end, base, &else_expr)) {
                                dk_expr *cmp_const = ARENA_ALLOC(decompiler->arena, dk_expr);
                                cmp_const->type = DK_EXPR_CONST;
                                cmp_const->const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
                                dcmp_set_value(cmp_const->const_expr, decompiler->func->consts.data[NG_PARAM3(decompiler->func->insts.data[i + 1])]);

                                dk_expr *cond = dcmp_expr_binop(decompiler, DK_MATH_EQUALS, selector, cmp_const);

                                decompiler->stack.size = base - 1;
                                dcmp_stack_push(&decompiler->stack, dcmp_expr_ternary(decompiler, cond, then_expr, else_expr));
                                i = join;
                                continue;
                            }
                            }
                        }
                    }
                }
            }
        }

        if (op == OP_JUMP_TOPTRUE) {
            int join = i + 1 + dcmp_get_jump_amount(decompiler->func->insts.data[i]);
            dk_expr *left = dcmp_stack_pop(&decompiler->stack);
            int right_start = i + 2;
            (void)emit_instrs_sc(decompiler, right_start, join);
            dk_expr *right = dcmp_stack_pop(&decompiler->stack);
            dcmp_stack_push(&decompiler->stack, dcmp_expr_binop(decompiler, DK_MATH_LOR, left, right));
            i = join;
            continue;
        }

        if (op == OP_JUMP_TOPFALSE) {
            int join = i + 1 + dcmp_get_jump_amount(decompiler->func->insts.data[i]);
            dk_expr *left = dcmp_stack_pop(&decompiler->stack);
            int right_start = i + 2;
            (void)emit_instrs_sc(decompiler, right_start, join);
            dk_expr *right = dcmp_stack_pop(&decompiler->stack);
            dcmp_stack_push(&decompiler->stack, dcmp_expr_binop(decompiler, DK_MATH_LAND, left, right));
            i = join;
            continue;
        }

        if (op == OP_JUMP_FALSE && decompiler->stack.size > 0) {
            int else_start = i + 1 + dcmp_get_jump_amount(decompiler->func->insts.data[i]);
            int jump_idx = else_start - 1;
            if (else_start > i + 1
                    && else_start < end
                    && jump_idx >= i + 1
                    && (decompiler->func->insts.data[jump_idx] & 0x3f) == OP_JUMP) {
                int join = jump_idx + 1 + dcmp_get_jump_amount(decompiler->func->insts.data[jump_idx]);
                int base = decompiler->stack.size - 1;
                dk_expr *cond = dcmp_stack_peek(&decompiler->stack);
                dk_expr *then_expr = 0;
                dk_expr *else_expr = 0;
                if (join <= end
                        && dcmp_eval_stack_expr_range(decompiler, i + 1, jump_idx, base, &then_expr)
                        && dcmp_eval_stack_expr_range(decompiler, else_start, join, base, &else_expr)) {
                    decompiler->stack.size = base;
                    dcmp_stack_push(&decompiler->stack, dcmp_expr_ternary(decompiler, cond, then_expr, else_expr));
                    i = join;
                    continue;
                }
            }
        }

        if (op == OP_POP) {
            if (decompiler->stack.size == 0) {
                i++;
                continue;
            }
            dk_expr *top = dcmp_stack_pop(&decompiler->stack);
            bool is_side_effect_math = top && top->type == DK_EXPR_MATH
                && (top->math_expr->op == DK_MATH_PLUSEQ
                    || top->math_expr->op == DK_MATH_MINUSEQ
                    || top->math_expr->op == DK_MATH_MULEQ
                    || top->math_expr->op == DK_MATH_DIVEQ
                    || top->math_expr->op == DK_MATH_MODEQUALS
                    || top->math_expr->op == DK_MATH_ANDEQUALS
                    || top->math_expr->op == DK_MATH_OREQUALS
                    || top->math_expr->op == DK_MATH_XOREQUALS);

            if (top && (top->type == DK_EXPR_FUNC_CALL || is_side_effect_math)) {
                dcmp_emit_indent(decompiler);
                dcmp_print_expr(top);
                fprintf(stdout, "\n");
            }
            i++;
            continue;
        }

        uint32_t inst = decompiler->func->insts.data[i];
        if (op == OP_STORE_LOCAL && (i + 2) < decompiler->func->insts.count) {
            uint32_t next1 = decompiler->func->insts.data[i + 1];
            uint32_t next2 = decompiler->func->insts.data[i + 2];
            uint32_t slot = NG_PARAM3(inst);
            if (((next1 & 0x3f) == OP_PUSH_LOCAL)
                    && NG_PARAM3(next1) == slot
                    && (((next2 & 0x3f) == OP_ITERATE) || ((next2 & 0x3f) == OP_ITERATEKV))) {
                (void)dcmp_stack_pop(&decompiler->stack);
                i++;
                continue;
            }
        }
        if (op == OP_RETURN && NG_PARAM3(inst) == 0 && i == (int)decompiler->func->insts.count - 1) {
            i++;
            continue;
        }
        dcmp_emit_one(decompiler, inst);
        i++;
    }
    return i;
}

// Collapse a chain of if-headers that all compare the same selector to different
// string constants and share the same body (either then_block for pattern A, or
// else_block for pattern B) into a single OR-condition.
// Returns the collapsed condition and shape via out_cond / out_shape.
static void dcmp_collapse_shared_selector_chain(
        dcmp_decompiler *decompiler,
        dk_expr *cond,
        dcmp_if_shape shape,
        bool *emitted,
        dk_expr **out_cond,
        dcmp_if_shape *out_shape) {
    dk_expr *base_selector = 0;
    ng_string_t base_value = {0};
    bool base_is_eq = false;
    if (!dcmp_expr_is_selector_cmp_string(cond, &base_selector, &base_value, &base_is_eq) || !base_is_eq) {
        *out_cond = cond;
        *out_shape = shape;
        return;
    }
    dcmp_if_shape collapsed = shape;
    // Track the shared body block for pattern B/C matching
    dcmp_basic_block *shared_body = 0;
    for (int guard = 0; guard < 16; guard++) {
        // Pattern A: IF_THEN where then_block is another if-header (same selector, nested body)
        // Pattern B: IF_THEN_ELSE where else_block is an if-header (next in chain)
        // Pattern C: IF_THEN_ELSE where then_block is an if-header (next in chain), body on else side
        bool is_pattern_a = collapsed.kind == IF_THEN && collapsed.then_block
            && dcmp_resolve_elif_header(decompiler, collapsed.then_block)
            && !emitted[dcmp_resolve_elif_header(decompiler, collapsed.then_block)->start];
        bool is_pattern_b = collapsed.kind == IF_THEN_ELSE
            && collapsed.else_block
            && dcmp_is_if_header(collapsed.else_block, &decompiler->func->insts)
            && !emitted[collapsed.else_block->start];
        bool is_pattern_c = collapsed.kind == IF_THEN_ELSE
            && collapsed.then_block
            && dcmp_is_if_header(collapsed.then_block, &decompiler->func->insts)
            && !emitted[collapsed.then_block->start]
            && !is_pattern_b;
        if (!is_pattern_a && !is_pattern_b && !is_pattern_c) {
            break;
        }
        dcmp_basic_block *inner_header = 0;
        if (is_pattern_a) {
            inner_header = dcmp_resolve_elif_header(decompiler, collapsed.then_block);
        } else if (is_pattern_b) {
            inner_header = collapsed.else_block;
        } else {
            inner_header = collapsed.then_block;
        }
        if (!inner_header || emitted[inner_header->start]) {
            break;
        }
        if (dcmp_block_has_side_effect_setup_before_condition(decompiler, inner_header)) {
            break;
        }
        dcmp_if_shape inner = dcmp_classify_if(decompiler, inner_header);
        dk_expr *inner_cond = dcmp_extract_condition(decompiler, inner_header, inner.negate);
        inner_cond = dcmp_simplify_condition(decompiler, inner_cond);
        dk_expr *inner_selector = 0;
        ng_string_t inner_value = {0};
        bool inner_is_eq = false;
        if (!dcmp_expr_is_selector_cmp_string(inner_cond, &inner_selector, &inner_value, &inner_is_eq)) {
            // Try the raw condition (body may be on the other side: extract without negate)
            dk_expr *raw = dcmp_extract_condition(decompiler, inner_header, false);
            raw = dcmp_simplify_condition(decompiler, raw);
            if (!dcmp_expr_is_selector_cmp_string(raw, &inner_selector, &inner_value, &inner_is_eq)) {
                break;
            }
        }
        if (!dcmp_expr_same_selector(base_selector, inner_selector)) {
            break;
        }
        if (base_value.size == inner_value.size
                && memcmp(base_value.data, inner_value.data, base_value.size) == 0) {
            break;
        }
        if (is_pattern_b || is_pattern_c) {
            if (inner.kind != IF_THEN_ELSE) {
                break;
            }
            // Determine the current shared body block
            dcmp_basic_block *cur_body = shared_body;
            if (!cur_body) {
                // First step: determine shared body from the collapsed shape
                if (is_pattern_b) {
                    cur_body = collapsed.then_block; // body is on then side
                } else {
                    cur_body = collapsed.else_block; // body is on else side
                }
            }
            // Check if inner header's then or else matches the shared body
            dk_expr *or_cond = 0;
            dcmp_basic_block *new_next_header = 0; // which side is the next header
            dcmp_basic_block *body_to_check = cur_body;
            if (inner.then_block == body_to_check) {
                // Body is on the then side: inner_cond is the equality condition
                or_cond = inner_cond;
                new_next_header = inner.else_block;
            } else if (inner.else_block == body_to_check) {
                // Body is on the else side: need the == condition (not !=)
                dk_expr *inner_cond_eq = dcmp_extract_condition(decompiler, inner_header, !inner.negate);
                inner_cond_eq = dcmp_simplify_condition(decompiler, inner_cond_eq);
                // Verify it is now a == condition
                dk_expr *check_sel = 0; ng_string_t check_val = {0}; bool check_eq = false;
                if (!dcmp_expr_is_selector_cmp_string(inner_cond_eq, &check_sel, &check_val, &check_eq) || !check_eq) {
                    break;
                }
                or_cond = inner_cond_eq;
                new_next_header = inner.then_block;
            } else {
                break; // inner header's body doesn't match — different group
            }
            shared_body = body_to_check;
            cond = dcmp_expr_binop(decompiler, DK_MATH_LOR, cond, or_cond);
            emitted[inner_header->start] = true;
            // Update collapsed: keep then_block = shared body, else_block = next header to visit
            dcmp_if_shape next = collapsed;
            next.then_block = cur_body;
            next.kind = IF_THEN_ELSE;
            next.else_block = new_next_header;
            next.merge = inner.merge;
            collapsed = next;
            continue;
        }
        cond = dcmp_expr_binop(decompiler, DK_MATH_LOR, cond, inner_cond);
        emitted[inner_header->start] = true;
        collapsed = inner;
    }
    *out_cond = cond;
    *out_shape = collapsed;
}

static void dcmp_emit_if(dcmp_decompiler* decompiler, dcmp_basic_block *header, dcmp_basic_block *stop, bool *emitted) {
    emitted[header->start] = true;

    // condition
    dcmp_if_shape shape = dcmp_classify_if(decompiler, header);

    // Optimize: if (cond) {} else { body } → if (!cond) { body }
    if (shape.kind == IF_THEN_ELSE
            && shape.then_block && shape.else_block
            && dcmp_branch_effectively_empty(decompiler, shape.then_block, shape.merge)) {
        bool genuine = dcmp_is_genuine_else(header, shape.else_block, shape.merge);
        if (genuine && !dcmp_branch_effectively_empty(decompiler, shape.else_block, shape.merge)) {
            shape.negate    = !shape.negate;
            shape.then_block = shape.else_block;
            shape.else_block = NULL;
            shape.kind       = IF_THEN;
        }
    }

    // Symmetric cleanup: if the else arm is empty, keep only the then arm.
    if (shape.kind == IF_THEN_ELSE
            && shape.then_block && shape.else_block
            && dcmp_branch_effectively_empty(decompiler, shape.else_block, shape.merge)) {
        shape.else_block = NULL;
        shape.kind = IF_THEN;
    }

    dk_expr *cond = dcmp_extract_condition(decompiler, header, shape.negate);
    cond = dcmp_simplify_condition(decompiler, cond);
    dcmp_try_recover_nullish_selector_in_condition(decompiler, header, cond);
    dk_expr *chain_selector_fallback = dcmp_condition_selector_candidate(cond);

    if (shape.kind == IF_THEN
            && shape.then_block
            && shape.merge
            && emitted[shape.then_block->start]
            && dcmp_is_if_header(shape.merge, &decompiler->func->insts)
            && !dcmp_expr_has_side_effect(cond)) {
        dk_expr *s1 = 0;
        int32_t v1 = 0;
        int base = decompiler->stack.size;
        dcmp_if_shape next_shape = dcmp_classify_if(decompiler, shape.merge);
        dk_expr *next_cond = dcmp_extract_condition(decompiler, shape.merge, next_shape.negate);
        next_cond = dcmp_simplify_condition(decompiler, next_cond);
        decompiler->stack.size = base;

        dk_expr *s2 = 0;
        int32_t v2 = 0;
        if (dcmp_expr_is_selector_eq_int(cond, &s1, &v1)
                && dcmp_expr_is_selector_eq_int(next_cond, &s2, &v2)
                && dcmp_expr_same_selector(s1, s2)
                && v1 != v2) {
            emitted[header->start] = true;
            emitted[shape.then_block->start] = true;
            if (!emitted[shape.merge->start]) {
                dcmp_emit_block(decompiler, shape.merge, stop, emitted);
            }
            return;
        }
    }

    if (shape.kind == IF_THEN
            && shape.then_block
            && shape.merge
            && emitted[shape.then_block->start]
            && !dcmp_expr_has_side_effect(cond)) {
        dk_expr *s1 = 0;
        int32_t v1 = 0;
        if (dcmp_expr_is_selector_eq_int(cond, &s1, &v1)
                && !dcmp_branch_has_unemitted_nonempty(
                    decompiler, shape.then_block, shape.merge, emitted, 64)
                && !dcmp_branch_has_any_statement_effect(
                    decompiler, shape.then_block, shape.merge, 64)) {
            emitted[header->start] = true;
            emitted[shape.then_block->start] = true;
            if (!emitted[shape.merge->start]) {
                dcmp_emit_block(decompiler, shape.merge, stop, emitted);
            }
            return;
        }
    }

    bool cond_const_truth = false;
    bool cond_is_const = dcmp_eval_const_truth(cond, &cond_const_truth);
    if (cond_is_const && !cond_const_truth && !dcmp_expr_has_side_effect(cond)) {
        if (shape.kind == IF_THEN) {
            emitted[header->start] = true;
            if (shape.then_block) {
                emitted[shape.then_block->start] = true;
            }
            if (shape.merge && !emitted[shape.merge->start]) {
                dcmp_emit_block(decompiler, shape.merge, stop, emitted);
            }
            return;
        }
        if (shape.kind == IF_THEN_ELSE) {
            emitted[header->start] = true;
            if (shape.then_block) {
                emitted[shape.then_block->start] = true;
            }
            if (shape.else_block && !emitted[shape.else_block->start]) {
                dcmp_emit_block(decompiler, shape.else_block, shape.merge ? shape.merge : stop, emitted);
            }
            if (shape.merge && !emitted[shape.merge->start]) {
                dcmp_emit_block(decompiler, shape.merge, stop, emitted);
            }
            return;
        }
    }

    // Same optimization, but based on remaining un-emitted content instead of
    // strict CFG emptiness. This catches selector ladders where an arm has
    // already been consumed by earlier reconstruction passes.
    if (shape.kind == IF_THEN_ELSE
            && shape.then_block && shape.else_block) {
        bool then_has_work = dcmp_branch_has_unemitted_nonempty(
            decompiler, shape.then_block, shape.merge, emitted, 32);
        bool else_has_work = dcmp_branch_has_unemitted_nonempty(
            decompiler, shape.else_block, shape.merge, emitted, 32);
        bool genuine = dcmp_is_genuine_else(header, shape.else_block, shape.merge);
        if (!then_has_work && !dcmp_expr_has_side_effect(cond)) {
            if (genuine && else_has_work) {
                shape.negate = !shape.negate;
                shape.then_block = shape.else_block;
                shape.else_block = NULL;
                shape.kind = IF_THEN;
                cond = dcmp_extract_condition(decompiler, header, shape.negate);
                cond = dcmp_simplify_condition(decompiler, cond);
                dcmp_try_recover_nullish_selector_in_condition(decompiler, header, cond);
                chain_selector_fallback = dcmp_condition_selector_candidate(cond);
            } else if (!genuine) {
                emitted[header->start] = true;
                emitted[shape.then_block->start] = true;
                if (!emitted[shape.else_block->start]) {
                    dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
                }
                return;
            }
        }
        if (!else_has_work) {
            shape.else_block = NULL;
            shape.kind = IF_THEN;
        }
    }

    if (shape.kind == IF_THEN
            && shape.then_block
            && shape.merge
            && (dcmp_branch_effectively_empty(decompiler, shape.then_block, shape.merge)
                || dcmp_branch_effectively_visual_empty(decompiler, shape.then_block, shape.merge)
                || dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
                || !dcmp_branch_has_any_statement_effect(decompiler, shape.then_block, shape.merge, 64)
                || !dcmp_branch_has_unemitted_nonempty(decompiler, shape.then_block, shape.merge, emitted, 32))
            && !dcmp_expr_has_side_effect(cond)) {
        emitted[header->start] = true;
        emitted[shape.then_block->start] = true;
        if (!emitted[shape.merge->start]) {
            dcmp_emit_block(decompiler, shape.merge, stop, emitted);
        }
        return;
    }

    // DISABLED: This rule causes stack underflow in some cases.
    // Empty-arm shape: condition jumps directly to merge with no explicit then block.
    /*
    if (shape.kind == IF_THEN
            && !shape.then_block
            && shape.merge
            && !dcmp_expr_has_side_effect(cond)) {
        emitted[header->start] = true;
        if (!emitted[shape.merge->start]) {
            dcmp_emit_block(decompiler, shape.merge, stop, emitted);
        }
        return;
    }
    */

    // Aggressive empty-then suppression: if the then-block is strictly visually empty
    // (only push/pop/math/jump ops) and has no statement side effects, suppress the if
    // even if the big rule didn't fire. This specifically targets visual-empty branches
    // that don't get caught by the compound rule's unemit check.
    if (shape.kind == IF_THEN
            && shape.then_block
            && shape.merge
            && dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            && !dcmp_branch_has_any_statement_effect(decompiler, shape.then_block, shape.merge, 64)
            && !dcmp_expr_has_side_effect(cond)) {
        emitted[header->start] = true;
        emitted[shape.then_block->start] = true;
        if (!emitted[shape.merge->start]) {
            dcmp_emit_block(decompiler, shape.merge, stop, emitted);
        }
        return;
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.then_block
            && shape.else_block
            && (dcmp_branch_effectively_empty(decompiler, shape.then_block, shape.merge)
                || dcmp_branch_effectively_visual_empty(decompiler, shape.then_block, shape.merge)
                || dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
                || !dcmp_branch_has_any_statement_effect(decompiler, shape.then_block, shape.merge, 64)
                || !dcmp_branch_has_unemitted_nonempty(decompiler, shape.then_block, shape.merge, emitted, 32))
            && !dcmp_is_genuine_else(header, shape.else_block, shape.merge)
            && !dcmp_expr_has_side_effect(cond)) {
        emitted[header->start] = true;
        emitted[shape.then_block->start] = true;
        if (!emitted[shape.else_block->start]) {
            dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
        }
        return;
    }

    // Safe selector ladder fold for empty arm:
    // if (x == A) { } else if (x == B) ...  => emit only the else-if side.
    // This preserves behavior because x==A implies x!=B for distinct constants.
    if (shape.kind == IF_THEN_ELSE
            && shape.then_block
            && shape.else_block
            && dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            && dcmp_is_if_header(shape.else_block, &decompiler->func->insts)
            && !dcmp_expr_has_side_effect(cond)
            && !emitted[shape.else_block->start]) {
        dk_expr *s1 = 0;
        int32_t v1 = 0;
        if (dcmp_expr_is_selector_eq_int(cond, &s1, &v1)) {
            int base = decompiler->stack.size;
            dcmp_if_shape else_shape = dcmp_classify_if(decompiler, shape.else_block);
            dk_expr *else_cond = dcmp_extract_condition(decompiler, shape.else_block, else_shape.negate);
            else_cond = dcmp_simplify_condition(decompiler, else_cond);
            decompiler->stack.size = base;

            dk_expr *s2 = 0;
            int32_t v2 = 0;
            if (dcmp_expr_is_selector_eq_int(else_cond, &s2, &v2)
                    && dcmp_expr_same_selector(s1, s2)
                    && v1 != v2
                    && !dcmp_expr_has_side_effect(else_cond)) {
                emitted[header->start] = true;
                emitted[shape.then_block->start] = true;
                if (!emitted[shape.else_block->start]) {
                    dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
                }
                return;
            }
        }
    }

    // Skip no-op ladder arm: if (x == A) { } followed by if (x == B) ...
    if (shape.kind == IF_THEN
            && shape.then_block
            && shape.merge
            && dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            && dcmp_is_if_header(shape.merge, &decompiler->func->insts)
            && !dcmp_expr_has_side_effect(cond)
            && !emitted[shape.merge->start]) {
        dk_expr *s1 = 0;
        int32_t v1 = 0;
        if (dcmp_expr_is_selector_eq_int(cond, &s1, &v1)) {
            int base = decompiler->stack.size;
            dcmp_if_shape next_shape = dcmp_classify_if(decompiler, shape.merge);
            dk_expr *next_cond = dcmp_extract_condition(decompiler, shape.merge, next_shape.negate);
            next_cond = dcmp_simplify_condition(decompiler, next_cond);
            decompiler->stack.size = base;

            dk_expr *s2 = 0;
            int32_t v2 = 0;
            if (dcmp_expr_is_selector_eq_int(next_cond, &s2, &v2)
                    && dcmp_expr_same_selector(s1, s2)
                    && v1 != v2) {
                emitted[header->start] = true;
                emitted[shape.then_block->start] = true;
                if (!emitted[shape.merge->start]) {
                    dcmp_emit_block(decompiler, shape.merge, stop, emitted);
                }
                return;
            }
        }
    }

    if (shape.kind == IF_THEN
            && shape.then_block
            && !shape.merge) {
        dcmp_basic_block *then_stop = shape.else_block ? shape.else_block : stop;
        bool then_visually_empty = dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            || (then_stop
                ? dcmp_branch_effectively_visual_empty(decompiler, shape.then_block, then_stop)
                : false);
        bool then_has_effect = then_stop
            ? dcmp_branch_has_statement_effect(decompiler, shape.then_block, then_stop)
            : dcmp_block_has_statement_effect(decompiler, shape.then_block);
        dk_expr *sel_eq = 0;
        int32_t sel_val = 0;
        bool cond_safe_selector_eq = dcmp_expr_is_selector_eq_int(cond, &sel_eq, &sel_val);
        if ((then_visually_empty || !then_has_effect)
                && (!dcmp_expr_has_side_effect(cond) || cond_safe_selector_eq)) {
            emitted[header->start] = true;
            emitted[shape.then_block->start] = true;
            if (shape.else_block && !emitted[shape.else_block->start]) {
                dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
            }
            return;
        }
    }

    // Detect short-circuit OR pattern: if (!X) { POP; push default } [merge]
    // Bytecode: header ends DUP_TOP+JUMP_TRUE; then-block is POP+pure-value.
    // Reconstruct as: X || default  (pushed onto stack for merge to consume)
    if (shape.kind == IF_THEN
            && shape.negate
            && shape.then_block
            && shape.merge
            && !emitted[shape.then_block->start]
            && !dcmp_expr_has_side_effect(cond)
            && cond
            && cond->type == DK_EXPR_MATH
            && cond->math_expr
            && cond->math_expr->op == DK_MATH_NOT
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge
            && shape.merge->start < shape.merge->end) {
        uint32_t merge_op = decompiler->func->insts.data[shape.merge->start] & 0x3f;
        if (merge_op != OP_STORE_LOCAL
                && merge_op != OP_SET_LOCAL
                && merge_op != OP_STORE_INDEXED
                && merge_op != OP_STORE_VAR
                && merge_op != OP_STORE_ROOT
                && merge_op != OP_STORE_UPVAR
                && merge_op != OP_CALL
                && merge_op != OP_FCALL) {
            goto no_short_circuit_or;
        }
        uint32_t ts = shape.then_block->start;
        uint32_t te = shape.then_block->end;
        if (ts < te && (decompiler->func->insts.data[ts] & 0x3f) == OP_POP) {
            dcmp_basic_block default_block = *shape.then_block;
            default_block.start = ts + 1;
            if (dcmp_block_is_pure_selector_expr(decompiler, &default_block)) {
                dk_expr *default_expr = 0;
                int base = decompiler->stack.size;
                if (dcmp_extract_block_expr(decompiler, &default_block, &default_expr)
                        && default_expr) {
                    // cond is !X; extract X as the OR left operand
                    dk_expr *selector_expr = 0;
                    if (cond->type == DK_EXPR_MATH && cond->math_expr
                            && cond->math_expr->op == DK_MATH_NOT) {
                        selector_expr = cond->math_expr->left;
                    }
                    if (selector_expr) {
                        dcmp_stack_push(&decompiler->stack,
                            dcmp_expr_binop(decompiler, DK_MATH_LOR, selector_expr, default_expr));
                        emitted[shape.then_block->start] = true;
                        if (!emitted[shape.merge->start]) {
                            dcmp_emit_block(decompiler, shape.merge, stop, emitted);
                        }
                        return;
                    }
                }
                decompiler->stack.size = base;
            }
        }
    }
no_short_circuit_or:

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && dcmp_is_value_return_block(decompiler, shape.merge)
            && shape.then_block
            && shape.else_block) {
        int base = decompiler->stack.size;
        dk_expr *then_expr = dcmp_extract_cfg_expr(decompiler, shape.then_block);
        decompiler->stack.size = base;
        dk_expr *else_expr = dcmp_extract_cfg_expr(decompiler, shape.else_block);
        decompiler->stack.size = base;
        if (then_expr && else_expr) {
            emitted[shape.then_block->start] = true;
            emitted[shape.else_block->start] = true;
            emitted[shape.merge->start] = true;
            dcmp_emit_indent(decompiler);
            fprintf(stdout, "return ");
            dcmp_print_expr(dcmp_expr_ternary(decompiler, cond, then_expr, else_expr));
            fprintf(stdout, "\n");
            return;
        }
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && dcmp_is_value_return_block(decompiler, shape.merge)
            && shape.then_block
            && shape.else_block
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge
            && dcmp_is_if_header(shape.else_block, &decompiler->func->insts)) {
        dcmp_if_shape inner = dcmp_classify_if(decompiler, shape.else_block);
        if (inner.merge == shape.merge) {
            dk_expr *then_expr = 0;
            dk_expr *else_expr = 0;
            int base = decompiler->stack.size;
            if (dcmp_extract_selector_arm_expr(decompiler, shape.then_block, shape.merge, &then_expr)) {
                else_expr = dcmp_extract_cfg_expr(decompiler, shape.else_block);
            }
            decompiler->stack.size = base;
            if (then_expr && else_expr) {
                emitted[shape.then_block->start] = true;
                emitted[shape.else_block->start] = true;
                if (inner.then_block) {
                    emitted[inner.then_block->start] = true;
                }
                dcmp_emit_indent(decompiler);
                fprintf(stdout, "return ");
                dcmp_print_expr(dcmp_expr_ternary(decompiler, cond, then_expr, else_expr));
                fprintf(stdout, "\n");
                if (!emitted[shape.merge->start]) {
                    emitted[shape.merge->start] = true;
                }
                return;
            }
        }
    }

    // Collapse shared-selector chains (pattern A and B) into OR conditions
    dcmp_collapse_shared_selector_chain(decompiler, cond, shape, emitted, &cond, &shape);

    bool then_returns = shape.then_block && dcmp_block_always_exits(shape.then_block, &decompiler->func->insts);
    bool else_returns = shape.else_block && dcmp_block_always_exits(shape.else_block, &decompiler->func->insts);

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && shape.then_block
            && shape.else_block
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge
            && dcmp_is_if_header(shape.else_block, &decompiler->func->insts)
            && decompiler->stack.size > 0) {
        int32_t v1 = 0;
        int32_t v2 = 0;
        dcmp_if_shape inner = dcmp_classify_if(decompiler, shape.else_block);
        if (inner.kind == IF_THEN
                && inner.merge == shape.merge
                && inner.then_block
                && dcmp_header_selector_eq_int_const(decompiler, header, &v1)
                && dcmp_header_selector_eq_int_const(decompiler, shape.else_block, &v2)
                && v1 != v2) {
            dk_expr *then_expr = 0;
            dk_expr *else_expr = 0;
            if (dcmp_extract_selector_arm_expr(decompiler, shape.then_block, shape.merge, &then_expr)
                    && dcmp_extract_selector_arm_expr(decompiler, inner.then_block, shape.merge, &else_expr)) {
                dk_expr *selector = dcmp_stack_peek(&decompiler->stack);
                dk_expr *cmp_const = ARENA_ALLOC(decompiler->arena, dk_expr);
                cmp_const->type = DK_EXPR_CONST;
                cmp_const->const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
                cmp_const->const_expr->type = DK_CONST_INT;
                cmp_const->const_expr->int_value = v1;
                dk_expr *selector_cond = dcmp_expr_binop(decompiler, DK_MATH_EQUALS, selector, cmp_const);

                emitted[shape.then_block->start] = true;
                emitted[shape.else_block->start] = true;
                emitted[inner.then_block->start] = true;

                while (decompiler->stack.size > 0) {
                    dk_expr *top = dcmp_stack_peek(&decompiler->stack);
                    if (!dcmp_expr_same_selector(top, selector)) {
                        break;
                    }
                    (void)dcmp_stack_pop(&decompiler->stack);
                }

                dcmp_stack_push(&decompiler->stack, dcmp_expr_ternary(decompiler, selector_cond, then_expr, else_expr));
                if (!emitted[shape.merge->start]) {
                    dcmp_emit_block(decompiler, shape.merge, stop, emitted);
                }
                return;
            }
        }
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && shape.then_block
            && shape.else_block) {
        uint32_t then_slot = 0;
        uint32_t else_slot = 0;
        ng_value_t then_val = {0};
        ng_value_t else_val = {0};
        bool then_ok = dcmp_block_set_local_const_to_merge(decompiler, shape.then_block, shape.merge, &then_slot, &then_val);
        bool else_ok = dcmp_block_set_local_const_to_merge(decompiler, shape.else_block, shape.merge, &else_slot, &else_val);
        if (then_ok
            && else_ok
                && then_slot == else_slot) {
            uint32_t slot = then_slot;
            ng_string_t slot_name = dcmp_local_slot_name(decompiler, slot);

            dcmp_emit_indent(decompiler);
            fprintf(stdout, "%s%.*s = ", dcmp_local_needs_decl(decompiler, slot) ? "local " : "", (int)slot_name.size, slot_name.data);
            dcmp_print_expr(cond);
            fprintf(stdout, " ? ");
            dcmp_print_literal(then_val);
            fprintf(stdout, " : ");
            dcmp_print_literal(else_val);
            fprintf(stdout, "\n");

            emitted[shape.then_block->start] = true;
            emitted[shape.else_block->start] = true;
            emitted[header->start] = true;
            if (!emitted[shape.merge->start]) {
                dcmp_emit_block(decompiler, shape.merge, stop, emitted);
            }
            return;
        }
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && shape.then_block
            && shape.else_block
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge
            && stbds_arrlenu(shape.else_block->successors) == 1
            && shape.else_block->successors[0] == shape.merge
            && dcmp_block_is_pure_selector_expr(decompiler, shape.then_block)
            && dcmp_block_is_pure_selector_expr(decompiler, shape.else_block)) {
        dk_expr *then_expr = 0;
        dk_expr *else_expr = 0;
        bool then_ok = dcmp_extract_block_expr(decompiler, shape.then_block, &then_expr);
        bool else_ok = false;
        if (then_ok) {
            else_ok = dcmp_extract_block_expr(decompiler, shape.else_block, &else_expr);
        }
        if (then_ok && else_ok) {
            emitted[header->start] = true;
            emitted[shape.then_block->start] = true;
            emitted[shape.else_block->start] = true;
            dcmp_stack_push(&decompiler->stack, dcmp_expr_ternary(decompiler, cond, then_expr, else_expr));
            if (!emitted[shape.merge->start]) {
                dcmp_emit_block(decompiler, shape.merge, stop, emitted);
            }
            return;
        }
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.merge
            && shape.then_block
            && shape.else_block
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge
            && dcmp_is_if_header(shape.else_block, &decompiler->func->insts)
            && !dcmp_block_has_side_effect_setup_before_condition(decompiler, shape.else_block)
            && !emitted[shape.else_block->start]) {
        dcmp_if_shape inner = dcmp_classify_if(decompiler, shape.else_block);
        if (inner.kind == IF_THEN
                && inner.merge == shape.merge
                && inner.then_block
                && stbds_arrlenu(inner.then_block->successors) == 1
                && inner.then_block->successors[0] == shape.merge) {
            dk_expr *inner_cond = dcmp_extract_condition(decompiler, shape.else_block, inner.negate);
            inner_cond = dcmp_simplify_condition(decompiler, inner_cond);
            dk_expr *inner_cond_raw = dcmp_extract_condition(decompiler, shape.else_block, false);
            inner_cond_raw = dcmp_simplify_condition(decompiler, inner_cond_raw);

            dk_expr *s1 = 0;
            dk_expr *s2 = 0;
            int32_t v1 = 0;
            int32_t v2 = 0;
            bool outer_ok = dcmp_expr_is_selector_eq_int(cond, &s1, &v1);
            bool inner_ok = false;
            if (outer_ok && dcmp_expr_is_selector_eq_int(inner_cond, &s2, &v2)
                    && dcmp_expr_same_selector(s1, s2)) {
                inner_ok = true;
            } else if (outer_ok && dcmp_expr_is_selector_eq_int(inner_cond_raw, &s2, &v2)
                    && dcmp_expr_same_selector(s1, s2)) {
                inner_ok = true;
            } else if (outer_ok && dcmp_header_dup_top_eq_int_const(decompiler, shape.else_block, &v2)) {
                s2 = s1;
                inner_ok = true;
            }

            if (outer_ok && inner_ok && v1 != v2) {
                dk_expr *then_expr = 0;
                dk_expr *else_expr = 0;
                if (dcmp_extract_selector_arm_expr(decompiler, shape.then_block, shape.merge, &then_expr)
                        && dcmp_extract_selector_arm_expr(decompiler, inner.then_block, shape.merge, &else_expr)) {
                    emitted[shape.then_block->start] = true;
                    emitted[shape.else_block->start] = true;
                    emitted[inner.then_block->start] = true;

                    int removed = 0;
                    while (decompiler->stack.size > 0 && removed < 2) {
                        dk_expr *top = dcmp_stack_peek(&decompiler->stack);
                        if (!dcmp_expr_same_selector(top, s1)) {
                            break;
                        }
                        (void)dcmp_stack_pop(&decompiler->stack);
                        removed++;
                    }

                    dcmp_stack_push(&decompiler->stack, dcmp_expr_ternary(decompiler, cond, then_expr, else_expr));
                    if (!emitted[shape.merge->start]) {
                        dcmp_emit_block(decompiler, shape.merge, stop, emitted);
                    }
                    return;
                }
            }
        }
    }

    // Fast-path: structurally empty then-arm that immediately rejoins merge.
    if (shape.kind == IF_THEN
            && shape.then_block
            && shape.merge
            && !dcmp_expr_has_side_effect(cond)
            && dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            && stbds_arrlenu(shape.then_block->successors) == 1
            && shape.then_block->successors[0] == shape.merge) {
        emitted[header->start] = true;
        emitted[shape.then_block->start] = true;
        if (!emitted[shape.merge->start]) {
            dcmp_emit_block(decompiler, shape.merge, stop, emitted);
        }
        return;
    }

    // Loop guard: empty true-arm that returns to loop stop should be a continue.
    if (shape.kind == IF_THEN
            && shape.then_block
            && stop
            && dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            && dcmp_branch_linear_reaches(shape.then_block, stop, 96)) {
        emitted[header->start] = true;
        emitted[shape.then_block->start] = true;
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "if (");
        dcmp_print_expr(cond);
        fprintf(stdout, ") {\n");
        decompiler->indent++;
        dcmp_emit_line(decompiler, "continue");
        decompiler->indent--;
        dcmp_emit_line(decompiler, "}");
        if (shape.merge && shape.merge != stop && !emitted[shape.merge->start]) {
            dcmp_emit_block(decompiler, shape.merge, stop, emitted);
        }
        return;
    }

    if (shape.kind == IF_THEN_ELSE
            && shape.then_block
            && shape.else_block
            && stop
            && dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            && dcmp_branch_linear_reaches(shape.then_block, stop, 96)
            && !emitted[shape.else_block->start]) {
        emitted[header->start] = true;
        emitted[shape.then_block->start] = true;
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "if (");
        dcmp_print_expr(cond);
        fprintf(stdout, ") {\n");
        decompiler->indent++;
        dcmp_emit_line(decompiler, "continue");
        decompiler->indent--;
        dcmp_emit_line(decompiler, "}");
        dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
        return;
    }

    if (shape.kind == IF_THEN
            && shape.then_block
            && !dcmp_expr_has_side_effect(cond)) {
        dcmp_basic_block *then_stop = shape.merge ? shape.merge : stop;
        bool then_no_work = dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            || (then_stop && dcmp_branch_effectively_visual_empty(decompiler, shape.then_block, then_stop))
            || !dcmp_branch_has_any_statement_effect(decompiler, shape.then_block, then_stop, 96)
            || !dcmp_branch_has_unemitted_nonempty(decompiler, shape.then_block, then_stop, emitted, 96);
        if (then_no_work) {
            emitted[header->start] = true;
            emitted[shape.then_block->start] = true;
            if (shape.merge && !emitted[shape.merge->start]) {
                dcmp_emit_block(decompiler, shape.merge, stop, emitted);
            }
            return;
        }
    }

    // Final guard for no-merge selector ladders with empty then-arm:
    // if (x == A) { } else if (x == B) ...  and no explicit merge.
    if (shape.kind == IF_THEN_ELSE
            && !shape.merge
            && shape.then_block
            && shape.else_block
            && dcmp_block_is_visual_empty_branch(decompiler, shape.then_block)
            && dcmp_is_if_header(shape.else_block, &decompiler->func->insts)
            && !dcmp_expr_has_side_effect(cond)
            && !emitted[shape.else_block->start]) {
        dk_expr *s1 = 0;
        int32_t v1 = 0;
        if (dcmp_expr_is_selector_eq_int(cond, &s1, &v1)) {
            int base = decompiler->stack.size;
            dcmp_if_shape else_shape = dcmp_classify_if(decompiler, shape.else_block);
            dk_expr *else_cond = dcmp_extract_condition(decompiler, shape.else_block, else_shape.negate);
            else_cond = dcmp_simplify_condition(decompiler, else_cond);
            decompiler->stack.size = base;

            dk_expr *s2 = 0;
            int32_t v2 = 0;
            if (dcmp_expr_is_selector_eq_int(else_cond, &s2, &v2)
                    && dcmp_expr_same_selector(s1, s2)
                    && v1 != v2
                    && !dcmp_expr_has_side_effect(else_cond)) {
                emitted[header->start] = true;
                emitted[shape.then_block->start] = true;
                dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
                return;
            }
        }
    }

    dcmp_emit_indent(decompiler);
    fprintf(stdout, "if (");
    dcmp_print_expr(cond);
    fprintf(stdout, ") {\n");

    if (shape.kind == IF_THEN_ELSE
            && dcmp_is_value_return_block(decompiler, shape.merge)
            && shape.then_block
            && shape.else_block
            && stbds_arrlenu(shape.then_block->successors) <= 1
            && stbds_arrlenu(shape.else_block->successors) <= 1) {
        decompiler->indent++;
        emitted[shape.then_block->start] = true;
        emit_instrs_sc(decompiler, shape.then_block->start, shape.then_block->end);
        if (decompiler->stack.size > 0) {
            dk_expr *then_expr = dcmp_stack_pop(&decompiler->stack);
            dcmp_emit_indent(decompiler);
            fprintf(stdout, "return ");
            dcmp_print_expr(then_expr);
            fprintf(stdout, "\n");
        }
        decompiler->indent--;

        dcmp_emit_line(decompiler, "} else {");
        decompiler->indent++;
        emitted[shape.else_block->start] = true;
        emit_instrs_sc(decompiler, shape.else_block->start, shape.else_block->end);
        if (decompiler->stack.size > 0) {
            dk_expr *else_expr = dcmp_stack_pop(&decompiler->stack);
            dcmp_emit_indent(decompiler);
            fprintf(stdout, "return ");
            dcmp_print_expr(else_expr);
            fprintf(stdout, "\n");
        }
        decompiler->indent--;
        dcmp_emit_line(decompiler, "}");

        emitted[shape.merge->start] = true;
        if (shape.merge && stbds_arrlenu(shape.merge->successors) == 1) {
            dcmp_basic_block *next = shape.merge->successors[0];
            if (next && !emitted[next->start]) {
                dcmp_emit_block(decompiler, next, stop, emitted);
            }
        }
        return;
    }

    // body
    decompiler->indent++;
    if (!shape.merge) {
        if (shape.kind == IF_THEN_ELSE
                && shape.then_block
                && shape.else_block
                && then_returns
                && else_returns) {
            dcmp_emit_block(decompiler, shape.then_block, stop, emitted);
            decompiler->indent--;
            if (!dcmp_block_is_empty_branch(decompiler, shape.else_block)
                    && !emitted[shape.else_block->start]) {
                dcmp_emit_line(decompiler, "} else {");
                decompiler->indent++;
                dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
                decompiler->indent--;
            }
            dcmp_emit_line(decompiler, "}");
            return;
        }

        if (shape.kind == IF_THEN_ELSE
                && shape.then_block
                && shape.else_block
                && then_returns != else_returns) {
            dcmp_emit_block(decompiler, shape.then_block, stop, emitted);
            decompiler->indent--;

            if (!dcmp_block_is_empty_branch(decompiler, shape.else_block)
                    && !emitted[shape.else_block->start]) {
                dcmp_emit_line(decompiler, "} else {");
                decompiler->indent++;
                dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
                decompiler->indent--;
            }

            dcmp_emit_line(decompiler, "}");
            return;
        }

        /*
         * Pas de merge réel — toutes les branches finissent par RETURN.
         * Émettre le then jusqu'à stop, puis fermer et
         * traiter l'else comme suite indépendante.
         */
        dcmp_basic_block *then_stop = shape.else_block;
        dcmp_emit_block(decompiler, shape.then_block, then_stop, emitted);
        decompiler->indent--;
        dcmp_emit_line(decompiler, "}");

        /* L'else est un if indépendant ou la suite — pas de "} else {" */
        if (shape.else_block && !emitted[shape.else_block->start]) {
            bool genuine = dcmp_is_genuine_else(header, shape.else_block, shape.merge);

             // fprintf(stderr, "No merge: is_genuine_else B%d → else=B%d : %d\n",
             //    header->start, shape.else_block->start,
             //    genuine);
            if (!genuine) {
                /* If indépendant */
                dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
            } else if (dcmp_is_if_header(shape.else_block, &decompiler->func->insts)
                       && !emitted[shape.else_block->start]) {
                /* Chaîne de if — émettre directement sans else if */
                dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
            } else {
                /* Bloc simple après le if */
                dcmp_emit_block(decompiler, shape.else_block, stop, emitted);
            }
        }
        return;
    }

    dcmp_basic_block *then_emit_stop = shape.merge;
    if (shape.kind == IF_THEN_ELSE && shape.else_block) {
        // Prevent then-arm traversal from bleeding into else/else-if headers
        // when merge detection is too broad for selector-style chains.
        then_emit_stop = shape.else_block;
    }

    if (then_returns) {
        dcmp_emit_block(decompiler, shape.then_block, then_emit_stop, emitted);
        decompiler->indent--;
        dcmp_emit_line(decompiler, "}");
        
        if (shape.merge && !emitted[shape.merge->start])
            dcmp_emit_block(decompiler, shape.merge, stop, emitted);
        return;
    }

    dcmp_emit_block(decompiler, shape.then_block, then_emit_stop, emitted);
    decompiler->indent--;

    // 4. Emit else body if any
    if (shape.kind == IF_THEN_ELSE && shape.else_block) {
        bool genuine = dcmp_is_genuine_else(header, shape.else_block, shape.merge);

        // fprintf(stderr, "is_genuine_else B%d → else=B%d : %d\n",
        // header->start, shape.else_block->start,
        // genuine);

        dcmp_basic_block *elif_header = genuine ? dcmp_resolve_elif_header(decompiler, shape.else_block) : 0;
        if (elif_header
            && !dcmp_block_has_side_effect_setup_before_condition(decompiler, elif_header)
            && !emitted[elif_header->start]) {
            /* elif — apply shared-selector collapse to this header too */
            dcmp_if_shape inner = dcmp_classify_if(decompiler, elif_header);
            dk_expr *ic = dcmp_extract_condition(decompiler, elif_header, inner.negate);
            ic = dcmp_simplify_condition(decompiler, ic);
            dcmp_try_recover_nullish_selector_in_condition(decompiler, elif_header, ic);
            if (dcmp_condition_has_single_nullish_side(ic) && chain_selector_fallback) {
                dcmp_condition_replace_nullish_side(ic, chain_selector_fallback);
            }
            emitted[elif_header->start] = true;
            dcmp_collapse_shared_selector_chain(decompiler, ic, inner, emitted, &ic, &inner);
            if (inner.kind == IF_THEN
                    && inner.merge
                    && dcmp_is_if_header(inner.merge, &decompiler->func->insts)) {
                inner.kind = IF_THEN_ELSE;
                inner.else_block = inner.merge;
            }
            bool inner_then_no_work = inner.then_block
                && (dcmp_branch_effectively_empty(decompiler, inner.then_block, inner.merge)
                    || dcmp_branch_effectively_visual_empty(decompiler, inner.then_block, inner.merge)
                    || dcmp_block_is_visual_empty_branch(decompiler, inner.then_block)
                    || !dcmp_branch_has_any_statement_effect(decompiler, inner.then_block, inner.merge, 64)
                    || emitted[inner.then_block->start]
                    || !dcmp_branch_has_unemitted_nonempty(decompiler, inner.then_block, inner.merge, emitted, 32));
            bool skip_inner_elif = !dcmp_expr_has_side_effect(ic)
                && ((inner.kind == IF_THEN_ELSE && inner.then_block && inner.else_block && inner_then_no_work)
                    || (inner.kind == IF_THEN && (!inner.then_block || inner_then_no_work)));
            bool ic_const = false;
            if (dcmp_eval_const_truth(ic, &ic_const) && !ic_const) {
                skip_inner_elif = true;
            }
            if (!skip_inner_elif) {
                dcmp_emit_indent(decompiler);
                printf("} else if (");
                dcmp_print_expr(ic);
                printf(") {\n");
                decompiler->indent++;
                dcmp_basic_block *inner_then_stop = inner.merge ? inner.merge : inner.else_block;
                dcmp_emit_block(decompiler, inner.then_block, inner_then_stop, emitted);
                decompiler->indent--;
            }
            /* Continue chained else-if through wrapped else blocks when possible. */
            dcmp_basic_block *chain_header = elif_header;
            dcmp_if_shape chain = inner;
            while (chain.kind == IF_THEN_ELSE && chain.else_block
                    && dcmp_is_genuine_else(chain_header, chain.else_block, chain.merge)) {
                dcmp_basic_block *next_elif = dcmp_resolve_elif_header(decompiler, chain.else_block);
                if (!next_elif || emitted[next_elif->start]) {
                    break;
                }
                if (dcmp_block_has_side_effect_setup_before_condition(decompiler, next_elif)) {
                    break;
                }
                dcmp_if_shape next_shape = dcmp_classify_if(decompiler, next_elif);
                dk_expr *next_cond = dcmp_extract_condition(decompiler, next_elif, next_shape.negate);
                next_cond = dcmp_simplify_condition(decompiler, next_cond);
                dcmp_try_recover_nullish_selector_in_condition(decompiler, next_elif, next_cond);
                if (dcmp_condition_has_single_nullish_side(next_cond) && chain_selector_fallback) {
                    dcmp_condition_replace_nullish_side(next_cond, chain_selector_fallback);
                }
                emitted[next_elif->start] = true;
                dcmp_collapse_shared_selector_chain(decompiler, next_cond, next_shape, emitted, &next_cond, &next_shape);
                if (next_shape.kind == IF_THEN
                        && next_shape.merge
                        && dcmp_is_if_header(next_shape.merge, &decompiler->func->insts)) {
                    next_shape.kind = IF_THEN_ELSE;
                    next_shape.else_block = next_shape.merge;
                }

                bool next_then_no_work = next_shape.then_block
                    && (dcmp_branch_effectively_empty(decompiler, next_shape.then_block, next_shape.merge)
                        || dcmp_branch_effectively_visual_empty(decompiler, next_shape.then_block, next_shape.merge)
                        || dcmp_block_is_visual_empty_branch(decompiler, next_shape.then_block)
                        || !dcmp_branch_has_any_statement_effect(decompiler, next_shape.then_block, next_shape.merge, 64)
                        || emitted[next_shape.then_block->start]
                        || !dcmp_branch_has_unemitted_nonempty(decompiler, next_shape.then_block, next_shape.merge, emitted, 32));
                bool skip_next_elif = !dcmp_expr_has_side_effect(next_cond)
                    && ((next_shape.kind == IF_THEN_ELSE && next_shape.then_block && next_shape.else_block && next_then_no_work)
                        || (next_shape.kind == IF_THEN && (!next_shape.then_block || next_then_no_work)));
                bool next_const = false;
                if (dcmp_eval_const_truth(next_cond, &next_const) && !next_const) {
                    skip_next_elif = true;
                }

                if (skip_next_elif) {
                    chain_header = next_elif;
                    chain = next_shape;
                    continue;
                }

                dcmp_emit_indent(decompiler);
                printf("} else if (");
                dcmp_print_expr(next_cond);
                printf(") {\n");

                decompiler->indent++;
                dcmp_basic_block *next_then_stop = next_shape.merge ? next_shape.merge : next_shape.else_block;
                dcmp_emit_block(decompiler, next_shape.then_block, next_then_stop, emitted);
                decompiler->indent--;

                chain_header = next_elif;
                chain = next_shape;
            }

                if (chain.kind == IF_THEN_ELSE && chain.else_block
                    && dcmp_is_genuine_else(chain_header, chain.else_block, chain.merge)
                    && dcmp_branch_has_unemitted_nonempty(decompiler, chain.else_block, chain.merge, emitted, 32)
                    && !emitted[chain.else_block->start]) {
                dcmp_emit_line(decompiler, "} else {");
                decompiler->indent++;
                dcmp_emit_block(decompiler, chain.else_block, chain.merge, emitted);
                decompiler->indent--;
            }

        } else if (genuine) {
            /* else normal — skip empty/already-emitted else blocks */
            if (dcmp_branch_has_unemitted_nonempty(decompiler, shape.else_block, shape.merge, emitted, 32)
                    && !emitted[shape.else_block->start]) {
                dcmp_emit_line(decompiler, "} else {");
                decompiler->indent++;
                dcmp_emit_block(decompiler, shape.else_block, shape.merge, emitted);
                decompiler->indent--;
            }
        }
        /* ★ Si !genuine : rien — pas de else, juste fermer le if */
    }

    dcmp_emit_line(decompiler, "}");

    // 6. Continue after merge
    if (shape.merge && !emitted[shape.merge->start])
        dcmp_emit_block(decompiler, shape.merge, stop, emitted);
}

static int find_condition_start(const dcmp_basic_block* header,
                                 const dink_insts_t *instrs) {
    int last  = header->end - 1;
    int depth = 1;
    int i     = last - 1;

    while (i >= header->start) {
        uint32_t op = instrs->data[i] & 0x3f;

        int pushes = 0, pops = 0;
        switch (op) {
            case OP_PUSH_CONST:
            case OP_PUSH_VAR:
            case OP_PUSH_LOCAL:
            case OP_PUSH_NULL:
            case OP_PUSH_GLOBAL:
            case OP_PUSH_UPVAR:
            case OP_PUSH_UPVARREF:
            case OP_PUSH_LOCALREF:
            case OP_PUSH_VARREF:
            case OP_PUSH_GLOBALREF:
            case OP_DUP_TOP:
                pushes = 1; pops = 0; break;
            case OP_FCALL:
                pushes = 1; pops = 1 + dcmp_get_jump_amount(instrs->data[i]); break;
            case OP_CALL:
                pushes = 1; pops = 1 + dcmp_get_jump_amount(instrs->data[i]); break;
            case OP_MATH:
            case OP_INDEX:
                pushes = 1; pops = 2; break;
            case OP_JUMP_TOPTRUE:
            case OP_JUMP_TOPFALSE:
                /*
                 * Court-circuit — consomme 1 valeur (la gauche)
                 * et en produit 1 (le résultat).
                 * La valeur droite est évaluée dans le saut.
                 * depth ne change pas net.
                 */
                pushes = 1; pops = 1; break;
            case OP_POP:
                /*
                 * ★ POP dans un court-circuit ne signifie pas
                 * "fin de la condition" — vérifier si l'instruction
                 * AVANT est un JUMP_TOPTRUE/TOPFALSE.
                 */
                if (i > header->start) {
                    uint32_t prev = instrs->data[i - 1] & 0x3f;
                    if (prev == OP_JUMP_TOPTRUE
                            || prev == OP_JUMP_TOPFALSE) {
                        /* Fait partie du court-circuit → continuer */
                        pushes = 0; pops = 1; break;
                    }
                }
                /* POP isolé → frontière */
                return i + 1;
            default:
                return i + 1;
        }

        depth = depth - pushes + pops;

        /*
         * ★ Ne pas s'arrêter à depth=0 si on vient de traiter
         * un JUMP_TOPTRUE/TOPFALSE — la condition continue.
         */
        if (depth <= 0) {
            /* Vérifier si on est au milieu d'un court-circuit */
            if (op == OP_JUMP_TOPTRUE || op == OP_JUMP_TOPFALSE) {
                depth = 1;  /* réinitialiser pour la partie gauche */
            } else {
                break;
            }
        }

        i--;
    }

    return i + 1;
}

static bool dcmp_block_has_side_effect_setup_before_condition(
        dcmp_decompiler *decompiler,
        const dcmp_basic_block *header) {
    if (!decompiler || !header || header->end <= header->start) {
        return false;
    }
    int cond_start = find_condition_start(header, &decompiler->func->insts);
    if (cond_start <= (int)header->start) {
        return false;
    }
    for (int i = (int)header->start; i < cond_start; i++) {
        uint32_t op = decompiler->func->insts.data[i] & 0x3f;
        if (op == OP_STORE_LOCAL || op == OP_SET_LOCAL || op == OP_STORE_INDEXED
                || op == OP_STORE_VAR || op == OP_STORE_ROOT || op == OP_STORE_UPVAR
                || op == OP_CALL || op == OP_FCALL) {
            return true;
        }
    }
    return false;
}

static dk_expr* expr_bool(dcmp_decompiler* decompiler, bool value) {
    dk_expr *e = ARENA_ALLOC(decompiler->arena, dk_expr);
    e->type = DK_EXPR_CONST;
    dk_const_expr *c = ARENA_ALLOC(decompiler->arena, dk_const_expr);
    c->type = DK_CONST_INT;
    c->int_value = value ? 1 : 0;
    e->const_expr = c;
    return e;
}
static dk_expr *dcmp_expr_null(dcmp_decompiler *decompiler) {
    dk_expr *e = ARENA_ALLOC(decompiler->arena, dk_expr);
    e->type = DK_EXPR_CONST;
    dk_const_expr *c = ARENA_ALLOC(decompiler->arena, dk_const_expr);
    c->type = DK_CONST_NULL;
    e->const_expr = c;
    return e;
}

static dk_expr *dcmp_extract_condition(dcmp_decompiler *decompiler, const dcmp_basic_block *header, bool negate) {

    int cond_start = find_condition_start(header, &decompiler->func->insts);

    int next_start = cond_start;
    /* Corps avant la condition */
    if (cond_start > header->start) {
        next_start = emit_instrs_sc(decompiler, header->start, cond_start);
    }

    if (decompiler->stack.size == 0
            && cond_start >= header->start
            && (uint32_t)cond_start < decompiler->func->insts.count
            && (decompiler->func->insts.data[cond_start] & 0x3f) == OP_DUP_TOP) {
        dk_expr *seed_expr = NULL;
        for (size_t pi = 0; pi < stbds_arrlenu(header->predecessors); pi++) {
            dcmp_basic_block *pred = header->predecessors[pi];
            dk_expr *pred_expr = dcmp_reconstruct_selector_from_block_tail(decompiler, pred);
            if (!pred_expr) {
                continue;
            }
            if (!seed_expr) {
                seed_expr = pred_expr;
            } else if (!dcmp_expr_same_selector(seed_expr, pred_expr)) {
                seed_expr = NULL;
                break;
            }
        }
        if (seed_expr) {
            dcmp_stack_push(&decompiler->stack, seed_expr);
        }
    }

    /* Condition */
    emit_instrs_sc(decompiler, next_start, header->end - 1);

    if (decompiler->stack.size == 0) {
        return expr_bool(decompiler, true);
    }
    dk_expr *cond = dcmp_stack_pop(&decompiler->stack);
    if (!cond) cond = expr_bool(decompiler, true);

    dcmp_try_recover_nullish_selector_in_condition(decompiler, header, cond);

    // Negate if necessary
    if (negate) {
        dk_expr *new_cond = ARENA_ALLOC(decompiler->arena, dk_expr);
        new_cond->type = DK_EXPR_MATH;
        new_cond->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        new_cond->math_expr->left = cond;
        new_cond->math_expr->op = DK_MATH_NOT;
        return new_cond;
    }

    return cond;
}

static void dcmp_print_escaped_string(ng_string_t s) {
    putchar('"');
    for (uint32_t i = 0; i < s.size; i++) {
        unsigned char c = s.data[i];
        switch (c) {
            case '\\':
                fputs("\\\\", stdout);
                break;
            case '"':
                fputs("\\\"", stdout);
                break;
            case '\n':
                fputs("\\n", stdout);
                break;
            case '\r':
                fputs("\\r", stdout);
                break;
            case '\t':
                fputs("\\t", stdout);
                break;
            default:
                if (c < 0x20 || c == 0x7f) {
                    fprintf(stdout, "\\x%02X", (unsigned int)c);
                } else {
                    fputc((int)c, stdout);
                }
                break;
        }
    }
    putchar('"');
}

static void dcmp_print_literal(ng_value_t value) {
    switch(value.type) {
        case NGInteger:
            dcmp_print_integer_literal(value.value.integer);
            break;
        case NGFloat: {
            char tmp[32];
            snprintf(tmp, sizeof(tmp), "%g", value.value.fvalue);
            // Ensure that the float literal is recognized as a float and not an int by adding ".0" if it doesn't contain a decimal point or an exponent
            if (!strchr(tmp, '.') && !strchr(tmp, 'e'))
                strncat(tmp, ".0", sizeof(tmp) - strlen(tmp) - 1);

            printf("%s", tmp);
            break;
        }
        case NGString:
            dcmp_print_escaped_string(*value.value.string);
            break;
        default: NG_ASSERT(0 && "Unsupported constant type");
    }
}

static void dcmp_emit_one(dcmp_decompiler *decompiler, uint32_t opcode) {
    switch (opcode & 0x3f) {
    case OP_PUSH_NULL: {
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_CONST;
        dk_const_expr* expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
        expr->type = DK_CONST_NULL;
        decompiler->stack.data[decompiler->stack.size]->const_expr = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_PUSH_CONST: {
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_CONST;
        dk_const_expr* expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
        decompiler->stack.data[decompiler->stack.size]->const_expr = expr;
        ng_value_t value = decompiler->func->consts.data[NG_PARAM3(opcode)];
        dcmp_set_value(expr, value);
        decompiler->stack.size++;
        break;
    }
    case OP_PUSH_VAR: {
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
        decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
        decompiler->stack.data[decompiler->stack.size]->symbol->name = ng_str(decompiler->func->consts.data[NG_PARAM3(opcode)]);
        decompiler->stack.size++;
        break;
    }
    case OP_PUSH_LOCALREF : {
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
        decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
        decompiler->stack.data[decompiler->stack.size]->symbol->name = dcmp_local_slot_name(decompiler, NG_PARAM3(opcode));
        decompiler->stack.size++;
        break;
    }
    case OP_PUSH_VARREF : {
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
        decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
        ng_value_t value = decompiler->func->consts.data[NG_PARAM3(opcode)];
        NG_ASSERT(value.type == NGString);
        decompiler->stack.data[decompiler->stack.size]->symbol->name = *value.value.string;
        decompiler->stack.size++;
        break;
    }
    case OP_PUSH_UPVAR: {
      int closure = NG_PARAM2(opcode);
      int local =  NG_PARAM3(opcode);
      decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
      decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
      decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
            decompiler->stack.data[decompiler->stack.size]->symbol->name = dcmp_upvar_slot_name(decompiler, closure, local);
      decompiler->stack.size++;
      break;
    }
    case OP_PUSH_UPVARREF: {
      int closure = NG_PARAM2(opcode);
      int local =  NG_PARAM3(opcode);
      decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
      decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
      decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
            decompiler->stack.data[decompiler->stack.size]->symbol->name = dcmp_upvar_slot_name(decompiler, closure, local);
      decompiler->stack.size++;
      break;
    }
    case OP_POP: {
        if (decompiler->stack.size > 0) {
            decompiler->stack.size--;
        }
        break;
    }
    case OP_INC_REF: {
        dcmp_emit_indent(decompiler);
        dcmp_print_expr(dcmp_stack_peek(&decompiler->stack));
        fprintf(stdout, "++\n");
        break;
    }
    case OP_DEC_REF: {
        dcmp_emit_indent(decompiler);
        dcmp_print_expr(dcmp_stack_peek(&decompiler->stack));
        fprintf(stdout, "--\n");
        break;
    }
    case OP_MATH: {
        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_MATH;
        expr->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        expr->math_expr->op = dcmp_to_math_op(NG_PARAM3(opcode));
        expr->math_expr->right = decompiler->stack.size > 0
            ? dcmp_stack_pop(&decompiler->stack)
            : dcmp_expr_null(decompiler);
        expr->math_expr->left = decompiler->stack.size > 0
            ? dcmp_stack_pop(&decompiler->stack)
            : dcmp_expr_null(decompiler);
        decompiler->stack.data[decompiler->stack.size] = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_MATH_REF: {
        // MATH_REF: pops the reference (LHS), gets RHS from const[PARAM3] or stack,
        // emits `ref op= rhs` and pushes the result so POP can emit it.
        dk_expr* ref = decompiler->stack.size > 0 ? dcmp_stack_pop(&decompiler->stack) : dcmp_expr_null(decompiler);

        dk_expr* rhs;
        if (NG_PARAM3(opcode) == 0x1ff) {
            rhs = decompiler->stack.size > 0 ? dcmp_stack_pop(&decompiler->stack) : dcmp_expr_null(decompiler);
        } else {
            rhs = ARENA_ALLOC(decompiler->arena, dk_expr);
            rhs->type = DK_EXPR_CONST;
            dk_const_expr* const_expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
            ng_value_t value = decompiler->func->consts.data[NG_PARAM3(opcode)];
            dcmp_set_value(const_expr, value);
            rhs->const_expr = const_expr;
        }

        dk_math_op op = dcmp_to_math_op(NG_PARAM2(opcode));
        dcmp_stack_push(&decompiler->stack, dcmp_expr_binop(decompiler, op, ref, rhs));
        break;
    }
    case OP_UNOT: {
        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_MATH;
        expr->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        expr->math_expr->op = DK_MATH_NOT;
        expr->math_expr->left =  dcmp_stack_pop(&decompiler->stack);
        expr->math_expr->right = 0;
        decompiler->stack.data[decompiler->stack.size] = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_STORE_LOCAL: {
        if (decompiler->foreach_skip_store_local > 0) {
            decompiler->foreach_skip_store_local--;
            if (decompiler->stack.size > 0) {
                (void)dcmp_stack_pop(&decompiler->stack);
            }
            break;
        }

        uint32_t slot = NG_PARAM3(opcode);
        if (slot < 256 && decompiler->local_hidden[slot]) {
            if (decompiler->stack.size > 0) {
                (void)dcmp_stack_pop(&decompiler->stack);
            }
            break;
        }

        if (decompiler->stack.size == 0) {
            break;
        }

        dk_expr* value = dcmp_stack_pop(&decompiler->stack);

        bool is_rebind = (slot < 256)
            && (slot > decompiler->func->param_count)
            && decompiler->ssa_enabled
            && decompiler->local_declared[slot]
            && decompiler->indent == 0;
        if (is_rebind) {
            dcmp_promote_slot_ssa_name(decompiler, slot);
        }

        dcmp_emit_indent(decompiler);
        ng_string_t slot_name = dcmp_local_slot_name(decompiler, slot);
        bool emit_local = is_rebind ? true : dcmp_local_needs_decl(decompiler, slot);
        fprintf(stdout, "%s%.*s = ", emit_local ? "local " : "", (int)slot_name.size, slot_name.data);
        dcmp_print_expr(value);
        printf("\n");
        break;
    }
    case OP_STORE_ROOT: {
        ng_value_t key = decompiler->func->consts.data[NG_PARAM3(opcode)];
        NG_ASSERT(key.type == NGString);
        dk_expr* value = dcmp_stack_pop(&decompiler->stack);
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "%.*s = ", (int)key.value.string->size, key.value.string->data);
        dcmp_print_expr(value);
        fprintf(stdout, "\n");
        break;
    }
    case OP_STORE_VAR: {
      ng_value_t key = decompiler->func->consts.data[NG_PARAM3(opcode)];
      dk_expr* value = dcmp_stack_pop(&decompiler->stack);
      dcmp_emit_indent(decompiler);
      fprintf(stdout, "%.*s = ", (int)key.value.string->size, key.value.string->data);
      dcmp_print_expr(value);
      fprintf(stdout, "\n");
      break;
    }
    case OP_STORE_UPVAR: {
      int closure = NG_PARAM2(opcode);
      int local = NG_PARAM3(opcode);
    ng_string_t local_name = dcmp_upvar_slot_name(decompiler, closure, local);
      dk_expr* value = dcmp_stack_pop(&decompiler->stack);
      dcmp_emit_indent(decompiler);
      fprintf(stdout, "%.*s = ", (int)local_name.size, local_name.data);
      dcmp_print_expr(value);
      fprintf(stdout, "\n");
      break;
    }
    case OP_SET_LOCAL: {
        uint32_t slot = NG_PARAM2(opcode);
        if (slot < 256 && decompiler->local_hidden[slot]) {
            break;
        }

        bool is_rebind = (slot < 256)
            && (slot > decompiler->func->param_count)
            && decompiler->ssa_enabled
            && decompiler->local_declared[slot]
            && decompiler->indent == 0;
        if (is_rebind) {
            dcmp_promote_slot_ssa_name(decompiler, slot);
        }

        dcmp_emit_indent(decompiler);
        ng_string_t slot_name = dcmp_local_slot_name(decompiler, slot);
        bool emit_local = is_rebind ? true : dcmp_local_needs_decl(decompiler, slot);
        fprintf(stdout, "%s%.*s = ", emit_local ? "local " : "", (int)slot_name.size, slot_name.data);
        dcmp_print_literal(decompiler->func->consts.data[NG_PARAM3(opcode)]);
        fprintf(stdout, "\n");
        break;
    }
    case OP_PUSH_LOCAL: {
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
        decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
        decompiler->stack.data[decompiler->stack.size]->symbol->name = dcmp_local_slot_name(decompiler, NG_PARAM3(opcode));
        decompiler->stack.size++;
        break;
    }
    case OP_NULL_LOCAL: {
        // cleanup artifact in bytecode; skip in source decompilation
        break;
    }
    case OP_ADD_LOCAL: {
      uint32_t slot = NG_PARAM2(opcode);
      ng_value_t v = decompiler->func->consts.data[NG_PARAM3(opcode)];
            ng_string_t slot_name = dcmp_local_slot_name(decompiler, slot);
            dcmp_emit_line(decompiler, "%.*s += %d;", (int)slot_name.size, slot_name.data, ng_int(v));
      break;
    }
    case OP_PUSH_GLOBAL: {
        ng_value_t key = decompiler->func->consts.data[NG_PARAM3(opcode)];
        NG_ASSERT(key.type == NGString);
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
        decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
        decompiler->stack.data[decompiler->stack.size]->symbol->name = *key.value.string;
        decompiler->stack.size++;
        break;
    }
    case OP_PUSH_GLOBALREF: {
        ng_value_t key = decompiler->func->consts.data[NG_PARAM3(opcode)];
        NG_ASSERT(key.type == NGString);
        decompiler->stack.data[decompiler->stack.size] = ARENA_ALLOC(decompiler->arena, dk_expr);
        decompiler->stack.data[decompiler->stack.size]->type = DK_EXPR_SYMBOL;
        decompiler->stack.data[decompiler->stack.size]->symbol = ARENA_ALLOC(decompiler->arena, dk_symbol_expr);
        decompiler->stack.data[decompiler->stack.size]->symbol->name = *key.value.string;
        decompiler->stack.size++;
        break;
    }
    case OP_NEW_THIS_SLOT: {
        dk_expr* key = dcmp_stack_pop(&decompiler->stack);
        dk_expr* value = dcmp_stack_pop(&decompiler->stack);
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "%.*s <- ", (int)key->symbol->name.size, key->symbol->name.data);
        dcmp_print_expr(value);
        fprintf(stdout, "\n");
        break;
    }
    case OP_STORE_INDEXED: {
        dk_expr* index = dcmp_stack_pop(&decompiler->stack);
        dk_expr* table = dcmp_stack_pop(&decompiler->stack);
        bool index_is_dot = false;
        ng_string_t index_name = {0};
        if (index && index->type == DK_EXPR_CONST && index->const_expr
                && index->const_expr->type == DK_CONST_STRING) {
            ng_string_t s = index->const_expr->string;
            if (!dcmp_string_has_space(s)) {
                index_is_dot = true;
                index_name = s;
            }
        } else if (index && index->type == DK_EXPR_SYMBOL && index->symbol) {
            ng_string_t s = index->symbol->name;
            if (!dcmp_string_has_space(s)
                    && !dcmp_symbol_is_local_name(decompiler, s)) {
                index_is_dot = true;
                index_name = s;
            }
        }
        if(NG_PARAM3(opcode) != 2) {
            dk_expr* value = dcmp_stack_pop(&decompiler->stack);
            dcmp_emit_indent(decompiler);
            dcmp_print_expr(table);
            if (index_is_dot) {
                fprintf(stdout, ".%.*s = ", (int)index_name.size, index_name.data);
            } else {
                fprintf(stdout, "[");
                dcmp_print_expr(index);
                fprintf(stdout, "] = ");
            }
            dcmp_print_expr(value);
            fprintf(stdout, "\n");
        } else {
            dcmp_emit_indent(decompiler);
            fprintf(stdout, "delete ");
            dcmp_print_expr(table);
            if (index_is_dot) {
                fprintf(stdout, ".%.*s\n", (int)index_name.size, index_name.data);
            } else {
                fprintf(stdout, "[");
                dcmp_print_expr(index);
                fprintf(stdout, "]\n");
            }
        }
        break;
    }
    case OP_PUSH_FUNCTION: {
        ng_value_t value = decompiler->func->consts.data[NG_PARAM3(opcode)];
        NG_ASSERT(value.type == NGString);
        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_FUNC_DEF;
        expr->func_def_expr = ARENA_ALLOC(decompiler->arena, dk_def_func_expr);
        expr->func_def_expr->guid = *value.value.string;
        decompiler->stack.data[decompiler->stack.size] = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_NEW_ARRAY: {
        ng_value_t value = decompiler->func->consts.data[NG_PARAM3(opcode)];
        NG_ASSERT(value.type == NGInteger);
        int raw_n = value.value.integer;
        uint32_t n = raw_n > 0 ? (uint32_t)raw_n : 0;
        uint32_t safe_n = n < 20 ? n : 20; // cap at elements[20] capacity

        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_ARRAY;
        expr->array = ARENA_ALLOC(decompiler->arena, dk_array_expr);
        expr->array->element_count = safe_n;

        for (uint32_t j = 0; j < safe_n; j++) {
            int slot = (int)decompiler->stack.size - (int)n + (int)j;
            if (slot >= 0 && slot < (int)decompiler->stack.size) {
                expr->array->elements[j] = decompiler->stack.data[slot];
            } else {
                expr->array->elements[j] = dcmp_expr_null(decompiler);
            }
        }
        decompiler->stack.size -= (n < decompiler->stack.size) ? n : decompiler->stack.size;
        decompiler->stack.data[decompiler->stack.size] = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_NEW_TABLE: {
        int value = NG_PARAM3(opcode);
        if(value == 0) {
            dk_table_expr* table = ARENA_ALLOC(decompiler->arena, dk_table_expr);
            // stbds_arrpush(decompiler->table_stack, table);
            dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
            expr->type = DK_EXPR_TABLE;
            expr->table = table;
            decompiler->stack.data[decompiler->stack.size] = expr;
            decompiler->stack.size++;
        } else if(value == 1) {
            // dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
            // expr->type = DK_EXPR_TABLE;
            // expr->table = stbds_arrpop(decompiler->table_stack);
            // decompiler->stack.data[decompiler->stack.size] = expr;
            // decompiler->stack.size++;
            NG_ASSERT(decompiler->stack.data[decompiler->stack.size-1]->type == DK_EXPR_TABLE);
        } else {
            NG_ASSERT(0 && "Unsupported NEW_TABLE with param " && value);
        }
        break;
    }
    case OP_DUP_TOP: {
        if (decompiler->stack.size > 0) {
            decompiler->stack.data[decompiler->stack.size] = dcmp_stack_peek(&decompiler->stack);
            decompiler->stack.size++;
        } else {
            dcmp_stack_push(&decompiler->stack, dcmp_expr_null(decompiler));
        }
        break;
    }
     case OP_NEW_SLOT: {
        NG_ASSERT(NG_PARAM3(opcode) != 0x1ff);
        ng_value_t key = decompiler->func->consts.data[NG_PARAM3(opcode)];
        NG_ASSERT(key.type == NGString);
        dk_expr* slot_value = dcmp_stack_pop(&decompiler->stack);
        dk_expr* table_expr = dcmp_stack_pop(&decompiler->stack);
        NG_ASSERT(table_expr->type == DK_EXPR_TABLE);
        dk_table_expr* table_value = table_expr->table;
        uint32_t count = table_value->element_count;
        table_value->keys[count] = *key.value.string;
        table_value->values[count] = slot_value;
        table_value->element_count++;
        break;
    }
    case OP_UMINUS: {
        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_MATH; // using math expr for indexing as a simplification
        expr->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        expr->math_expr->op = DK_MATH_UMINUS;
        expr->math_expr->left = dcmp_stack_pop(&decompiler->stack);
        decompiler->stack.data[decompiler->stack.size] = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_INDEX: {
        dk_expr* index;
        if(NG_PARAM1(opcode) & 2) {
            index = ARENA_ALLOC(decompiler->arena, dk_expr);
            index->type = DK_EXPR_CONST;
            dk_const_expr* expr = ARENA_ALLOC(decompiler->arena, dk_const_expr);
            index->const_expr = expr;
            ng_value_t value = decompiler->func->consts.data[NG_PARAM3(opcode)];
            dcmp_set_value(expr, value);
        } else {
            index = decompiler->stack.data[--decompiler->stack.size];
        }
        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_MATH; // using math expr for indexing as a simplification
        expr->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        expr->math_expr->op = DK_MATH_DOT;
        expr->math_expr->right = index;
        expr->math_expr->left = dcmp_stack_pop(&decompiler->stack);
        decompiler->stack.data[decompiler->stack.size] = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_PUSH_INDEXREF: {
        // Same semantics as OP_INDEX but for lvalue reference: pop index, pop table, push table[index]
        dk_expr* index = decompiler->stack.size > 0 ? dcmp_stack_pop(&decompiler->stack) : dcmp_expr_null(decompiler);
        dk_expr* table = decompiler->stack.size > 0 ? dcmp_stack_pop(&decompiler->stack) : dcmp_expr_null(decompiler);
        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_MATH;
        expr->math_expr = ARENA_ALLOC(decompiler->arena, dk_math_expr);
        expr->math_expr->op = DK_MATH_DOT;
        expr->math_expr->right = index;
        expr->math_expr->left = table;
        dcmp_stack_push(&decompiler->stack, expr);
        break;
    }
    case OP_TERNARY: {
        // pops condition, pushes one of two constant integer values
        dk_expr* cond = decompiler->stack.size > 0 ? dcmp_stack_pop(&decompiler->stack) : dcmp_expr_null(decompiler);
        dk_expr* then_val = expr_bool(decompiler, true);
        then_val->const_expr->int_value = NG_PARAM3(opcode);
        dk_expr* else_val = expr_bool(decompiler, true);
        else_val->const_expr->int_value = NG_PARAM2(opcode);
        dcmp_stack_push(&decompiler->stack, dcmp_expr_ternary(decompiler, cond, then_val, else_val));
        break;
    }
    case OP_RETURN: {
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "return");
        if(NG_PARAM3(opcode) != 0) {
            fprintf(stdout, " ");
            dcmp_print_expr(dcmp_stack_pop(&decompiler->stack));
        }
        fprintf(stdout, "\n");
        break;
    }
    case OP_FCALL: {
        dk_expr* expr = ARENA_ALLOC(decompiler->arena, dk_expr);
        expr->type = DK_EXPR_FUNC_CALL;
        expr->func_call = ARENA_ALLOC(decompiler->arena, dk_func_call_expr);
        uint32_t raw_arg_count = NG_PARAM3(opcode);
        expr->func_call->target = decompiler->stack.size > 0
            ? dcmp_stack_pop(&decompiler->stack)
            : dcmp_expr_null(decompiler);
        expr->func_call->arg_count = raw_arg_count > 10 ? 10 : raw_arg_count;
        for (uint32_t j = 0; j < expr->func_call->arg_count; j++) {
            int arg_index = (int)decompiler->stack.size - (int)raw_arg_count + (int)j;
            expr->func_call->args[j] = arg_index >= 0
                ? decompiler->stack.data[arg_index]
                : dcmp_expr_null(decompiler);
        }
        if (decompiler->stack.size >= raw_arg_count) {
            decompiler->stack.size -= raw_arg_count;
        } else {
            decompiler->stack.size = 0;
        }
        decompiler->stack.data[decompiler->stack.size] = expr;
        decompiler->stack.size++;
        break;
    }
    case OP_CALL: {
        int n = NG_PARAM3(opcode);
        dk_expr* expr = dcmp_stack_pop(&decompiler->stack);
        dcmp_emit_indent(decompiler);
        dcmp_print_expr(expr);
        fprintf(stdout, "(");
        for (uint32_t j = 0; j < n; j++) {
            if(j != 0) fprintf(stdout, ", ");
            int arg_index = (int)decompiler->stack.size - n + (int)j;
            dk_expr* arg = arg_index >= 0
                ? decompiler->stack.data[arg_index]
                : dcmp_expr_null(decompiler);
            dcmp_print_expr(arg);
        }
        if (decompiler->stack.size >= (uint32_t)n) {
            decompiler->stack.size -= (uint32_t)n;
        } else {
            decompiler->stack.size = 0;
        }
        fprintf(stdout, ")\n");
        break;
    }
    case OP_JUMP_FALSE:
    case OP_JUMP_TRUE:
    case OP_JUMP_TOPFALSE:
    case OP_JUMP_TOPTRUE:
    case OP_JUMP: {
        // Unconditional jump, control flow will be handled in the block emitter
        break;
    }
    default:
        // printf("/*   [%u] 0x%X: 0x%X */\n", i, i, decompiler->func->insts.data[i]);
        printf("Unsupported opcode: 0x%X\n", opcode & 0x3f);
        break;
    }
}

static ForeachInfo extract_foreach(dcmp_decompiler* decompiler, dcmp_loop *l) {
    ForeachInfo fi = { -1, -1, -1, 0 };

    dcmp_basic_block *pre_header = 0;
    for (size_t i = 0; i < stbds_arrlenu(l->header->predecessors); i++) {
        dcmp_basic_block *pred = l->header->predecessors[i];
        if (!loop_has_block(l, pred)) {
            pre_header = pred;   /* prédécesseur hors boucle = init */
            break;
        }
    }

    if (pre_header) {
        /* Dernière instruction du pre_header = STORE_LOCAL container */
        int last = pre_header->end - 1;
        if ((decompiler->func->insts.data[last] & 0x3f) == OP_STORE_LOCAL) {
            fi.container_slot = NG_PARAM3(decompiler->func->insts.data[last]);
        }
        /* Remonter jusqu'au SET_LOCAL qui initialise le compteur d'itération,
           puis émettre depuis SET_LOCAL+1 jusqu'à STORE_LOCAL (exclu). */
        int container_start = pre_header->start;
        for (int i = last - 1; i >= pre_header->start; i--) {
            if ((decompiler->func->insts.data[i] & 0x3f) == OP_SET_LOCAL) {
                container_start = i + 1;
                break;
            }
        }
        emit_instrs_sc(decompiler, container_start, last);
        fi.container_expr = dcmp_stack_pop(&decompiler->stack);
    }

    dcmp_basic_block *body = 0;
    for (size_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
        dcmp_basic_block *s = l->header->successors[i];
        if (dcmp_loop_has_block(l, s)) { 
            body = s; 
            break; 
        }
    }

    if (body && body->start < body->end) {
        int idx = body->start;
        if ((decompiler->func->insts.data[l->header->end - 1] & 0x3f) == OP_ITERATEKV) {
            if ((decompiler->func->insts.data[idx] & 0x3f) == OP_STORE_LOCAL) {
                fi.key_slot = NG_PARAM3(decompiler->func->insts.data[idx]);
                idx++;
            }
            if (idx < body->end && (decompiler->func->insts.data[idx] & 0x3f) == OP_STORE_LOCAL) {
                fi.val_slot = NG_PARAM3(decompiler->func->insts.data[idx]);
            }
        } else {
            while (idx < body->end) {
                if ((decompiler->func->insts.data[idx] & 0x3f) == OP_STORE_LOCAL) {
                    fi.val_slot = NG_PARAM3(decompiler->func->insts.data[idx]);
                    break;
                }
                idx++;
            }
        }
    }

    return fi;
}

static void emit_foreach(dcmp_decompiler *decompiler, dcmp_loop *l, bool *emitted) {
    ForeachInfo fi = extract_foreach(decompiler, l);

    const char *val_name = "val";
    const char *key_name = 0;
    if (fi.val_slot >= 0) {
        ng_string_t n = dcmp_local_slot_name(decompiler, (uint32_t)fi.val_slot);
        val_name = cstr_format("%.*s", (int)n.size, n.data);
    }
    if (fi.key_slot >= 0) {
        ng_string_t n = dcmp_local_slot_name(decompiler, (uint32_t)fi.key_slot);
        key_name = cstr_format("%.*s", (int)n.size, n.data);
    }

    dcmp_basic_block *pre_header = 0;
    for (size_t i = 0; i < stbds_arrlenu(l->header->predecessors); i++) {
        dcmp_basic_block *pred = l->header->predecessors[i];
        if (!loop_has_block(l, pred)) {
            pre_header = pred;
            break;
        }
    }
    if (pre_header) emitted[pre_header->start] = true;

    if (key_name) {
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "foreach (local %s, %s in ", key_name, val_name);
    } else {
        dcmp_emit_indent(decompiler);
        fprintf(stdout, "foreach (local %s in ", val_name);
    }
    if (fi.container_expr) dcmp_print_expr(fi.container_expr);
    else {
        ng_string_t n = dcmp_local_slot_name(decompiler, (uint32_t)fi.container_slot);
        fprintf(stdout, "%.*s", (int)n.size, n.data);
    }
    fprintf(stdout, ") {\n");
    
    emitted[l->header->start] = true;

    // Find the body block of the loop, which is the successor of the header that is dominated by the header and has a back edge to the header. This is a heuristic that works for simple loops, but may not work for more complex loops with multiple blocks in the body.
    dcmp_basic_block *body = 0;
    for (uint32_t i = 0; i < stbds_arrlenu(l->header->successors); i++) {
        dcmp_basic_block *s = l->header->successors[i];
        if (dcmp_loop_has_block(l, s)) { body = s; break; }
    }

    decompiler->indent++;
    if (body) {
        decompiler->foreach_skip_store_local = (fi.key_slot >= 0) ? 2 : 1;
        dcmp_emit_block(decompiler, body, l->header, emitted);
        decompiler->foreach_skip_store_local = 0;
    }
    decompiler->indent--;

    dcmp_emit_line(decompiler, "}");

    if (l->exit && !emitted[l->exit->start])
        dcmp_emit_block(decompiler, l->exit, 0, emitted);
}

static bool is_break(const dcmp_basic_block *b, const dcmp_loop *l) {
    for (size_t i = 0; i < stbds_arrlenu(b->successors); i++) {
        dcmp_basic_block *s = b->successors[i];
        if (!loop_has_block(l, s) && s != l->exit)
            return false;
        if (s == l->exit) return true;
    }
    return false;
}

dcmp_loop *loop_of_header(const dcmp_loop_set *ls, const dcmp_basic_block *b) {
    for (size_t i = 0; i < stbds_arrlenu(ls->loops); i++)
        if (ls->loops[i]->header == b)
            return ls->loops[i];
    return 0;
}

// static bool block_is_implicit_return(dcmp_decompiler *decompiler, const dcmp_basic_block *b) {
//     /*
//      * Bloc synthétique de fin de fonction :
//      * contient uniquement OP_RETURN sans valeur,
//      * et n'a aucun prédécesseur réel (ou seulement des blocs
//      * qui se terminent aussi par RETURN).
//      */
//     if (b->end - b->start != 1) return false;
//     return (decompiler->func->insts.data[b->start] & 0x3f) == OP_RETURN;
// }

static void dcmp_emit_block(dcmp_decompiler *decompiler, dcmp_basic_block *b, dcmp_basic_block *stop, bool* emitted) {
    while (b && b != stop && !emitted[b->start]) {
        //* ★ Sauter les blocs return implicites en fin de fonction */
        // if (block_is_implicit_return(decompiler, b) && stbds_arrlenu(b->predecessors) == 0) {
        //     emitted[b->start] = true;
        //     break;
        // }
        
        emitted[b->start] = true;

        // fprintf(stdout, "B%d: succs=%zu last_op=0x%02X\n",
        // b->start, stbds_arrlenu(b->successors),
        // decompiler->func->insts.data[b->end-1] & 0x3f);

        // This block is a loop header ?
        if (dcmp_block_is_loop_header(&decompiler->loops, b)) {
            dcmp_loop *inner = dcmp_loop_containing(&decompiler->loops, b);
            if(inner && inner->kind == LOOP_FOREACH) {
                emit_foreach(decompiler, inner, emitted);
                b = inner->exit;
                continue;
            }
            if (inner && inner->header == b) {
                dcmp_emit_loop(decompiler, b, inner, emitted);
                b = inner->exit;
                continue;
            }
        }

        int cond_start = -1;
        if (stbds_arrlenu(b->successors) == 2) {
            cond_start = find_condition_start(b, &decompiler->func->insts);

            // Expression-producing selector CFG without prelude.
            if (cond_start == (int)b->start) {
                dcmp_if_shape shape = dcmp_classify_if(decompiler, b);
                dk_expr *cfg_expr = dcmp_extract_cfg_expr(decompiler, b);
                if (cfg_expr && shape.merge) {
                    dcmp_stack_push(&decompiler->stack, cfg_expr);
                    b = shape.merge;
                    continue;
                }
            }
        }

        // if ?
        if(stbds_arrlenu(b->successors) == 2) {
            dcmp_emit_if(decompiler, b, stop, emitted);
            return;
        }

        // Normal block: emit its instructions
        // if (stbds_arrlenu(b->successors) == 1) {
        //     dcmp_basic_block *next = b->successors[0];
        //     if (dcmp_block_is_loop_header(&decompiler->loops, next)) {
        //         dcmp_loop *l = dcmp_loop_containing(&decompiler->loops, next);
        //         if (l && l->kind == LOOP_FOR && !dcmp_loop_has_block(l, b)) {
        //             /* Ne pas émettre — passer directement au for */
        //             emitted[b->start] = true;
        //             b = next;
        //             continue;
        //         }
        //     }
        // }
        
        // Single successor → continue
        emitted[b->start] = true;

        // If this block is a detected LOOP_FOR pre-header, suppress only the
        // trailing iterator init statement; LOOP_FOR emission will rebuild it in
        // the for(init; cond; incr) header.
        dcmp_loop *for_from_succ = 0;
        if (stbds_arrlenu(b->successors) == 1) {
            dcmp_basic_block *succ = b->successors[0];
            for (uint32_t li = 0; li < stbds_arrlenu(decompiler->loops.loops); li++) {
                dcmp_loop *cand = decompiler->loops.loops[li];
                if (!cand || cand->kind != LOOP_FOR) continue;
                if (cand->header != succ) continue;
                if (cand->pre_header == b) {
                    if (cand->init_end_idx < cand->init_start_idx) continue;
                    for_from_succ = cand;
                    break;
                }

                if (cand->pre_header) continue;

                uint32_t incr_slot = UINT32_MAX;
                if (cand->incr_start_idx <= cand->incr_end_idx) {
                    uint32_t incr_inst = decompiler->func->insts.data[cand->incr_start_idx];
                    uint32_t incr_op = incr_inst & 0x3f;
                    if (incr_op == OP_PUSH_LOCALREF) {
                        incr_slot = NG_PARAM3(incr_inst);
                    } else if (incr_op == OP_ADD_LOCAL) {
                        incr_slot = NG_PARAM2(incr_inst);
                    }
                }
                if (incr_slot == UINT32_MAX) continue;

                int pred_last = (int)b->end - 1;
                if (pred_last >= (int)b->start
                        && (decompiler->func->insts.data[pred_last] & 0x3f) == OP_JUMP) {
                    pred_last--;
                }
                if (pred_last < (int)b->start) continue;

                uint32_t pred_inst = decompiler->func->insts.data[pred_last];
                uint8_t pred_op = pred_inst & 0x3f;
                if (pred_op != OP_STORE_LOCAL && pred_op != OP_SET_LOCAL) continue;

                uint32_t pred_slot = (pred_op == OP_SET_LOCAL)
                        ? NG_PARAM2(pred_inst)
                        : NG_PARAM3(pred_inst);
                if (pred_slot != incr_slot) continue;

                uint32_t pred_const_idx = UINT32_MAX;
                if (pred_op == OP_STORE_LOCAL && pred_last - 1 >= (int)b->start) {
                    uint32_t prev_inst = decompiler->func->insts.data[pred_last - 1];
                    if ((prev_inst & 0x3f) == OP_PUSH_CONST) {
                        pred_const_idx = NG_PARAM3(prev_inst);
                    }
                }

                int init_start = (int)b->start;
                for (int j = pred_last - 1; j >= (int)b->start; j--) {
                    uint32_t op = decompiler->func->insts.data[j] & 0x3f;
                    if (op == OP_STORE_LOCAL || op == OP_SET_LOCAL
                            || op == OP_NULL_LOCAL
                            || op == OP_STORE_VAR || op == OP_STORE_ROOT
                            || op == OP_STORE_UPVAR || op == OP_STORE_INDEXED) {
                        init_start = j + 1;
                        break;
                    }
                }

                cand->pre_header = b;
                cand->init_start_idx = init_start;
                cand->init_end_idx = pred_last;
                cand->init_slot = pred_slot;
                cand->init_store_op = pred_op;
                cand->init_const_idx = (pred_op == OP_SET_LOCAL)
                        ? NG_PARAM3(pred_inst)
                        : pred_const_idx;
                for_from_succ = cand;
                break;
            }
        }

        if (for_from_succ) {
            if (for_from_succ->init_start_idx > (int)b->start) {
                emit_instrs_sc(decompiler, b->start, for_from_succ->init_start_idx);
            }
            if (for_from_succ->init_end_idx + 1 < (int)b->end) {
                emit_instrs_sc(decompiler, for_from_succ->init_end_idx + 1, b->end);
            }
        } else {
            emit_instrs_sc(decompiler, b->start, b->end);
        }

        if (dcmp_block_terminal_jump_is_backward(decompiler, b)) {
            dcmp_emit_line(decompiler, "continue");
            break;
        }
        
        if (stbds_arrlenu(b->successors) == 1) {
            b = b->successors[0];
        } else {
            break;
        }
    }
}

/// @brief Decompile a function from a .dink file and write the output to a .dinky file
/// @param dink The dink instance
/// @param name The name of the function
/// @param guid_name The GUID name of the function
/// @param file The file to write the output to
static void dcmp_decompile_func(dink_t* dink, ng_string_t name, ng_string_t guid_name, FILE* file, dcmp_decompiler *parent) {
    for (uint32_t i = 1; i < dink->funcs.count; i++) {
        dink_func_t* func = &dink->funcs.data[i];
        if(str_cequals(guid_name, func->uid)) {
            arena_t* arena = arena_init(MB(4));
            dcmp_decompiler* decompiler = dcmp_init(arena, dink, func);
            decompiler->parent = parent ? parent : dcmp_active_decompiler;
            decompiler->indent++;
            decompiler->out = file;
            fprintf(stdout, "function %.*s(", name.size, name.data);
            for (uint32_t narg = 0; narg < func->param_count; narg++) {
                ng_string_t arg_name = dcmp_local_slot_name(decompiler, narg + 1);
                fprintf(stdout, "%.*s", (int)arg_name.size, arg_name.data);

                uint32_t def_count = func->param_defaults.count;
                if (def_count > func->param_count) {
                    def_count = func->param_count;
                }
                if (def_count > 0) {
                    uint32_t first_default_param = func->param_count - def_count;
                    if (narg >= first_default_param) {
                        uint32_t def_index = narg - first_default_param;
                        uint32_t def_const_index = func->param_defaults.data[def_index];
                        fprintf(stdout, " = ");
                        if (def_const_index == 0xFFFFFFFF || def_const_index >= func->consts.count) {
                            fprintf(stdout, "null");
                        } else {
                            dcmp_print_literal(func->consts.data[def_const_index]);
                        }
                    }
                }

                if (narg < func->param_count - 1) {
                    fprintf(stdout, ", ");
                }
            }
            fprintf(stdout, ") {\n");

            // CFG
            dcmp_find_leaders(decompiler);
            dcmp_build_blocks(decompiler);
            dcmp_connect_blocks(decompiler);

            // dominators
            dcmp_compute_dominators(decompiler);
            dcmp_compute_dominance_frontier(decompiler);

            int po_counter = 0;
            cfg_compute_ipostdom(decompiler, &po_counter);

            // SSA
            // dcmp_ssa_build(decompiler);

            dcmp_find_back_edges(decompiler);
            dcmp_loops_find(decompiler);
            
            dcmp_loops_print(&decompiler->loops);
            dcmp_infer_slot_names_from_bytecode(decompiler);
            dcmp_dump_blocks(decompiler, stderr);
            stbds_arrfree(decompiler->back_edges);

            dcmp_emit_hoisted_nested_first_locals(decompiler);

            bool* emitted = ARENA_ALLOC_ARRAY(arena, bool, func->insts.count); // emitted flags for each block
            memset(emitted, 0, sizeof(bool) * func->insts.count);

            // Pre-mark for-loop pre_headers so the LOOP_FOR emitter can absorb
            // the iterator initialisation into the for(init;cond;incr) header.
            for (int li = 0; li < (int)stbds_arrlenu(decompiler->loops.loops); li++) {
                dcmp_loop *l = decompiler->loops.loops[li];
                if (l->kind != LOOP_FOR || !l->incr_block || !l->header) continue;

                // If incr starts from a local ref, prefer an init STORE_LOCAL on
                // the same slot in the pre-header.
                uint32_t incr_slot = UINT32_MAX;
                if (l->incr_start_idx <= l->incr_end_idx) {
                    uint32_t incr_inst = decompiler->func->insts.data[l->incr_start_idx];
                    if ((incr_inst & 0x3f) == OP_PUSH_LOCALREF) {
                        incr_slot = NG_PARAM3(incr_inst);
                    } else if ((incr_inst & 0x3f) == OP_ADD_LOCAL) {
                        incr_slot = NG_PARAM2(incr_inst);
                    }
                }

                // Find a non-loop predecessor of the loop header that ends with
                // a STORE_LOCAL/SET_LOCAL (optionally matching the incr local slot).
                // When incr_slot is unknown (e.g., MATH_REF increment), skip init absorption
                // to avoid picking the wrong slot.
                dcmp_basic_block *ph = NULL;
                int last = -1;
                uint32_t init_slot = UINT32_MAX;
                uint8_t init_store_op = 0;
                uint32_t init_const_idx = UINT32_MAX;
                if (incr_slot != UINT32_MAX) {
                for (size_t pi = 0; pi < stbds_arrlenu(l->header->predecessors); pi++) {
                    dcmp_basic_block *pred = l->header->predecessors[pi];
                    bool pred_in_loop = loop_has_block(l, pred);
                    // Some CFG shapes misclassify a pre-header as part of the natural
                    // loop. Keep rejecting true loop-internal predecessors, but allow
                    // candidates that are not dominated by the loop header.
                    if (pred_in_loop && dcmp_dominates(decompiler, l->header, pred)) continue;

                    int pred_last = (int)pred->end - 1;
                    if (pred_last >= (int)pred->start
                            && (decompiler->func->insts.data[pred_last] & 0x3f) == OP_JUMP) {
                        pred_last--;
                    }
                    if (pred_last < (int)pred->start) continue;
                    uint32_t pred_inst = decompiler->func->insts.data[pred_last];
                    uint8_t pred_op = pred_inst & 0x3f;
                    if (pred_op != OP_STORE_LOCAL && pred_op != OP_SET_LOCAL) continue;

                    uint32_t pred_slot = (pred_op == OP_SET_LOCAL)
                        ? NG_PARAM2(pred_inst)
                        : NG_PARAM3(pred_inst);
                    if (incr_slot != UINT32_MAX && pred_slot != incr_slot) continue;

                    uint32_t pred_const_idx = UINT32_MAX;
                    if (pred_op == OP_STORE_LOCAL && pred_last - 1 >= (int)pred->start) {
                        uint32_t prev_inst = decompiler->func->insts.data[pred_last - 1];
                        if ((prev_inst & 0x3f) == OP_PUSH_CONST) {
                            pred_const_idx = NG_PARAM3(prev_inst);
                        }
                    }

                    if (pred_last > last) {
                        ph = pred;
                        last = pred_last;
                        init_slot = pred_slot;
                        init_store_op = pred_op;
                        if (pred_op == OP_SET_LOCAL) {
                            init_const_idx = NG_PARAM3(pred_inst);
                        } else {
                            init_const_idx = pred_const_idx;
                        }
                    }
                }
                }  // closing brace for "if (incr_slot != UINT32_MAX)"

                if (!ph) continue;

                // Find the start of the init expression by scanning back for the
                // previous statement boundary (another STORE/SET/NULL_LOCAL).
                int init_start = (int)ph->start;
                for (int j = last - 1; j >= (int)ph->start; j--) {
                    uint32_t op = decompiler->func->insts.data[j] & 0x3f;
                    if (op == OP_STORE_LOCAL || op == OP_SET_LOCAL
                            || op == OP_NULL_LOCAL
                            || op == OP_STORE_VAR || op == OP_STORE_ROOT
                            || op == OP_STORE_UPVAR || op == OP_STORE_INDEXED) {
                        init_start = j + 1;
                        break;
                    }
                }

                l->pre_header     = ph;
                l->init_start_idx = init_start;
                l->init_end_idx   = last;     // exclusive: points TO the STORE_LOCAL
                l->init_slot      = init_slot;
                l->init_store_op  = init_store_op;
                l->init_const_idx = init_const_idx;
            }
            dcmp_decompiler *prev = dcmp_active_decompiler;
            dcmp_active_decompiler = decompiler;
            dk_expr *body_expr = dcmp_extract_lambda_expr(decompiler);
            if (body_expr) {
                dcmp_emit_indent(decompiler);
                fprintf(stdout, "return ");
                dcmp_print_expr(body_expr);
                fprintf(stdout, "\n");
            } else {
            dcmp_emit_block(decompiler, &decompiler->blocks[0], 0, emitted);
            }
            dcmp_active_decompiler = prev;
            
            arena_reset(arena);
            fprintf(stdout, "}\n");
            return;
        }
    }
}

static bool dcmp_try_const_string(dink_func_t *func, uint32_t idx, ng_string_t *out) {
    if (idx >= func->consts.count) {
        return false;
    }
    ng_value_t v = func->consts.data[idx];
    if (v.type != NGString) {
        return false;
    }
    *out = *v.value.string;
    return true;
}

static bool dcmp_func_const_index_used_in_instructions(dink_func_t *func, uint32_t idx) {
    for (uint32_t i = 0; i < func->insts.count; i++) {
        uint32_t inst = func->insts.data[i];
        uint8_t op = inst & 0x3f;
        uint32_t p2 = NG_PARAM2(inst);
        uint32_t p3 = NG_PARAM3(inst);

        switch (op) {
            case OP_PUSH_CONST:
            case OP_PUSH_GLOBAL:
            case OP_PUSH_FUNCTION:
            case OP_PUSH_VAR:
            case OP_PUSH_GLOBALREF:
            case OP_PUSH_LOCALREF:
            case OP_PUSH_VARREF:
            case OP_STORE_ROOT:
            case OP_STORE_VAR:
            case OP_STORE_UPVAR:
                if (p3 == idx) return true;
                break;
            case OP_SET_LOCAL:
                if (p3 == idx) return true;
                break;
            case OP_ADD_LOCAL:
                if (p2 == idx || p3 == idx) return true;
                break;
            default:
                break;
        }
    }
    return false;
}

static bool dcmp_pick_single_orphan_identifier_const(dink_func_t *func, ng_string_t *out) {
    bool found = false;
    ng_string_t chosen = {0};
    for (uint32_t ci = 0; ci < func->consts.count; ci++) {
        ng_value_t cv = func->consts.data[ci];
        if (cv.type != NGString) {
            continue;
        }
        ng_string_t s = *cv.value.string;
        if (!dcmp_is_identifier_string(s)
                || dcmp_is_global_like_name(s)
                || dcmp_is_generated_local_name(s)) {
            continue;
        }
        if (dcmp_func_const_index_used_in_instructions(func, ci)) {
            continue;
        }
        if (found) {
            return false;
        }
        chosen = s;
        found = true;
    }

    if (!found) {
        return false;
    }
    *out = chosen;
    return true;
}

static void dcmp_root_collect_upvar_local_names(dink_t *dink, dink_func_t *root, bool *name_set, ng_string_t *names) {
    memset(name_set, 0, 256 * sizeof(bool));

    // Pass: pure-getter pattern (PUSH_UPVAR + RETURN with single orphan const)
    // This reliably handles functions that return a single captured variable
    for (uint32_t i = 1; i < root->insts.count; i++) {
        uint32_t prev = root->insts.data[i - 1];
        uint32_t curr = root->insts.data[i];
        if ((prev & 0x3f) != OP_PUSH_FUNCTION) {
            continue;
        }
        uint8_t op = curr & 0x3f;
        if (op != OP_STORE_ROOT && op != OP_STORE_VAR) {
            continue;
        }

        ng_string_t guid = {0};
        if (!dcmp_try_const_string(root, NG_PARAM3(prev), &guid)) {
            continue;
        }

        int fi = dcmp_find_func_index_by_guid(dink, guid);
        if (fi < 0) {
            continue;
        }

        dink_func_t *nested = &dink->funcs.data[fi];
        if (nested->insts.count < 2) {
            continue;
        }

        uint32_t ni0 = nested->insts.data[0];
        uint32_t ni1 = nested->insts.data[1];
        if ((ni0 & 0x3f) != OP_PUSH_UPVAR || (ni1 & 0x3f) != OP_RETURN) {
            continue;
        }

        uint32_t closure = NG_PARAM2(ni0);
        uint32_t slot = NG_PARAM3(ni0);
        if (closure != 1 || slot >= 256) {
            continue;
        }

        ng_string_t up_name = {0};
        if (!dcmp_pick_single_orphan_identifier_const(nested, &up_name)) {
            continue;
        }

        if (!name_set[slot]) {
            names[slot] = up_name;
            name_set[slot] = true;
        }
    }

    // Pass: root-local function bindings (PUSH_FUNCTION + STORE_LOCAL).
    // This captures helper names like `createSliderText` that are defined in
    // root locals and later referenced through upvars from other root helpers.
    for (uint32_t i = 1; i < root->insts.count; i++) {
        uint32_t prev = root->insts.data[i - 1];
        uint32_t curr = root->insts.data[i];
        if ((prev & 0x3f) != OP_PUSH_FUNCTION || (curr & 0x3f) != OP_STORE_LOCAL) {
            continue;
        }

        uint32_t slot = NG_PARAM3(curr);
        if (slot >= 256 || name_set[slot]) {
            continue;
        }

        ng_string_t guid = {0};
        if (!dcmp_try_const_string(root, NG_PARAM3(prev), &guid)) {
            continue;
        }

        int fi = dcmp_find_func_index_by_guid(dink, guid);
        if (fi < 0) {
            continue;
        }

        dink_func_t *nested = &dink->funcs.data[fi];
        if (!nested->name) {
            continue;
        }

        ng_string_t nested_name = {
            .data = (uint8_t *)nested->name,
            .size = (uint32_t)strlen(nested->name)
        };
        if (!dcmp_is_identifier_string(nested_name)
                || dcmp_is_generated_local_name(nested_name)
                || strcmp(nested->name, "lamda") == 0) {
            continue;
        }

        names[slot] = nested_name;
        name_set[slot] = true;
    }

    // Pass: infer root upvar names from nested foreach container usage.
    for (uint32_t i = 1; i < root->insts.count; i++) {
        uint32_t prev = root->insts.data[i - 1];
        uint32_t curr = root->insts.data[i];
        if ((prev & 0x3f) != OP_PUSH_FUNCTION) {
            continue;
        }
        uint8_t op = curr & 0x3f;
        if (op != OP_STORE_ROOT && op != OP_STORE_VAR) {
            continue;
        }

        ng_string_t guid = {0};
        if (!dcmp_try_const_string(root, NG_PARAM3(prev), &guid)) {
            continue;
        }

        int fi = dcmp_find_func_index_by_guid(dink, guid);
        if (fi < 0) {
            continue;
        }

        dink_func_t *nested = &dink->funcs.data[fi];
        uint32_t n = nested->consts.count;
        for (uint32_t j = 0; j + 3 < nested->insts.count; j++) {
            uint32_t i0 = nested->insts.data[j];
            uint32_t i1 = nested->insts.data[j + 1];
            uint32_t i2 = nested->insts.data[j + 2];
            uint32_t i3 = nested->insts.data[j + 3];
            if ((i0 & 0x3f) != OP_PUSH_UPVAR || (i1 & 0x3f) != OP_STORE_LOCAL) {
                continue;
            }
            if ((i2 & 0x3f) != OP_PUSH_LOCAL || (i3 & 0x3f) != OP_ITERATE) {
                continue;
            }

            uint32_t closure = NG_PARAM2(i0);
            uint32_t root_slot = NG_PARAM3(i0);
            uint32_t local_slot = NG_PARAM3(i1);
            if (closure != 1 || root_slot >= 256 || NG_PARAM3(i2) != local_slot) {
                continue;
            }
            if (name_set[root_slot]) {
                continue;
            }

            uint32_t first_body_ci = 0xFFFFFFFF;
            uint32_t scan_end = j + 4 + 30;
            if (scan_end > nested->insts.count) scan_end = nested->insts.count;
            for (uint32_t k = j + 4; k < scan_end; k++) {
                uint32_t ki = nested->insts.data[k];
                if (!dcmp_op_uses_const_pool(ki & 0x3f)) continue;
                uint32_t ci = NG_PARAM3(ki);
                if (ci >= n) continue;
                ng_value_t cv = nested->consts.data[ci];
                if (cv.type == NGString) {
                    first_body_ci = ci;
                    break;
                }
            }
            if (first_body_ci == 0xFFFFFFFF || first_body_ci == 0) {
                continue;
            }

            ng_string_t best = {0};
            uint32_t best_score = 0;
            for (uint32_t ci = 0; ci < first_body_ci && ci < n; ci++) {
                ng_value_t cv = nested->consts.data[ci];
                if (cv.type != NGString) continue;
                ng_string_t s = dcmp_normalize_symbol_name(*cv.value.string);
                if (!dcmp_is_identifier_string(s)
                        || dcmp_is_generated_local_name(s)
                        || dcmp_is_global_like_name(s)
                        || s.size <= 1) {
                    continue;
                }
                uint32_t score = s.size;
                for (uint32_t c = 0; c < s.size; c++) {
                    if (s.data[c] == '_') {
                        score += 2;
                        break;
                    }
                }
                if (score >= best_score) {
                    best_score = score;
                    best = s;
                }
            }

            if (best.size > 0) {
                names[root_slot] = best;
                name_set[root_slot] = true;
            }
        }
    }
}

static bool dcmp_try_find_root_upvar_name(dink_t *dink, const char *script_name, uint32_t slot, ng_string_t *out) {
    if (!dink || !script_name || slot >= 256) {
        return false;
    }

    for (uint32_t i = 1; i < dink->funcs.count; i++) {
        dink_func_t *f = &dink->funcs.data[i];
        if (!f->name || strcmp(f->name, "$root$") != 0) {
            continue;
        }
        if (!f->script_name || strcmp(f->script_name, script_name) != 0) {
            continue;
        }

        bool root_local_name_set[256] = {0};
        ng_string_t root_local_name[256] = {0};
        dcmp_root_collect_upvar_local_names(dink, f, root_local_name_set, root_local_name);
        if (root_local_name_set[slot]) {
            *out = root_local_name[slot];
            return true;
        }
        return false;
    }

    return false;
}

static int dcmp_find_func_index_by_guid(dink_t *dink, ng_string_t guid) {
    for (uint32_t i = 1; i < dink->funcs.count; i++) {
        dink_func_t *f = &dink->funcs.data[i];
        if (!f->uid) {
            continue;
        }
        if (str_cequals(guid, f->uid)) {
            return (int)i;
        }
    }
    return -1;
}

static void dcmp_try_emit_root_binding(
        dink_t *dink,
        dink_func_t *root,
        ng_string_t func_name,
        ng_string_t guid_name,
    dcmp_decompiler *parent,
        bool *emitted_func_index,
        FILE *file) {
    if (!dcmp_is_identifier_string(func_name)) {
        return;
    }
    int fi = dcmp_find_func_index_by_guid(dink, guid_name);
    if (fi < 0 || fi >= MAX_FUNCS) {
        return;
    }
    if (emitted_func_index[fi]) {
        return;
    }
    emitted_func_index[fi] = true;
    dcmp_emit_script_header_once(root->script_name);
    dcmp_decompile_func(dink, func_name, guid_name, file, parent);
}

static ng_string_t dcmp_root_simple_val_to_text(int kind, ng_string_t value) {
    switch (kind) {
        case 1:
        case 3:
        case 4:
        case 5:
            return value;
        case 2:
            return str_format(state.arena, "\"%.*s\"", (int)value.size, value.data);
        default:
            return NG_STRING("null");
    }
}

static ng_string_t dcmp_root_decompile_val_to_text(dink_t *dink, int kind, ng_string_t value) {
    if (kind == 4) {
        ng_string_t full = dcmp_root_inline_guid_lambda_full_text(dink, value);
        if (full.size > 0) {
            return full;
        }
        return dcmp_root_inline_guid_lambda_text(dink, value, 0);
    }
    return dcmp_root_simple_val_to_text(kind, value);
}

static ng_string_t dcmp_root_table_field_value_to_text(dink_t *dink, int kind, ng_string_t value) {
    ng_string_t text = dcmp_root_decompile_val_to_text(dink, kind, value);
    if (!text.data || text.size < 4 || text.data[0] != '@' || text.data[1] != '(') {
        return text;
    }

    uint32_t brace = 0;
    while (brace < text.size && text.data[brace] != '{') {
        brace++;
    }
    if (brace >= text.size) {
        return text;
    }

    ng_string_t out = NG_STRING("function");
    out = str_append(state.arena, out, (ng_string_t){ .data = text.data + 1, .size = brace - 1 });
    out = str_append(state.arena, out, NG_STRING(" "));
    out = str_append(state.arena, out, (ng_string_t){ .data = text.data + brace, .size = text.size - brace });
    return out;
}

static ng_string_t dcmp_root_indent_multiline_value(ng_string_t value, ng_string_t indent) {
    if (!value.data || value.size == 0 || indent.size == 0) {
        return value;
    }

    uint32_t newline_count = 0;
    for (uint32_t i = 0; i + 1 < value.size; i++) {
        if (value.data[i] == '\n') {
            newline_count++;
        }
    }
    if (newline_count == 0) {
        return value;
    }

    uint32_t out_size = value.size + newline_count * indent.size;
    uint8_t *out = ARENA_ALLOC_ARRAY(state.arena, uint8_t, out_size);
    uint32_t w = 0;
    for (uint32_t i = 0; i < value.size; i++) {
        out[w++] = value.data[i];
        if (value.data[i] == '\n' && i + 1 < value.size) {
            memcpy(out + w, indent.data, indent.size);
            w += indent.size;
        }
    }

    return (ng_string_t){ .data = out, .size = w };
}

static ng_string_t dcmp_root_normalize_multiline_value(ng_string_t value) {
    if (!value.data || value.size == 0) {
        return value;
    }
    bool has_newline = false;
    for (uint32_t i = 0; i < value.size; i++) {
        if (value.data[i] == '\n') {
            has_newline = true;
            break;
        }
    }
    if (!has_newline) {
        return value;
    }

    ng_string_t out = NG_STRING("");
    int depth = 0;
    uint32_t start = 0;
    while (start <= value.size) {
        uint32_t end = start;
        while (end < value.size && value.data[end] != '\n') {
            end++;
        }

        ng_string_t line = { .data = value.data + start, .size = end - start };
        uint32_t trim = 0;
        while (trim < line.size && (line.data[trim] == ' ' || line.data[trim] == '\t')) {
            trim++;
        }
        ng_string_t tline = { .data = line.data + trim, .size = line.size - trim };

        int line_depth = depth;
        if (tline.size > 0 && tline.data[0] == '}' && line_depth > 0) {
            line_depth--;
        }

        for (int i = 0; i < line_depth; i++) {
            out = str_append(state.arena, out, NG_STRING("    "));
        }
        out = str_append(state.arena, out, tline);

        if (end < value.size) {
            out = str_append(state.arena, out, NG_STRING("\n"));
        }

        for (uint32_t i = 0; i < tline.size; i++) {
            if (tline.data[i] == '{') {
                depth++;
            } else if (tline.data[i] == '}') {
                if (depth > 0) {
                    depth--;
                }
            }
        }

        if (end >= value.size) {
            break;
        }
        start = end + 1;
    }
    return out;
}

typedef enum dcmp_root_stmt_kind {
    DCMP_ROOT_STMT_UNKNOWN,
    DCMP_ROOT_STMT_IDENT,
    DCMP_ROOT_STMT_STRING,
    DCMP_ROOT_STMT_INT,
    DCMP_ROOT_STMT_EXPR,
    DCMP_ROOT_STMT_TABLE,
} dcmp_root_stmt_kind;

typedef struct dcmp_root_stmt_val {
    dcmp_root_stmt_kind kind;
    ng_string_t s;
    int i;
} dcmp_root_stmt_val;

#define DCMP_MAX_ROOT_TABLES 64
#define DCMP_MAX_ROOT_TABLE_FIELDS 256

typedef struct dcmp_root_table_entry {
    ng_string_t key;
    dcmp_root_stmt_val value;
} dcmp_root_table_entry;

typedef struct dcmp_root_table_builder {
    bool used;
    bool emitted;
    ng_string_t target;
    uint32_t count;
    dcmp_root_table_entry entries[DCMP_MAX_ROOT_TABLE_FIELDS];
} dcmp_root_table_builder;

static int dcmp_root_find_or_add_table_builder(
        dcmp_root_table_builder *tables,
        int *next_table_id,
        ng_string_t target) {
    for (int i = 0; i < *next_table_id; i++) {
        if (tables[i].used && dcmp_ng_string_equal(tables[i].target, target)) {
            return i;
        }
    }
    if (*next_table_id >= DCMP_MAX_ROOT_TABLES) {
        return -1;
    }
    int tid = (*next_table_id)++;
    tables[tid].used = true;
    tables[tid].target = target;
    tables[tid].count = 0;
    tables[tid].emitted = false;
    return tid;
}

static ng_string_t dcmp_root_stmt_val_to_text(dcmp_root_stmt_val v) {
    switch (v.kind) {
        case DCMP_ROOT_STMT_IDENT:
        case DCMP_ROOT_STMT_EXPR:
            return v.s;
        case DCMP_ROOT_STMT_STRING:
            return str_format(state.arena, "\"%.*s\"", (int)v.s.size, v.s.data);
        case DCMP_ROOT_STMT_INT:
            if (v.i >= 256 || v.i <= -256) {
                return str_format(state.arena, "0x%X", (uint32_t)v.i);
            }
            return str_format(state.arena, "%d", v.i);
        case DCMP_ROOT_STMT_TABLE:
            if (v.s.size > 0) {
                return v.s;
            }
            return NG_STRING("{}");
        default:
            break;
    }
    return NG_STRING("null");
}

static ng_string_t dcmp_root_table_key_to_text(ng_string_t key) {
    if (dcmp_string_has_space(key)) {
        return str_format(state.arena, "\"%.*s\"", (int)key.size, key.data);
    }
    return key;
}

static void dcmp_root_print_multiline_with_prefix(const char *prefix, ng_string_t text) {
    uint32_t start = 0;
    while (start < text.size) {
        uint32_t end = start;
        while (end < text.size && text.data[end] != '\n') {
            end++;
        }
        fprintf(stdout, "%s%.*s\n", prefix ? prefix : "", (int)(end - start), text.data + start);
        if (end >= text.size) {
            break;
        }
        start = end + 1;
    }
}

static void dcmp_root_emit_stmt(bool guard_open, ng_string_t stmt) {
    dcmp_root_print_multiline_with_prefix(guard_open ? "    " : "", stmt);
}

static ng_string_t dcmp_root_key_to_ident_or_text(dcmp_root_stmt_val key) {
    if (key.kind == DCMP_ROOT_STMT_STRING) {
        return dcmp_root_table_key_to_text(key.s);
    }
    return dcmp_root_stmt_val_to_text(key);
}

static ng_string_t dcmp_root_inline_guid_lambda_text(dink_t *dink, ng_string_t guid, uint16_t indent) {
    (void)indent;
    dink_func_t *f = 0;
    for (uint32_t i = 1; i < dink->funcs.count; i++) {
        if (str_cequals(guid, dink->funcs.data[i].uid)) {
            f = &dink->funcs.data[i];
            break;
        }
    }
    if (!f) {
        return guid;
    }

    ng_string_t params = NG_STRING("");
    ng_string_t args = NG_STRING("");
    for (uint32_t i = 0; i < f->param_count; i++) {
        ng_string_t p = str_format(state.arena, "param%u", i);
        params = str_format(state.arena, "%.*s%.*s%s", (int)params.size, params.data, (int)p.size, p.data, (i + 1 < f->param_count) ? ", " : "");
        args = str_format(state.arena, "%.*s%.*s%s", (int)args.size, args.data, (int)p.size, p.data, (i + 1 < f->param_count) ? ", " : "");
    }

    return str_format(state.arena, "@(%.*s) %.*s(%.*s)",
            (int)params.size, params.data,
            (int)guid.size, guid.data,
            (int)args.size, args.data);
}

static ng_string_t dcmp_root_inline_guid_lambda_full_text(dink_t *dink, ng_string_t guid) {
    dink_func_t *f = 0;
    for (uint32_t i = 1; i < dink->funcs.count; i++) {
        if (str_cequals(guid, dink->funcs.data[i].uid)) {
            f = &dink->funcs.data[i];
            break;
        }
    }
    if (!f) {
        return (ng_string_t){0};
    }

    fflush(stdout);
    int saved_stdout = dup(fileno(stdout));
    if (saved_stdout < 0) {
        return (ng_string_t){0};
    }

    FILE *capture = tmpfile();
    if (!capture) {
        close(saved_stdout);
        return (ng_string_t){0};
    }

    if (dup2(fileno(capture), fileno(stdout)) < 0) {
        fclose(capture);
        close(saved_stdout);
        return (ng_string_t){0};
    }

    dcmp_decompile_func(dink, NG_STRING("__inline__"), guid, NULL, dcmp_active_decompiler);

    fflush(stdout);
    (void)dup2(saved_stdout, fileno(stdout));
    close(saved_stdout);

    if (fseek(capture, 0, SEEK_END) != 0) {
        fclose(capture);
        return (ng_string_t){0};
    }
    long size = ftell(capture);
    if (size <= 0) {
        fclose(capture);
        return (ng_string_t){0};
    }
    rewind(capture);

    char *buffer = malloc((size_t)size + 1);
    if (!buffer) {
        fclose(capture);
        return (ng_string_t){0};
    }
    size_t read_size = fread(buffer, 1, (size_t)size, capture);
    buffer[read_size] = 0;
    fclose(capture);

    char *func_kw = strstr(buffer, "function ");
    char *open_paren = func_kw ? strchr(func_kw, '(') : NULL;
    char *close_paren = open_paren ? strchr(open_paren, ')') : NULL;
    char *open_brace = close_paren ? strchr(close_paren, '{') : NULL;
    char *close_brace = open_brace ? strrchr(open_brace, '}') : NULL;
    if (!func_kw || !open_paren || !close_paren || !open_brace || !close_brace || close_brace < open_brace) {
        free(buffer);
        return (ng_string_t){0};
    }

    size_t params_len = (size_t)(close_paren - open_paren - 1);
    size_t body_len = (size_t)(close_brace - open_brace + 1);
    size_t lambda_len = 2 + params_len + 1 + body_len;
    char *lambda_data = ARENA_ALLOC_ARRAY(state.arena, char, lambda_len);
    size_t pos = 0;
    lambda_data[pos++] = '@';
    lambda_data[pos++] = '(';
    memcpy(lambda_data + pos, open_paren + 1, params_len);
    pos += params_len;
    lambda_data[pos++] = ')';
    memcpy(lambda_data + pos, open_brace, body_len);

    free(buffer);
    return (ng_string_t){ .data = (uint8_t *)lambda_data, .size = (uint32_t)lambda_len };
}

static bool dcmp_root_allow_full_inline(const char *script_name) {
    (void)script_name;
    return true;
}

static bool dcmp_root_target_matches_script_name(ng_string_t target, const char *script_name) {
    if (!script_name || !target.data || target.size == 0) {
        return false;
    }
    const char *dot = strchr(script_name, '.');
    size_t script_len = dot ? (size_t)(dot - script_name) : strlen(script_name);
    return script_len == target.size && memcmp(target.data, script_name, script_len) == 0;
}

static void dcmp_root_emit_table_literal(
        dcmp_root_table_builder *builder,
        bool guard_open) {
    const char* base_indent = guard_open ? "    " : "";
    const char* field_indent = guard_open ? "        " : "    ";
    if (dcmp_is_identifier_string(builder->target)) {
        fprintf(stdout, "%s%.*s <- {\n", base_indent, (int)builder->target.size, builder->target.data);
    } else {
        fprintf(stdout, "%s\"%.*s\" <- {\n", base_indent, (int)builder->target.size, builder->target.data);
    }
    for (uint32_t i = 0; i < builder->count; i++) {
        dcmp_root_table_entry *e = &builder->entries[i];
        ng_string_t value_t = dcmp_root_stmt_val_to_text(e->value);
        if (value_t.data && value_t.size >= 3 && value_t.data[0] == '@' && value_t.data[1] == '(') {
            uint32_t brace = 0;
            while (brace < value_t.size && value_t.data[brace] != '{') {
                brace++;
            }
            if (brace < value_t.size) {
                ng_string_t converted = NG_STRING("function");
                converted = str_append(state.arena, converted, (ng_string_t){ .data = value_t.data + 1, .size = brace - 1 });
                converted = str_append(state.arena, converted, NG_STRING(" "));
                converted = str_append(state.arena, converted, (ng_string_t){ .data = value_t.data + brace, .size = value_t.size - brace });
                value_t = converted;
            }
        }
        ng_string_t key_t = dcmp_root_table_key_to_text(e->key);
        {
            uint32_t line_start = 0;
            uint32_t line_end = 0;
            while (line_end < value_t.size && value_t.data[line_end] != '\n') {
                line_end++;
            }
            fprintf(stdout, "%s%.*s <- %.*s\n", field_indent, (int)key_t.size, key_t.data, (int)(line_end - line_start), value_t.data + line_start);
            if (line_end < value_t.size) {
                ng_string_t rest = {
                    .data = value_t.data + line_end + 1,
                    .size = value_t.size - line_end - 1
                };
                dcmp_root_print_multiline_with_prefix(field_indent, rest);
            }
        }
    }
    fprintf(stdout, "%s}\n", base_indent);
}

static uint32_t dcmp_emit_root_prelude_from_bytecode(dink_t *dink, dink_func_t *func) {
    dcmp_root_stmt_val stack[MAX_STACK_SIZE];
    uint32_t sp = 0;
    bool emitted_any = false;
    bool guard_open = false;
    uint32_t guard_end = 0;
    dcmp_root_table_builder tables[DCMP_MAX_ROOT_TABLES] = {0};
    int next_table_id = 0;

    for (uint32_t i = 0; i < func->insts.count; i++) {
        uint32_t inst = func->insts.data[i];
        uint8_t op = inst & 0x3f;

        if (guard_open && i >= guard_end) {
            fprintf(stdout, "}\n");
            guard_open = false;
        }

        // Stop only when root starts binding top-level functions (STORE_* of inline function expr).
        // Plain root assignments can appear before table/call prelude and should not stop this pass.
        if (op == OP_STORE_ROOT || op == OP_STORE_VAR) {
            if (sp > 0 && stack[sp - 1].kind == DCMP_ROOT_STMT_EXPR) {
                ng_string_t top = stack[sp - 1].s;
                if (top.size >= 8 && memcmp(top.data, "function", 8) == 0) {
                    break;
                }
            }
        }

        switch (op) {
            case OP_PUSH_CONST: {
                dcmp_root_stmt_val v = { .kind = DCMP_ROOT_STMT_UNKNOWN };
                if (NG_PARAM3(inst) < func->consts.count) {
                    ng_value_t c = func->consts.data[NG_PARAM3(inst)];
                    if (c.type == NGString) {
                        v.kind = DCMP_ROOT_STMT_STRING;
                        v.s = *c.value.string;
                    } else if (c.type == NGInteger) {
                        v.kind = DCMP_ROOT_STMT_INT;
                        v.i = c.value.integer;
                    }
                }
                if (sp < MAX_STACK_SIZE) stack[sp++] = v;
                break;
            }
            case OP_PUSH_VAR: {
                dcmp_root_stmt_val v = { .kind = DCMP_ROOT_STMT_UNKNOWN };
                ng_string_t s = {0};
                if (dcmp_try_const_string(func, NG_PARAM3(inst), &s)) {
                    v.kind = DCMP_ROOT_STMT_IDENT;
                    v.s = s;
                }
                if (sp < MAX_STACK_SIZE) stack[sp++] = v;
                break;
            }
            case OP_PUSH_GLOBAL:
            case OP_PUSH_GLOBALREF: {
                dcmp_root_stmt_val v = { .kind = DCMP_ROOT_STMT_UNKNOWN };
                ng_string_t s = {0};
                if (dcmp_try_const_string(func, NG_PARAM3(inst), &s)) {
                    v.kind = DCMP_ROOT_STMT_IDENT;
                    v.s = s;
                }
                if (sp < MAX_STACK_SIZE) stack[sp++] = v;
                break;
            }
            case OP_PUSH_FUNCTION: {
                dcmp_root_stmt_val v = { .kind = DCMP_ROOT_STMT_UNKNOWN };
                ng_string_t s = {0};
                if (dcmp_try_const_string(func, NG_PARAM3(inst), &s)) {
                    v.kind = DCMP_ROOT_STMT_EXPR;
                    ng_string_t full = {0};
                    if (dcmp_root_allow_full_inline(func->script_name)) {
                        full = dcmp_root_inline_guid_lambda_full_text(dink, s);
                    }
                    if (full.size > 0) {
                        v.s = full;
                    } else {
                        v.s = dcmp_root_inline_guid_lambda_text(dink, s, guard_open ? 2 : 1);
                    }
                }
                if (sp < MAX_STACK_SIZE) stack[sp++] = v;
                break;
            }
            case OP_PUSH_NULL:
                if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_stmt_val){ .kind = DCMP_ROOT_STMT_UNKNOWN };
                break;
            case OP_DUP_TOP:
                if (sp > 0 && sp < MAX_STACK_SIZE) {
                    stack[sp] = stack[sp - 1];
                    sp++;
                }
                break;
            case OP_NEW_ARRAY: {
                uint32_t n = 0;
                uint32_t ci = NG_PARAM3(inst);
                if (ci < func->consts.count) {
                    ng_value_t c = func->consts.data[ci];
                    if (c.type == NGInteger && c.value.integer > 0) {
                        n = (uint32_t)c.value.integer;
                    }
                }
                dcmp_root_stmt_val items[64] = {0};
                uint32_t m = n > 64 ? 64 : n;
                for (uint32_t a = 0; a < m; a++) {
                    if (sp > 0) {
                        items[m - a - 1] = stack[--sp];
                    }
                }
                while (n-- > m && sp > 0) {
                    sp--;
                }
                if (sp < MAX_STACK_SIZE) {
                    ng_string_t expr = NG_STRING("[");
                    for (uint32_t a = 0; a < m; a++) {
                        ng_string_t at = dcmp_root_stmt_val_to_text(items[a]);
                        expr = str_append(state.arena, expr, at);
                        if (a + 1 < m) {
                            expr = str_append(state.arena, expr, NG_STRING(", "));
                        }
                    }
                    expr = str_append(state.arena, expr, NG_STRING("]"));
                    stack[sp++] = (dcmp_root_stmt_val){ .kind = DCMP_ROOT_STMT_EXPR, .s = expr };
                }
                break;
            }
            case OP_NEW_TABLE: {
                if (NG_PARAM3(inst) == 0) {
                    ng_string_t target = {0};
                    if (sp > 0 && stack[sp - 1].kind == DCMP_ROOT_STMT_STRING) {
                        target = stack[sp - 1].s;
                    }

                    int tid = -1;
                    tid = dcmp_root_find_or_add_table_builder(tables, &next_table_id, target);
                    if (sp < MAX_STACK_SIZE) {
                        stack[sp++] = (dcmp_root_stmt_val){ .kind = DCMP_ROOT_STMT_TABLE, .s = target, .i = tid };
                    }
                } else if (NG_PARAM3(inst) == 1) {
                    if (sp > 0 && stack[sp - 1].kind == DCMP_ROOT_STMT_TABLE) {
                        dcmp_root_stmt_val tv = stack[sp - 1];
                        int tid = tv.i;
                        if (tid >= 0 && tid < DCMP_MAX_ROOT_TABLES
                                && tables[tid].used
                                && !tables[tid].emitted
                                && tables[tid].target.size > 0
                                && !dcmp_root_target_matches_script_name(tables[tid].target, func->script_name)) {
                            dcmp_root_emit_table_literal(&tables[tid], guard_open);
                            tables[tid].emitted = true;
                            emitted_any = true;
                        }
                    }
                }
                break;
            }
            case OP_POP:
                if (sp > 0) sp--;
                break;
            case OP_JUMP_TRUE: {
                // Prelude pass should not synthesize conditional blocks.
                // It only tracks stack/value flow and lets the main root pass emit control-flow.
                if (sp > 0) sp--;
                int jump_amount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
                if (jump_amount > 0) i += (uint32_t)jump_amount;
                break;
            }
            case OP_JUMP_FALSE: {
                // Conditional block: pop condition and skip forward over the body.
                // The main pass handles emitting the content of the conditional.
                if (sp > 0) sp--;
                int jump_amount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
                if (jump_amount > 0) i += (uint32_t)jump_amount;
                break;
            }
            case OP_JUMP: {
                // Unconditional forward jump (e.g. end of then-branch skipping else).
                int jump_amount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
                if (jump_amount > 0) i += (uint32_t)jump_amount;
                break;
            }
            case OP_CALL: {
                uint32_t argc = NG_PARAM3(inst);
                if (sp < argc + 1) {
                    sp = 0;
                    break;
                }
                dcmp_root_stmt_val callee = stack[--sp];
                dcmp_root_stmt_val args[32] = {0};
                uint32_t n = argc > 32 ? 32 : argc;
                for (uint32_t a = 0; a < n; a++) {
                    args[n - a - 1] = stack[--sp];
                }
                for (uint32_t a = n; a < argc && sp > 0; a++) {
                    sp--;
                }

                // Skip the prelude form `_defineRoom("Name", RoomVar)`.
                // The root pass emits the preferred inline form `_defineRoom("Name", { ... })`.
                if (callee.kind == DCMP_ROOT_STMT_IDENT
                        && callee.s.size == 11
                        && memcmp(callee.s.data, "_defineRoom", 11) == 0
                        && n >= 2
                        && args[1].kind == DCMP_ROOT_STMT_TABLE) {
                    break;
                }

                ng_string_t callee_text = dcmp_root_stmt_val_to_text(callee);
                ng_string_t expr = str_append(state.arena, callee_text, NG_STRING("("));
                for (uint32_t a = 0; a < n; a++) {
                    ng_string_t at = dcmp_root_stmt_val_to_text(args[a]);
                    expr = str_append(state.arena, expr, at);
                    if (a + 1 < n) {
                        expr = str_append(state.arena, expr, NG_STRING(", "));
                    }
                }
                expr = str_append(state.arena, expr, NG_STRING(")"));

                dcmp_root_emit_stmt(guard_open, expr);
                emitted_any = true;
                break;
            }
            case OP_FCALL: {
                uint32_t argc = NG_PARAM3(inst);
                if (sp < argc + 1) {
                    sp = 0;
                    break;
                }
                dcmp_root_stmt_val callee = stack[--sp];
                dcmp_root_stmt_val args[32] = {0};
                uint32_t n = argc > 32 ? 32 : argc;
                for (uint32_t a = 0; a < n; a++) {
                    args[n - a - 1] = stack[--sp];
                }
                for (uint32_t a = n; a < argc && sp > 0; a++) {
                    sp--;
                }

                ng_string_t callee_text = dcmp_root_stmt_val_to_text(callee);
                ng_string_t expr = str_append(state.arena, callee_text, NG_STRING("("));
                for (uint32_t a = 0; a < n; a++) {
                    ng_string_t at = dcmp_root_stmt_val_to_text(args[a]);
                    expr = str_append(state.arena, expr, at);
                    if (a + 1 < n) {
                        expr = str_append(state.arena, expr, NG_STRING(", "));
                    }
                }
                expr = str_append(state.arena, expr, NG_STRING(")"));

                if (sp < MAX_STACK_SIZE) {
                    stack[sp++] = (dcmp_root_stmt_val){ .kind = DCMP_ROOT_STMT_EXPR, .s = expr };
                }
                break;
            }
            case OP_NEW_THIS_SLOT: {
                if (sp < 2) {
                    sp = 0;
                    break;
                }
                dcmp_root_stmt_val key = stack[--sp];
                dcmp_root_stmt_val value = stack[--sp];
                // Don't emit here - let the main pass handle OP_NEW_THIS_SLOT output
                // The prelude pass just consumes the stack values for proper stack state
                break;
            }
            case OP_NEW_SLOT: {
                ng_string_t key = {0};
                dcmp_root_stmt_val key_v = { .kind = DCMP_ROOT_STMT_UNKNOWN };
                if (NG_PARAM3(inst) == 0x1ff) {
                    if (sp < 3) {
                        sp = 0;
                        break;
                    }
                    key_v = stack[--sp];
                } else if (dcmp_try_const_string(func, NG_PARAM3(inst), &key)) {
                    key_v.kind = DCMP_ROOT_STMT_STRING;
                    key_v.s = key;
                }
                if (sp < 2) {
                    sp = 0;
                    break;
                }
                dcmp_root_stmt_val value = stack[--sp];
                dcmp_root_stmt_val table = stack[--sp];

                if (table.kind == DCMP_ROOT_STMT_TABLE
                        && table.i >= 0
                        && table.i < DCMP_MAX_ROOT_TABLES
                        && tables[table.i].used
                        && key_v.kind == DCMP_ROOT_STMT_STRING) {
                    dcmp_root_table_builder *tb = &tables[table.i];
                    if (tb->count < DCMP_MAX_ROOT_TABLE_FIELDS) {
                        tb->entries[tb->count].key = key_v.s;
                        tb->entries[tb->count].value = value;
                        tb->count++;
                    }
                    break;
                }

                // If this is still a tracked table builder but key is not resolvable,
                // skip fallback text emission to avoid giant synthetic statements.
                if (table.kind == DCMP_ROOT_STMT_TABLE) {
                    break;
                }

                if (table.kind == DCMP_ROOT_STMT_STRING && key_v.kind == DCMP_ROOT_STMT_STRING) {
                    int tid = dcmp_root_find_or_add_table_builder(tables, &next_table_id, table.s);
                    if (tid >= 0 && tables[tid].count < DCMP_MAX_ROOT_TABLE_FIELDS) {
                        tables[tid].entries[tables[tid].count].key = key_v.s;
                        tables[tid].entries[tables[tid].count].value = value;
                        tables[tid].count++;
                    }
                    break;
                }

                ng_string_t table_t = dcmp_root_stmt_val_to_text(table);
                ng_string_t value_t = dcmp_root_stmt_val_to_text(value);
                ng_string_t stmt = {0};
                if (key_v.kind == DCMP_ROOT_STMT_STRING && dcmp_is_identifier_string(key_v.s)) {
                    stmt = str_append(state.arena, table_t, NG_STRING("."));
                    stmt = str_append(state.arena, stmt, key_v.s);
                    stmt = str_append(state.arena, stmt, NG_STRING(" = "));
                    stmt = str_append(state.arena, stmt, value_t);
                } else {
                    ng_string_t key_t = dcmp_root_stmt_val_to_text(key_v);
                    stmt = str_append(state.arena, table_t, NG_STRING("["));
                    stmt = str_append(state.arena, stmt, key_t);
                    stmt = str_append(state.arena, stmt, NG_STRING("] = "));
                    stmt = str_append(state.arena, stmt, value_t);
                }
                dcmp_root_emit_stmt(guard_open, stmt);
                emitted_any = true;
                break;
            }
            case OP_STORE_INDEXED: {
                if (sp < 2) {
                    sp = 0;
                    break;
                }
                dcmp_root_stmt_val index = stack[--sp];
                dcmp_root_stmt_val table = stack[--sp];
                ng_string_t table_t = dcmp_root_stmt_val_to_text(table);
                ng_string_t index_t = dcmp_root_stmt_val_to_text(index);
                bool index_is_dot = index.kind == DCMP_ROOT_STMT_STRING
                    && !dcmp_string_has_space(index.s);
                if (NG_PARAM3(inst) == 2) {
                    ng_string_t stmt = str_append(state.arena, NG_STRING("delete "), table_t);
                    if (index_is_dot) {
                        stmt = str_append(state.arena, stmt, NG_STRING("."));
                        stmt = str_append(state.arena, stmt, index.s);
                    } else {
                        stmt = str_append(state.arena, stmt, NG_STRING("["));
                        stmt = str_append(state.arena, stmt, index_t);
                        stmt = str_append(state.arena, stmt, NG_STRING("]"));
                    }
                    dcmp_root_emit_stmt(guard_open, stmt);
                    emitted_any = true;
                    break;
                }
                if (sp == 0) {
                    break;
                }
                dcmp_root_stmt_val value = stack[--sp];
                ng_string_t value_t = dcmp_root_stmt_val_to_text(value);
                ng_string_t stmt = table_t;
                if (index_is_dot) {
                    stmt = str_append(state.arena, stmt, NG_STRING("."));
                    stmt = str_append(state.arena, stmt, index.s);
                    stmt = str_append(state.arena, stmt, NG_STRING(" = "));
                } else {
                    stmt = str_append(state.arena, stmt, NG_STRING("["));
                    stmt = str_append(state.arena, stmt, index_t);
                    stmt = str_append(state.arena, stmt, NG_STRING("] = "));
                }
                stmt = str_append(state.arena, stmt, value_t);
                dcmp_root_emit_stmt(guard_open, stmt);
                emitted_any = true;
                break;
            }
            default:
                break;
        }
    }

    if (guard_open) {
        fprintf(stdout, "}\n");
    }

    for (int tid = 0; tid < next_table_id; tid++) {
        if (!tables[tid].used || tables[tid].emitted || tables[tid].target.size == 0 || tables[tid].count == 0) {
            continue;
        }
        if (dcmp_root_target_matches_script_name(tables[tid].target, func->script_name)) {
            continue;
        }
        dcmp_root_emit_table_literal(&tables[tid], false);
        tables[tid].emitted = true;
        emitted_any = true;
    }

    return emitted_any;
}

/// @brief Decompile the root function of a script and write the output to a .dinky file
/// @param dink The dink instance
/// @param func The root function to decompile
/// @param file The file to write the output to
static void dcmp_decompile_root(dink_t* dink, dink_func_t* func, FILE* file) {
    typedef enum dcmp_root_val_kind {
        DCMP_ROOT_UNKNOWN,
        DCMP_ROOT_IDENT,
        DCMP_ROOT_STRING,
        DCMP_ROOT_EXPR,
        DCMP_ROOT_FUNC_GUID,
        DCMP_ROOT_TABLE,
    } dcmp_root_val_kind;

    typedef struct dcmp_root_val {
        dcmp_root_val_kind kind;
        ng_string_t str;
    } dcmp_root_val;

    dcmp_root_val stack[MAX_STACK_SIZE];
    uint32_t sp = 0;
    bool emitted_func_index[MAX_FUNCS];
    memset(emitted_func_index, 0, sizeof(emitted_func_index));
    bool root_local_name_set[256] = {0};
    ng_string_t root_local_name[256] = {0};

    dcmp_root_val root_unknown = { .kind = DCMP_ROOT_UNKNOWN };

    dcmp_root_collect_upvar_local_names(dink, func, root_local_name_set, root_local_name);

    arena_t *root_arena = arena_init(MB(1));
    dcmp_decompiler *root_decompiler = dcmp_init(root_arena, dink, func);
    for (uint32_t slot = 0; slot < 256; slot++) {
        if (root_local_name_set[slot]) {
            root_decompiler->local_name_set[slot] = true;
            root_decompiler->local_name[slot] = root_local_name[slot];
        }
    }
    dcmp_infer_slot_names_from_bytecode(root_decompiler);

    dcmp_decompiler *prev_active = dcmp_active_decompiler;
    dcmp_active_decompiler = root_decompiler;

    (void)dcmp_emit_root_prelude_from_bytecode(dink, func);

    bool guard_open = false;
    uint32_t guard_end = 0;

    for (uint32_t i = 0; i < func->insts.count; i++) {
        uint32_t inst = func->insts.data[i];
        uint8_t op = inst & 0x3f;

        if (guard_open && i >= guard_end) {
            fprintf(stdout, "}\n");
            guard_open = false;
        }

        switch (op) {
            case OP_JUMP_FALSE: {
                dcmp_root_val cond = root_unknown;
                if (sp > 0) cond = stack[--sp];
                ng_string_t cond_text = dcmp_root_decompile_val_to_text(dink, cond.kind, cond.str);
                if (cond_text.size == 0) {
                    cond_text = NG_STRING("?");
                }
                fprintf(stdout, "if(%.*s) {\n", (int)cond_text.size, cond_text.data);
                guard_open = true;
                int jump_amount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
                guard_end = i + 1 + (uint32_t)jump_amount;
                break;
            }
            case OP_JUMP: {
                if (guard_open) {
                    fprintf(stdout, "}\n");
                    guard_open = false;
                }
                int jump_amount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
                if (jump_amount > 0) i += (uint32_t)jump_amount;
                break;
            }
            case OP_PUSH_FUNCTION: {
                ng_string_t guid = {0};
                if (dcmp_try_const_string(func, NG_PARAM3(inst), &guid)) {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_FUNC_GUID, .str = guid };
                } else {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                }
                break;
            }
            case OP_PUSH_CONST: {
                uint32_t ci = NG_PARAM3(inst);
                if (ci < func->consts.count) {
                    ng_value_t c = func->consts.data[ci];
                    if (c.type == NGString) {
                        if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_STRING, .str = *c.value.string };
                    } else if (c.type == NGInteger) {
                        if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_EXPR, .str = str_format(state.arena, "%d", c.value.integer) };
                    } else {
                        if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                    }
                } else {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                }
                break;
            }
            case OP_PUSH_NULL:
                if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_EXPR, .str = NG_STRING("null") };
                break;
            case OP_PUSH_LOCAL:
            case OP_PUSH_UPVAR:
            case OP_PUSH_LOCALREF:
            case OP_PUSH_UPVARREF:
            case OP_PUSH_VARREF:
            case OP_PUSH_INDEXREF:
            case OP_CLONE:
                if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                break;

            case OP_PUSH_VAR: {
                ng_string_t s = {0};
                if (dcmp_try_const_string(func, NG_PARAM3(inst), &s)) {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_IDENT, .str = s };
                } else {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                }
                break;
            }

            case OP_PUSH_GLOBAL:
            case OP_PUSH_GLOBALREF: {
                ng_string_t s = {0};
                if (dcmp_try_const_string(func, NG_PARAM3(inst), &s)) {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_IDENT, .str = s };
                } else {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                }
                break;
            }

            case OP_DUP_TOP:
                if (sp > 0 && sp < MAX_STACK_SIZE) stack[sp] = stack[sp - 1], sp++;
                break;

            case OP_POP:
                if (sp > 0) sp--;
                break;

            case OP_UNOT:
            case OP_UMINUS:
            case OP_UONECOMP:
                if (sp > 0) {
                    sp--;
                    if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                }
                break;

            case OP_MATH:
            case OP_LAND:
            case OP_LOR:
            case OP_TERNARY:
                if (sp > 0) sp--;
                if (sp > 0) sp--;
                if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                break;

            case OP_INDEX: {
                if ((NG_PARAM1(inst) & 2) == 0 && sp > 0) {
                    sp--;
                }
                if (sp > 0) sp--;
                if (sp < MAX_STACK_SIZE) stack[sp++] = root_unknown;
                break;
            }

            case OP_NEW_ARRAY: {
                uint32_t n = 0;
                uint32_t ci = NG_PARAM3(inst);
                if (ci < func->consts.count) {
                    ng_value_t c = func->consts.data[ci];
                    if (c.type == NGInteger && c.value.integer > 0) {
                        n = (uint32_t)c.value.integer;
                    }
                }
                dcmp_root_val items[64] = {0};
                uint32_t m = n > 64 ? 64 : n;
                for (uint32_t a = 0; a < m; a++) {
                    items[m - a - 1] = sp > 0 ? stack[--sp] : root_unknown;
                }
                while (n-- > m && sp > 0) sp--;
                bool multiline = false;
                for (uint32_t a = 0; a < m; a++) {
                    ng_string_t at = dcmp_root_decompile_val_to_text(dink, items[a].kind, items[a].str);
                    for (uint32_t j = 0; j < at.size; j++) {
                        if (at.data[j] == '\n') {
                            multiline = true;
                            break;
                        }
                    }
                }

                ng_string_t expr = NG_STRING("[");
                if (multiline && m > 0) {
                    for (uint32_t a = 0; a < m; a++) {
                        ng_string_t at_raw = dcmp_root_decompile_val_to_text(dink, items[a].kind, items[a].str);
                        ng_string_t at_norm = dcmp_root_normalize_multiline_value(at_raw);
                        ng_string_t at = dcmp_root_indent_multiline_value(at_norm, NG_STRING("    "));
                        expr = str_append(state.arena, expr, NG_STRING("\n    "));
                        expr = str_append(state.arena, expr, at);
                        if (a + 1 < m) {
                            expr = str_append(state.arena, expr, NG_STRING(","));
                        }
                    }
                    expr = str_append(state.arena, expr, NG_STRING("\n]"));
                } else {
                    for (uint32_t a = 0; a < m; a++) {
                        ng_string_t at = dcmp_root_decompile_val_to_text(dink, items[a].kind, items[a].str);
                        expr = str_append(state.arena, expr, at);
                        if (a + 1 < m) {
                            expr = str_append(state.arena, expr, NG_STRING(", "));
                        }
                    }
                    expr = str_append(state.arena, expr, NG_STRING("]"));
                }
                if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_EXPR, .str = expr };
                break;
            }

            case OP_NEW_TABLE:
                if (NG_PARAM3(inst) == 0) {
                    if (sp < MAX_STACK_SIZE) stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_TABLE, .str = NG_STRING("{}") };
                }
                break;

            case OP_FCALL: {
                uint32_t argc = NG_PARAM3(inst);
                dcmp_root_val callee = sp > 0 ? stack[--sp] : root_unknown;
                dcmp_root_val args[32] = {0};
                uint32_t n = argc > 32 ? 32 : argc;
                for (uint32_t a = 0; a < n; a++) {
                    args[n - a - 1] = sp > 0 ? stack[--sp] : root_unknown;
                }
                while (argc-- > n && sp > 0) sp--;

                if ((callee.kind == DCMP_ROOT_IDENT || callee.kind == DCMP_ROOT_EXPR) && sp < MAX_STACK_SIZE) {
                    ng_string_t expr = str_append(state.arena, callee.str, NG_STRING("("));
                    for (uint32_t a = 0; a < n; a++) {
                        ng_string_t at = dcmp_root_decompile_val_to_text(dink, args[a].kind, args[a].str);
                        expr = str_append(state.arena, expr, at);
                        if (a + 1 < n) {
                            expr = str_append(state.arena, expr, NG_STRING(", "));
                        }
                    }
                    expr = str_append(state.arena, expr, NG_STRING(")"));
                    stack[sp++] = (dcmp_root_val){ .kind = DCMP_ROOT_EXPR, .str = expr };
                } else if (sp < MAX_STACK_SIZE) {
                    stack[sp++] = root_unknown;
                }
                break;
            }

            case OP_CALL:
            case OP_CALLINDEXED: {
                uint32_t argc = NG_PARAM3(inst);
                dcmp_root_val callee = sp > 0 ? stack[--sp] : root_unknown;
                dcmp_root_val args[32] = {0};
                uint32_t n = argc > 32 ? 32 : argc;
                for (uint32_t a = 0; a < n; a++) {
                    args[n - a - 1] = sp > 0 ? stack[--sp] : root_unknown;
                }
                while (argc-- > n && sp > 0) sp--;
                if (callee.kind == DCMP_ROOT_IDENT || callee.kind == DCMP_ROOT_EXPR) {
                    ng_string_t expr = str_append(state.arena, callee.str, NG_STRING("("));
                    for (uint32_t a = 0; a < n; a++) {
                        ng_string_t at = dcmp_root_decompile_val_to_text(dink, args[a].kind, args[a].str);
                        expr = str_append(state.arena, expr, at);
                        if (a + 1 < n) {
                            expr = str_append(state.arena, expr, NG_STRING(", "));
                        }
                    }
                    expr = str_append(state.arena, expr, NG_STRING(")"));
                    fprintf(stdout, "%s%.*s\n", guard_open ? "    " : "", (int)expr.size, expr.data);
                }
                break;
            }

            case OP_STORE_ROOT:
            case OP_STORE_VAR: {
                dcmp_root_val value = root_unknown;
                if (sp > 0) value = stack[--sp];
                ng_string_t func_name = {0};
                if (dcmp_try_const_string(func, NG_PARAM3(inst), &func_name)) {
                    if (value.kind == DCMP_ROOT_FUNC_GUID) {
                        dcmp_try_emit_root_binding(dink, func, func_name, value.str, root_decompiler, emitted_func_index, file);
                    } else if (value.kind == DCMP_ROOT_STRING || value.kind == DCMP_ROOT_EXPR || value.kind == DCMP_ROOT_IDENT || value.kind == DCMP_ROOT_TABLE) {
                        ng_string_t rhs = dcmp_root_decompile_val_to_text(dink, value.kind, value.str);
                        fprintf(stdout, "%s%.*s = %.*s\n", guard_open ? "    " : "", (int)func_name.size, func_name.data, (int)rhs.size, rhs.data);
                    }
                }
                break;
            }

            case OP_STORE_UPVAR:
                if (sp > 0) sp--;
                break;

            case OP_STORE_LOCAL: {
                dcmp_root_val value = root_unknown;
                if (sp > 0) value = stack[--sp];

                uint32_t slot = NG_PARAM3(inst);
                if (slot < 256 && root_local_name_set[slot]) {
                    ng_string_t rhs = dcmp_root_decompile_val_to_text(dink, value.kind, value.str);
                    fprintf(stdout, "%slocal %.*s = %.*s\n", guard_open ? "    " : "",
                            (int)root_local_name[slot].size, root_local_name[slot].data,
                            (int)rhs.size, rhs.data);
                }
                break;
            }

            case OP_SET_LOCAL: {
                uint32_t slot = NG_PARAM2(inst);
                uint32_t ci = NG_PARAM3(inst);
                if (slot >= 256 || !root_local_name_set[slot] || ci >= func->consts.count) {
                    break;
                }

                ng_value_t cv = func->consts.data[ci];
                ng_string_t rhs = NG_STRING("null");
                if (cv.type == NGString) {
                    rhs = str_format(state.arena, "\"%.*s\"", (int)cv.value.string->size, cv.value.string->data);
                } else if (cv.type == NGInteger) {
                    rhs = str_format(state.arena, "%d", cv.value.integer);
                }

                fprintf(stdout, "%slocal %.*s = %.*s\n", guard_open ? "    " : "",
                        (int)root_local_name[slot].size, root_local_name[slot].data,
                        (int)rhs.size, rhs.data);
                break;
            }

            case OP_NEW_SLOT: {
                // Pattern: NEW_TABLE → DUP_TOP → push value → NEW_SLOT key
                // NEW_SLOT consumes the DUP'd table copy + value; original table stays at stack[sp-1]
                dcmp_root_val value = root_unknown;
                if (sp > 0) value = stack[--sp];
                // Pop the DUP'd table copy (not the original)
                if (sp > 0) sp--;
                // Get key
                dcmp_root_val key = root_unknown;
                if (NG_PARAM3(inst) == 0x1ff) {
                    if (sp > 0) key = stack[--sp];
                } else {
                    ng_string_t s = {0};
                    if (dcmp_try_const_string(func, NG_PARAM3(inst), &s)) {
                        key = (dcmp_root_val){ .kind = DCMP_ROOT_STRING, .str = s };
                    }
                }
                // Accumulate field into the original table still at stack[sp-1]
                if (sp > 0 && stack[sp - 1].kind == DCMP_ROOT_TABLE) {
                    ng_string_t tstr = stack[sp - 1].str;
                    ng_string_t key_t = dcmp_root_simple_val_to_text(key.kind, key.str);
                    ng_string_t key_sep = NG_STRING(": ");
                    if (key.kind == DCMP_ROOT_STRING) {
                        key_t = dcmp_root_table_key_to_text(key.str);
                        if (!dcmp_string_has_space(key.str)) {
                            key_sep = NG_STRING(" = ");
                        }
                    }
                    ng_string_t val_t = dcmp_root_table_field_value_to_text(dink, value.kind, value.str);
                    ng_string_t val_norm = dcmp_root_normalize_multiline_value(val_t);
                    ng_string_t val_inline = dcmp_root_indent_multiline_value(val_norm, NG_STRING("    "));
                    // Check if table is empty: str is "{}"
                    bool empty = tstr.size == 2 && tstr.data && memcmp(tstr.data, "{}", 2) == 0;
                    ng_string_t new_str;
                    if (empty) {
                        new_str = str_append(state.arena, NG_STRING("{\n    "), key_t);
                        new_str = str_append(state.arena, new_str, key_sep);
                        new_str = str_append(state.arena, new_str, val_inline);
                        new_str = str_append(state.arena, new_str, NG_STRING("\n}"));
                    } else if (tstr.size > 1) {
                        // Strip trailing "\n}" (preferred) or trailing '}' (fallback)
                        ng_string_t prefix;
                        if (tstr.size >= 2 && tstr.data[tstr.size - 2] == '\n' && tstr.data[tstr.size - 1] == '}') {
                            prefix = (ng_string_t){ tstr.data, tstr.size - 2 };
                        } else {
                            prefix = (ng_string_t){ tstr.data, tstr.size - 1 };
                        }
                        new_str = str_append(state.arena, prefix, NG_STRING("\n    "));
                        new_str = str_append(state.arena, new_str, key_t);
                        new_str = str_append(state.arena, new_str, key_sep);
                        new_str = str_append(state.arena, new_str, val_inline);
                        new_str = str_append(state.arena, new_str, NG_STRING("\n}"));
                    } else {
                        new_str = NG_STRING("{...}");
                    }
                    stack[sp - 1].str = new_str;
                }
                break;
            }

            case OP_NEW_THIS_SLOT: {
                dcmp_root_val key = root_unknown;
                dcmp_root_val value = root_unknown;
                if (sp > 0) key = stack[--sp];
                if (sp > 0) value = stack[--sp];
                ng_string_t key_t = dcmp_root_decompile_val_to_text(dink, key.kind, key.str);
                if (key.kind == DCMP_ROOT_STRING && dcmp_is_identifier_string(key.str)) {
                    key_t = key.str;
                }
                ng_string_t value_t = dcmp_root_decompile_val_to_text(dink, value.kind, value.str);
                fprintf(stdout, "%s%.*s <- %.*s\n", guard_open ? "    " : "", (int)key_t.size, key_t.data, (int)value_t.size, value_t.data);
                break;
            }

            case OP_STORE_INDEXED: {
                dcmp_root_val index = root_unknown;
                if (sp > 0) index = stack[--sp];
                if (sp > 0) sp--;
                if (NG_PARAM3(inst) != 2) {
                    dcmp_root_val value = root_unknown;
                    if (sp > 0) value = stack[--sp];
                    (void)value;
                }
                (void)index;
                break;
            }

            default:
                break;
        }
    }

    if (guard_open) {
        fprintf(stdout, "}\n");
    }

    dcmp_active_decompiler = prev_active;
}
/// @brief Decompile a range of functions from a .dink file and write the output to a .dinky file
/// @param dink The dink instance
/// @param start The index of the first function to decompile
/// @param end The index of the last function to decompile
/// @param file The file to write the output to
static void dcmp_decompile(dink_t* dink, uint32_t start, uint32_t end, FILE* file) {
    for (uint32_t i = start; i <= end; i++) {
        dink_func_t* func = &dink->funcs.data[i];
        if(!strcmp(func->name, "$root$")) {
            dcmp_decompile_root(dink, func, file);
        }
    }
}

static void dcmp_decompile_redirect_stdout(dink_t* dink, uint32_t start, uint32_t end, FILE* file) {
    fflush(stdout);
    dcmp_last_script_header = NULL;

    int saved_stdout = dup(fileno(stdout));
    if (saved_stdout < 0) {
        dcmp_decompile(dink, start, end, file);
        dcmp_last_script_header = NULL;
        return;
    }

    if (dup2(fileno(file), fileno(stdout)) < 0) {
        close(saved_stdout);
        dcmp_decompile(dink, start, end, file);
        dcmp_last_script_header = NULL;
        return;
    }

    dcmp_decompile(dink, start, end, file);
    fflush(stdout);

    (void)dup2(saved_stdout, fileno(stdout));
    close(saved_stdout);
    dcmp_last_script_header = NULL;
}

static bool dcmp_is_index_base_char(char c) {
    return (c >= 'a' && c <= 'z')
        || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9')
        || c == '_'
        || c == ')'
        || c == ']'
        || c == '}';
}

/// @brief Decompile a .dink file and write the output to a directory
/// @param path The path to the .dink file
/// @param dir The directory to write the output to
static void dcmp_decompile_to_dir(const char* path, const char* dir) {
    printf("Decompiling %s\n", path);
    make_dir(dir);
    dink_t* dink = dink_parse(state.arena, ng_pack_data_from_file(path));
    if(dink->funcs.count == 0) return;

    const char* script_name = dink->funcs.data[0].script_name;
    uint32_t last_index = 0;
    char tmp[1024];
    dink_func_t* func = 0;
    for (uint32_t i = 1; i < dink->funcs.count; i++) {
        func = &dink->funcs.data[i];
        if(!strcmp(func->script_name, script_name)) continue;

        strcpy(tmp, dir);
        strcat(tmp, "/");
        strcat(tmp, script_name);
        FILE* file = fopen(tmp, "w");
        dcmp_decompile_redirect_stdout(dink, last_index, i-1, file);
        fclose(file);
        last_index = i;
        script_name = func->script_name;
    }
    
    strcpy(tmp, dir);
    strcat(tmp, "/");
    strcat(tmp, script_name);
    FILE* file = fopen(tmp, "w");
    dcmp_decompile_redirect_stdout(dink, last_index, dink->funcs.count-1, file);
    fclose(file);
}

static dcmp_basic_block *find_or_make_exit_node(dcmp_decompiler *decompiler) {
    for (size_t i = 0; i < decompiler->func->insts.count; i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (b && stbds_arrlenu(b->successors) == 0) return b;
    }
    return NULL;
}

static dcmp_basic_block *intersect_post(dcmp_basic_block *a, dcmp_basic_block *b) {
    while (a != b) {
        while (a->rev_postorder_num < b->rev_postorder_num && a->ipostdom)
            a = a->ipostdom;
        while (b->rev_postorder_num < a->rev_postorder_num && b->ipostdom)
            b = b->ipostdom;
        if (!a->ipostdom || !b->ipostdom) break;
    }
    return a;
}

static void dfs_po_reverse(dcmp_basic_block *b, bool *visited, dcmp_basic_block **po, size_t n, int* po_counter) {
    /* Marquer par start+1 pour ne pas confondre virtual_exit (start=-1) */
    int idx = b->start + 1;
    if (idx < 0) idx = (int)n;   /* virtual_exit */
    visited[idx] = true;

    /* Suivre les prédécesseurs (= CFG inversé) */
    for (size_t i = 0; i < stbds_arrlenu(b->predecessors); i++) {
        dcmp_basic_block *pred = b->predecessors[i];
        int pidx = pred->start + 1;
        if (pidx < 0) pidx = (int)n;
        if (!visited[pidx])
            dfs_po_reverse(pred, visited, po, n, po_counter);
    }

    b->rev_postorder_num = *po_counter;
    po[(*po_counter)++]     = b;
}

static void cfg_compute_ipostdom(dcmp_decompiler *decompiler, int* po_counter) {
    size_t n = decompiler->func->insts.count;

    /* ── Étape 1 : nœud de sortie virtuel ── */
    dcmp_basic_block *virtual_exit = calloc(1, sizeof(dcmp_basic_block));
    virtual_exit->start          = -1;   /* marqueur "virtuel" */
    virtual_exit->rev_postorder_num = -1;

    /*
     * Connecter tous les blocs sans successeur au nœud virtuel.
     * "sans successeur" = RETURN, THROW, ou dernier bloc.
     */
    for (size_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (!b) continue;
        if (stbds_arrlenu(b->successors) == 0) {
            /* Dans le CFG inversé, virtual_exit → b */
            stbds_arrpush(virtual_exit->predecessors, b);
            /* b a virtual_exit comme successeur dans l'inversé */
            stbds_arrpush(b->successors, virtual_exit);
        }
    }

    /* ── Étape 2 : réinitialiser rev_postorder_num ── */
    for (size_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (b) b->rev_postorder_num = -1;
    }
    virtual_exit->rev_postorder_num = -1;

    /* ── Étape 3 : DFS inversé depuis virtual_exit ── */
    bool   *visited   = calloc(n + 1, sizeof(bool));
    dcmp_basic_block **postorder = calloc(n + 1, sizeof(dcmp_basic_block *));
    *po_counter = 0;

    dfs_po_reverse(virtual_exit, visited, postorder, stbds_arrlenu(decompiler->blocks), po_counter);
    int n_reach = *po_counter;

    /* ── Étape 4 : Cooper sur le CFG inversé ── */
    virtual_exit->ipostdom = virtual_exit;

    bool changed = true;
    while (changed) {
        changed = false;
        /* Reverse postorder = index décroissant */
        for (int i = n_reach - 1; i >= 0; i--) {
            dcmp_basic_block *b = postorder[i];
            if (b == virtual_exit) continue;

            dcmp_basic_block *new_ipd = NULL;

            /*
             * Dans le CFG inversé, les "prédécesseurs" de b
             * sont ses successeurs dans le CFG original —
             * SAUF virtual_exit qu'on a ajouté artificiellement.
             */
            for (size_t s = 0; s < stbds_arrlenu(b->successors); s++) {
                dcmp_basic_block *succ = b->successors[s];
                if (!succ->ipostdom) continue;
                new_ipd = new_ipd
                        ? intersect_post(succ, new_ipd)
                        : succ;
            }

            if (new_ipd && new_ipd != b->ipostdom) {
                b->ipostdom = new_ipd;
                changed     = true;
            }
        }
    }

    /* ── Étape 5 : arbre des post-dominateurs ── */
    virtual_exit->ipostdom = NULL;
    for (int i = 0; i < n_reach; i++) {
        dcmp_basic_block *b = postorder[i];
        if (b == virtual_exit || !b->ipostdom) continue;
        if (b->ipostdom == virtual_exit) {
            /*
             * Post-dominateur immédiat = virtual_exit signifie
             * "aucun vrai merge" — le if mène directement à la sortie.
             * On normalise à NULL pour find_merge.
             */
            b->ipostdom = NULL;
            continue;
        }
        stbds_arrpush(b->ipostdom->ipostdom_children, b);
    }

    /* Avant le nettoyage */
    for (size_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (!b) continue;
        // fprintf(stderr, "avant cleanup: B%d  successors=%zu\n",
        //         b->start, stbds_arrlenu(b->successors));
        for (size_t s = 0; s < stbds_arrlenu(b->successors); s++) {
            dcmp_basic_block *succ = b->successors[s];
            // fprintf(stderr, "  → B%d (start=%d)\n",
            //         succ ? succ->start : -1, succ ? succ->start : -1);
        }
    }

    /* ── Nettoyage : retirer virtual_exit des successeurs ── */
    for (size_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (!b) continue;
        /* Réécrire la liste en excluant virtual_exit */
        size_t new_size = 0;
        for (size_t s = 0; s < stbds_arrlenu(b->successors); s++) {
            if (b->successors[s] != virtual_exit)
                b->successors[new_size++] = b->successors[s];
        }
        stbds_arrsetlen(b->successors, new_size);
    }

    /* Juste après le code de cleanup, avant free(virtual_exit) */
    // fprintf(stderr, "après cleanup:\n");
    for (size_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block *b = &decompiler->blocks[i];
        if (!b) continue;
        // fprintf(stderr, "  B%d successors=%zu\n", b->start, stbds_arrlenu(b->successors));
        for (size_t s = 0; s < stbds_arrlenu(b->successors); s++) {
            dcmp_basic_block *succ = b->successors[s];
            // fprintf(stderr, "    → start=%d addr=%p  virtual_exit addr=%p\n",
            //         succ ? succ->start : -999,
            //         (void*)succ,
            //         (void*)virtual_exit);
        }
    }

    stbds_arrfree(virtual_exit->predecessors);
    stbds_arrfree(virtual_exit->successors);
    stbds_arrfree(virtual_exit->ipostdom_children);
    free(virtual_exit);
    free(visited);
    free(postorder);
}

// TODO: this file is a mess, needs to be cleaned up and organized better
#ifdef _WIN32
#include <windows.h>
void make_dir(const char* path) {
    CreateDirectoryA(path, NULL);
}
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/stat.h>
#include <sys/types.h>
void make_dir(const char* path) {
    mkdir(path, 0755);
}
#else
#error "Platform not supported"
#endif

/// @brief Represents a basic block in a function's control flow graph
typedef struct dcmp_basic_block {
    uint32_t start; // The index of the first instruction in the block
    uint32_t end; // The index of the instruction after the last instruction in the block (exclusive)
    // struct dcmp_basic_block* idom; // immediate dominator
    struct dcmp_basic_block** successors; // List of successor blocks in the control flow graph
    struct dcmp_basic_block** predecessors; // List of predecessor blocks in the control flow graph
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
    LOOP_INFINITE,  /* while (true) { ... }            */
} dcmp_loop_kind;

/// @brief Represents a loop in a function's control flow graph
typedef struct dcmp_loop {
    dcmp_loop_kind    kind;         // The kind of loop (while, do-while, for, infinite)
    dcmp_basic_block  *header;      // The header block of the loop
    dcmp_basic_block  *latch;       // The latch block of the loop
    dcmp_basic_block  *exit;        // The exit block of the loop
    dcmp_basic_block  *body;        // The body block of the loop

    dcmp_basic_block  **blocks;     // List of blocks in the loop
    uint32_t          block_cap;    // Capacity of the blocks array

    dcmp_basic_block  *init_block;  // The initialization block of the loop
    dcmp_basic_block  *incr_block;  // The increment block of the loop
} dcmp_loop;

/// @brief Represents a set of loops found in a function
typedef struct dcmp_loop_set {
    dcmp_loop **loops; // List of loops in the function
} dcmp_loop_set;

/// @brief Represents an entry in the dominator hash map
typedef struct dcmp_dominator_hash_entry {
    dcmp_basic_block* key; // The basic block that is the key of the hash entry
    dcmp_basic_block* value; // The immediate dominator of the key block
} dcmp_dominator_hash_entry;

/// @brief Represents a back edge in the control flow graph, which indicates the presence of a loop
typedef struct dcmp_back_edge {
    dcmp_basic_block *tail; // The tail block of the back edge (the block that jumps back to the header)
    dcmp_basic_block *header; // The header block of the back edge (the block that is jumped to, which dominates the tail)
} dcmp_back_edge;

typedef struct dcmp_leader {
    uint32_t key; // The index of the instruction that is a leader
    uint32_t value;
} dcmp_leader;

/// @brief Represents the state of the decompiler while analyzing a function
typedef struct dcmp_decompiler {
    arena_t* arena;           // Memory arena for allocations
    dcmp_leader* leaders;        // List of leader instruction indices in the function's instruction stream
    dcmp_basic_block* blocks; // List of basic blocks in the function
    dcmp_back_edge* back_edges;    // List of back edges in the function
    dcmp_dominator_hash_entry* idominators; // Hash map of basic blocks to their immediate dominators
} dcmp_decompiler;

typedef enum dcmp_color { COLOR_WHITE, COLOR_GREY, COLOR_BLACK } dcmp_color;

static dcmp_decompiler* dcmp_init(arena_t* arena);
static void dcmp_find_leaders(dink_func_t* func, dcmp_decompiler* decompiler);
static void dcmp_build_blocks(dink_func_t* func, dcmp_decompiler* decompiler);
static void dcmp_find_back_edges(dcmp_decompiler* decompiler, dink_func_t* func);
static void dcmp_loops_find(dcmp_decompiler* decompiler, dcmp_loop_set* loop_set);

static int dcmp_get_jump_amount(uint32_t inst);
static int dcmp_uint32(const void* a, const void* b);
static dcmp_basic_block* dcmp_build_block(dcmp_decompiler* decompiler, uint32_t index);
static bool dcmp_in_block(dcmp_basic_block** blocks, dcmp_basic_block* block);
static void dcmp_dfs_backedges(dcmp_decompiler* decompiler, dcmp_basic_block* b, dcmp_color *color, uint32_t n);
static void dcmp_dump_blocks(dcmp_decompiler* decompiler, FILE* file);
static bool dcmp_dominates(dcmp_decompiler* decompiler, dcmp_basic_block *d, dcmp_basic_block *n);
static bool dcmp_arrfind(dcmp_basic_block** blocks, dcmp_basic_block* block);
static dcmp_loop *dcmp_natural_loop(dcmp_decompiler* decompiler, dcmp_basic_block *header, dcmp_basic_block *tail);
static void dcmp_classify_loop(dcmp_loop *loop);
static void dcmp_loops_print(const dcmp_loop_set *ls);
static void dcmp_decompile_func(dink_t* dink, ng_string_t name, ng_string_t guid_name, FILE* file);
static void dcmp_decompile_root(dink_t* dink, dink_func_t* func, FILE* file);
static void dcmp_decompile(dink_t* dink, uint32_t start, uint32_t end, FILE* file);
static void dcmp_decompile_to_dir(const char* path, const char* dir);

/// @brief Initialize a decompiler instance
/// @param arena Memory arena to use for allocations
/// @return Pointer to the initialized decompiler
static dcmp_decompiler* dcmp_init(arena_t* arena) {
    dcmp_decompiler* decompiler = ARENA_ALLOC(arena, dcmp_decompiler);
    decompiler->arena = arena;
    decompiler->leaders = 0;
    decompiler->blocks = 0;
    return decompiler;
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

/// @brief Find the leaders in a function's instruction stream
/// @param func The function to analyze
/// @param decompiler The decompiler instance to store the leaders in
static void dcmp_find_leaders(dink_func_t* func, dcmp_decompiler* decompiler) {
    if(func->insts.count == 0) return;
    stbds_hmput(decompiler->leaders, 0, 0);
    for (uint32_t i = 0; i < func->insts.count; i++) {
        uint32_t opcode = func->insts.data[i];
        switch(opcode & 0x3f) {
            case OP_JUMP:
            case OP_JUMP_FALSE:
            case OP_JUMP_TRUE:
            case OP_JUMP_TOPFALSE:
            case OP_JUMP_TOPTRUE: {
                uint32_t jump_target = i + dcmp_get_jump_amount(opcode) + 1;
                stbds_hmput(decompiler->leaders, jump_target, 0); // jump target
                stbds_hmput(decompiler->leaders, i + 1, 0); // next instruction
                break;
            }
        }
    }
    qsort(decompiler->leaders, stbds_hmlenu(decompiler->leaders), sizeof(dcmp_leader), dcmp_uint32);
    fprintf(stdout, "// leaders 2\n");
    for (uint32_t i = 0; i < stbds_hmlenu(decompiler->leaders); i++) {
        fprintf(stdout, "//     leader %u\n", decompiler->leaders[i].key);
    }
}

/// @brief Build basic blocks from the leaders in a function's instruction stream
/// @param func The function to analyze
/// @param decompiler The decompiler instance to store the basic blocks in
static void dcmp_build_blocks(dink_func_t* func, dcmp_decompiler* decompiler) {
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
/// @param func The function to analyze
static void dcmp_connect_blocks(dcmp_decompiler* decompiler, dink_func_t* func) {
    for (uint32_t i = 0; i < stbds_arrlenu(decompiler->blocks); i++) {
        dcmp_basic_block* block = &decompiler->blocks[i];
        uint32_t last_idx = block->end - 1;
        uint32_t op = func->insts.data[last_idx] & 0x3f;
        switch(op) {
            case OP_JUMP:
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, 1+last_idx+dcmp_get_jump_amount(func->insts.data[last_idx])));
                break;
            case OP_JUMP_FALSE:
            case OP_JUMP_TRUE:
            case OP_JUMP_TOPFALSE:
            case OP_JUMP_TOPTRUE:
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, 1+last_idx+dcmp_get_jump_amount(func->insts.data[last_idx])));
                dcmp_add_edge(decompiler, block, dcmp_build_block(decompiler, block->end));
                break;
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

static dcmp_basic_block* dcmp_compute_immediate_dominator(dcmp_decompiler* decompiler, dcmp_basic_block* block) {
    if(stbds_arrlenu(block->predecessors) == 0) return 0; // no predecessors, no dominator

    // find first predecessor with known dominator
    dcmp_basic_block* idom = 0;
    for (uint32_t i = 0; i < stbds_arrlenu(block->predecessors); i++) {
        dcmp_basic_block* pred = block->predecessors[i];
        if (stbds_hmget(decompiler->idominators, pred)) {
            idom = pred;
            break;
        }
    }

    // intersect with other predecessors
    for (uint32_t i = 0; i < stbds_arrlenu(block->predecessors); i++) {
        dcmp_basic_block* pred = block->predecessors[i];
        if (pred != idom && stbds_hmget(decompiler->idominators, pred)) {
            // walk up the dominator tree until we find a common ancestor
            dcmp_basic_block* finger1 = pred;
            dcmp_basic_block* finger2 = idom;
            while (finger1 != finger2) {
                while (finger1 && finger1->start > finger2->start) {
                    finger1 = stbds_hmget(decompiler->idominators, finger1);
                }
                while (finger2 && finger2->start > finger1->start) {
                    finger2 = stbds_hmget(decompiler->idominators, finger2);
                }
            }
            idom = finger1;
        }
    }
    return idom;
}

static void dcmp_compute_dominators(dcmp_decompiler* decompiler) {
    dcmp_basic_block* entry = &decompiler->blocks[0];

    // entry dominates itself
    stbds_hmput(decompiler->idominators, entry, entry);

    // Iterate until fixed point
    bool changed = true;
    while (changed) {
        changed = false;
        
        for (dcmp_basic_block* block = decompiler->blocks; block < decompiler->blocks + stbds_arrlenu(decompiler->blocks); block++) {
            if (block == entry) continue;
            
            dcmp_basic_block* newIdom = dcmp_compute_immediate_dominator(decompiler, block);
            if (stbds_hmget(decompiler->idominators, block) != newIdom) {
                stbds_hmput(decompiler->idominators, block, newIdom);
                changed = true;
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
    color[b->start] = COLOR_GREY;

    for (uint32_t i = 0; i < stbds_arrlenu(b->successors); i++) {
        dcmp_basic_block *succ = b->successors[i];
        if (succ->start >= n) continue;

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
/// @param func The function to analyze
static void dcmp_find_back_edges(dcmp_decompiler* decompiler, dink_func_t* func) {
    uint64_t pos = arena_pos(decompiler->arena);
    dcmp_color* color = ARENA_ALLOC_ARRAY(decompiler->arena, dcmp_color, func->insts.count);
    dcmp_dfs_backedges(decompiler, decompiler->blocks, color, func->insts.count);
    arena_restore(decompiler->arena, pos);
}

/// @brief Dump the basic blocks of a function to a file
/// @param decompiler The decompiler instance
/// @param file The file to write the output to
static void dcmp_dump_blocks(dcmp_decompiler* decompiler, FILE* file) {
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
    
    fprintf(file, "// immediate dominators\n");
    for (uint32_t i = 0; i < stbds_hmlenu(decompiler->idominators); i++) {
        dcmp_dominator_hash_entry* entry = &decompiler->idominators[i];
        fprintf(file, "//   block %u is dominated by block %u\n", entry->key->start, entry->value ? entry->value->start : -1);
    }
    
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
        if (stbds_hmget(decompiler->idominators, cur) == cur) break;  // root block reached without finding d
        cur = stbds_hmget(decompiler->idominators, cur);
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
    loop->header = header;
    loop->latch = tail;
    loop->blocks = 0;
    loop->kind = LOOP_WHILE; // default to while, will be reclassified later

    dcmp_basic_block *worklist[256];
    int worklist_size = 0;
    worklist[worklist_size++] = tail;

    while (worklist_size > 0) {
        dcmp_basic_block *current = worklist[--worklist_size];
        for (uint32_t i = 0; i < stbds_arrlenu(current->predecessors); i++) {
            dcmp_basic_block *pred = current->predecessors[i];
            if (!dcmp_arrfind(loop->blocks, pred)) {
                stbds_arrput(loop->blocks, pred);
                worklist[worklist_size++] = pred;
            }
        }
    }

    return loop;
}

/// @brief Classify the type of a loop based on its structure
/// @param loop The loop to classify
static void dcmp_classify_loop(dcmp_loop *loop) {
    // Heuristic to classify loop type based on the structure of the loop
    bool has_preheader = false;
    bool has_latch = false;
    for (uint32_t i = 0; i < stbds_arrlenu(loop->blocks); i++) {
        dcmp_basic_block *block = loop->blocks[i];
        if (block == loop->header) {
            has_preheader = true;
        }
        if (block == loop->latch) {
            has_latch = true;
        }
    }

    if (has_preheader && has_latch) {
        loop->kind = LOOP_FOR;
    } else if (has_preheader) {
        loop->kind = LOOP_WHILE;
    } else if (has_latch) {
        loop->kind = LOOP_DO_WHILE;
    } else {
        loop->kind = LOOP_INFINITE;
    }
}

/// @brief Find loops in a function's control flow graph by identifying back edges and constructing natural loops from them
/// @param decompiler The decompiler instance
/// @param loop_set The set of loops to populate
static void dcmp_loops_find(dcmp_decompiler* decompiler, dcmp_loop_set* loop_set) {
    for (uint32_t i = 0; i < stbds_arrlenu(decompiler->back_edges); i++) {
        dcmp_basic_block *tail   = decompiler->back_edges[i].tail;
        dcmp_basic_block *header = decompiler->back_edges[i].header;

        // only consider it a loop if the header dominates the tail
        if (!dcmp_dominates(decompiler, header, tail)) continue;

        dcmp_loop *l = dcmp_natural_loop(decompiler, header, tail);
        dcmp_classify_loop(l);
        stbds_arrpush(loop_set->loops, l);
    }
}

/// @brief Print the loops in a loop set
/// @param ls The loop set to print
static void dcmp_loops_print(const dcmp_loop_set *ls) {
    const char* loop_kind_names[] = { "while", "do-while", "for", "infinite" };
    for (uint32_t i = 0; i < stbds_arrlenu(ls->loops); i++) {
        const dcmp_loop *loop = ls->loops[i];
        printf("Loop from block %u to block %u (%s)\n", loop->latch->start, loop->header->start, loop_kind_names[loop->kind]);
    }
}

/// @brief Decompile a function from a .dink file and write the output to a .dinky file
/// @param dink The dink instance
/// @param name The name of the function
/// @param guid_name The GUID name of the function
/// @param file The file to write the output to
static void dcmp_decompile_func(dink_t* dink, ng_string_t name, ng_string_t guid_name, FILE* file) {
    for (uint32_t i = 1; i < dink->funcs.count; i++) {
        dink_func_t* func = &dink->funcs.data[i];
        if(str_cequals(guid_name, func->uid)) {
            fprintf(file, "function %.*s(", name.size, name.data);
            for (uint32_t narg = 0; narg < func->param_count; narg++) {
                fprintf(file, "param%u", narg);
                if (narg < func->param_count - 1) {
                    fprintf(file, ", ");
                }
            }
            fprintf(file, ") {\n");

            arena_t* arena = arena_init(MB(4));
            dcmp_decompiler* decompiler = dcmp_init(arena);
            dcmp_find_leaders(func, decompiler);
            dcmp_build_blocks(func, decompiler);
            dcmp_connect_blocks(decompiler, func);
            dcmp_compute_dominators(decompiler);
            dcmp_find_back_edges(decompiler, func);
            dcmp_loop_set loop_set = {0};
            dcmp_loops_find(decompiler, &loop_set);
            dcmp_loops_print(&loop_set);
            dcmp_dump_blocks(decompiler, file);
            stbds_arrfree(decompiler->back_edges);
            arena_reset(arena);
            fprintf(file, "}\n");
            return;
        }
    }
}

/// @brief Decompile the root function of a script and write the output to a .dinky file
/// @param dink The dink instance
/// @param func The root function to decompile
/// @param file The file to write the output to
static void dcmp_decompile_root(dink_t* dink, dink_func_t* func, FILE* file) {
    for (uint32_t i = 0; i < func->insts.count; i++) {
        uint32_t opcode = func->insts.data[i];
        uint8_t op = opcode & 0x3f;
        switch(op) {
            case OP_STORE_ROOT: {
                ng_string_t func_name = ng_str(func->consts.data[NG_PARAM3(opcode)]);
                ng_string_t guid_name = ng_str(func->consts.data[NG_PARAM3(func->insts.data[i-1])]);
                dcmp_decompile_func(dink, func_name, guid_name, file);
                break;
            }
        }
    }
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
        strcat(tmp, func->script_name);
        FILE* file = fopen(tmp, "w");
        dcmp_decompile(dink, last_index, i-1, file);
        fclose(file);
        last_index = i;
        script_name = func->script_name;
    }
    
    strcpy(tmp, dir);
    strcat(tmp, "/");
    strcat(tmp, func->script_name);
    FILE* file = fopen(tmp, "w");
    dcmp_decompile(dink, last_index, dink->funcs.count-1, file);
    fclose(file);
}
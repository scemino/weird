static struct {
    dk_compiler compiler;
} cmp_state;

static void cmp_compile(arena_t* arena, ng_string_t filename, ng_pack_data data);
static void dump_func(dk_func_t * func);
static void cmp_add_opcode(dk_opcodes* opcodes, uint32_t line_number, uint32_t op);
static void cmp_add_opcode1(dk_opcodes* opcodes, uint32_t line_number, uint32_t op, uint32_t operand1);
static void cmp_add_opcode2(dk_opcodes* opcodes, uint32_t line_number, uint32_t op, uint32_t operand1, uint32_t operand2);
static void cmp_add_opcode3(dk_opcodes* opcodes, uint32_t line_number, uint32_t op, uint32_t operand1, uint32_t operand2, ng_string_t comment);
static uint32_t cmp_func_add_const(dk_func_t* func, dk_const_expr* const_expr);
static uint32_t cmp_func_add_const_int(dk_func_t* func, int32_t value);
static uint32_t cmp_func_add_const_string(dk_func_t* func, ng_string_t value);
static uint32_t cmp_func_add_const_float(dk_func_t* func, float value);
static dk_local_variable* cmp_func_add_local(dk_func_t* func, ng_string_t var_name);
static dk_local_variable* cmp_get_local_var(dk_func_t* func, ng_string_t name);
uint32_t cmp_opcode_data(dk_opcode* opcode);

static void cmp_const_exp_emit(dk_const_expr* const_expr, dk_opcodes* opcodes);
static void cmp_symbol_exp_emit(dk_symbol_expr* symbol_expr, dk_opcodes* opcodes);
static void cmp_func_call_exp_emit(dk_func_call_expr* func_call_expr, dk_opcodes* opcodes);
static void cmp_math_exp_emit(dk_math_expr* math_expr, dk_opcodes* opcodes);
static void cmp_ternary_emit(dk_ternary_expr* ternary_expr, dk_opcodes* opcodes);
static void cmp_array_emit(dk_array_expr* array_expr, dk_opcodes* opcodes);
static void cmp_table_emit(dk_table_expr* table_expr, dk_opcodes* opcodes);
static void cmp_exp_emit(dk_expr* expr, dk_opcodes* opcodes);

static void cmp_if_statement_emit(dk_if_statement* if_stmt, dk_opcodes* opcodes);
static void cmp_local_statement_emit(dk_local_statement* local, dk_opcodes* opcodes);
static void cmp_return_statement_emit(dk_return_statement* return_statement, dk_opcodes* opcodes);
static void cmp_statements_emit(dk_statements* statements, dk_opcodes* opcodes);
static void cmp_add_return(dk_statements* statements);

static dk_func_t* cmp_current_func() {
    NG_ASSERT(cmp_state.compiler.current_func && "No current function in compiler state");
    return cmp_state.compiler.current_func;
}

static void cmp_set_current_func(dk_func_t* func) {
    cmp_state.compiler.current_func = func;
}

static void cmp_add_opcode(dk_opcodes* opcodes, uint32_t line_number, uint32_t op) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = 0, .operand2 = 0, .line_number = line_number };
}

static void cmp_add_opcode1(dk_opcodes* opcodes, uint32_t line_number, uint32_t op, uint32_t operand1) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = operand1, .operand2 = 0, .line_number = line_number };
}

static void cmp_add_opcode2(dk_opcodes* opcodes, uint32_t line_number, uint32_t op, uint32_t operand1, uint32_t operand2) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = operand1, .operand2 = operand2, .line_number = line_number };
}

static void cmp_add_opcode3(dk_opcodes* opcodes, uint32_t line_number, uint32_t op, uint32_t operand1, uint32_t operand2, ng_string_t comment) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = operand1, .operand2 = operand2, .line_number = line_number, .comment = comment };
}

static void cmp_const_exp_emit(dk_const_expr* const_expr, dk_opcodes* opcodes) {
    if(const_expr->type == DK_CONST_NULL) {
        cmp_add_opcode(opcodes, const_expr->line_number, OP_PUSH_NULL);
        return;
    }
    uint32_t const_index = cmp_func_add_const(cmp_state.compiler.current_func, const_expr);
    cmp_add_opcode1(opcodes, const_expr->line_number, OP_PUSH_CONST, const_index);
}

static void cmp_add_break_continue_labels(ng_string_t break_label, ng_string_t continue_label) {
    dk_compiler* compiler = cmp_current_compiler();
    NG_ASSERT(compiler->break_label_count < MAX_BREAKS);
    NG_ASSERT(compiler->continue_label_count < MAX_CONTINUES);
    if(break_label.size) {
        compiler->break_labels[compiler->break_label_count++] = break_label;
    }
    if(continue_label.size) {
        compiler->continue_labels[compiler->continue_label_count++] = continue_label;
    }
}

static void cmp_pop_break_continue_labels() {
    dk_compiler* compiler = cmp_current_compiler();
    if(compiler->break_label_count > 0) {
        compiler->break_label_count--;
    }
    if(compiler->continue_label_count > 0) {
        compiler->continue_label_count--;
    }
}

static void cmp_symbol_exp_emit(dk_symbol_expr* symbol_expr, dk_opcodes* opcodes) {
    // TODO: global, upvar, etc.
    dk_local_variable* local_var = cmp_get_local_var(cmp_current_func(), symbol_expr->name);
    if(local_var) {
        cmp_add_opcode3(opcodes, symbol_expr->line_number, OP_PUSH_LOCAL, local_var->slot, 0, local_var->name);
    } else {
        uint32_t operand1 = cmp_func_add_const_string(cmp_state.compiler.current_func, symbol_expr->name);
        cmp_add_opcode1(opcodes, symbol_expr->line_number, OP_PUSH_VAR, operand1);
    }
}

static void cmp_func_call_exp_emit(dk_func_call_expr* func_call_expr, dk_opcodes* opcodes) {
    for(uint32_t i = 0; i < func_call_expr->arg_count; i++) {
        cmp_exp_emit(func_call_expr->args[i], opcodes);
    }
    cmp_exp_emit(func_call_expr->target, opcodes);
    cmp_add_opcode1(opcodes, func_call_expr->line_number, OP_FCALL, func_call_expr->arg_count);
}

static dk_local_variable* cmp_get_local_var(dk_func_t* func, ng_string_t name) {
    for(uint32_t i = 0; i < func->local_count; i++) {
        if(func->locals[i].name.size == name.size && memcmp(func->locals[i].name.data, name.data, name.size) == 0) {
            return &func->locals[i];
        }
    }
    return 0;
}

static void cmp_emit_push_var_ref(dk_expr* expr, dk_opcodes* opcodes) {
    if(expr->type != DK_EXPR_SYMBOL) {
        cmp_exp_emit(expr, opcodes); // push variable value
        if(opcodes->opcodes[opcodes->count - 1].op == OP_INDEX) {
            opcodes->opcodes[opcodes->count - 1].op = OP_PUSH_INDEXREF;
        }
        return;
    } 

    if(expr->symbol->global) {
        cmp_add_opcode1(opcodes, expr->symbol->line_number, OP_PUSH_GLOBALREF, cmp_func_add_const_string(cmp_current_func(), expr->symbol->name));
        return;
    }

     if(expr->symbol->local) {
        if(!expr->symbol->upvar_depth) {
            cmp_add_opcode3(opcodes, expr->symbol->line_number, OP_PUSH_LOCALREF, expr->symbol->local, 0, expr->symbol->name);
            return;
        }
        cmp_add_opcode3(opcodes, expr->symbol->line_number, OP_PUSH_UPVARREF, expr->symbol->local, expr->symbol->upvar_depth, expr->symbol->name);
        return;
     }

    dk_local_variable* local_var = cmp_get_local_var(cmp_current_func(), expr->symbol->name);
    if(!local_var) {
        cmp_add_opcode3(opcodes, expr->symbol->line_number, OP_PUSH_VARREF, cmp_func_add_const_string(cmp_current_func(), expr->symbol->name), 0, expr->symbol->name);
        return;
    }

    if(!expr->symbol->upvar_depth) {
        cmp_add_opcode3(opcodes, expr->symbol->line_number, OP_PUSH_LOCALREF, local_var->slot, 0, local_var->name);
        return;
    }

    cmp_add_opcode3(opcodes, expr->symbol->line_number, OP_PUSH_UPVARREF, expr->symbol->local, expr->symbol->upvar_depth, local_var->name);
}

static void cmp_math_exp_emit(dk_math_expr* math_expr, dk_opcodes* opcodes) {
    if(math_expr->op == DK_MATH_PLUSPLUS || math_expr->op == DK_MATH_MINUSMINUS) {
        cmp_exp_emit(math_expr->left, opcodes);
        cmp_emit_push_var_ref(math_expr->left, opcodes);
        uint32_t operand1 = cmp_func_add_const_int(cmp_current_func(), 1);
        uint32_t op = math_expr->op == DK_MATH_PLUSPLUS ? OP_INC_REF : OP_DEC_REF;
        cmp_add_opcode1(opcodes, math_expr->line_number, op, operand1);
        return;
    }

    if(math_expr->op == DK_MATH_PLUSEQ|| math_expr->op == DK_MATH_MINUSEQ ||
       math_expr->op == DK_MATH_MULEQUALS || math_expr->op == DK_MATH_DIVEQUALS || 
       math_expr->op == DK_MATH_MODEQUALS || math_expr->op == DK_MATH_XOREQUALS || 
       math_expr->op == DK_MATH_ANDEQUALS || math_expr->op == DK_MATH_OREQUALS) {
        uint32_t operand1 = 0x1ff;
        if(math_expr->right->type != DK_EXPR_CONST) {
            cmp_exp_emit(math_expr->right, opcodes);
        } else {
            operand1 = cmp_func_add_const(cmp_current_func(), math_expr->right->const_expr);
        }
        cmp_emit_push_var_ref(math_expr->left, opcodes);
        uint32_t op = 0;
        switch(math_expr->op) {
            case DK_MATH_PLUSEQ: op = 0x1580a4; break;
            case DK_MATH_MINUSEQ: op = 0x1680a4; break;
            case DK_MATH_MULEQUALS: op = 0x1500a4; break;
            case DK_MATH_DIVEQUALS: op = 0x1780a4; break;
            case DK_MATH_MODEQUALS: op = 0x1280a4; break;
            case DK_MATH_XOREQUALS: op = 0x3e00a4; break;
            case DK_MATH_ANDEQUALS: op = 0x1300a4; break;
            case DK_MATH_OREQUALS: op = 0x1300a4; break;
            default: NG_ASSERT(0 && "Invalid compound assignment operator");
        }
        cmp_add_opcode1(opcodes, math_expr->line_number, op, operand1);
        return;
    }
    
    if(math_expr->op != DK_MATH_LOR && math_expr->op != DK_MATH_LAND) {
        cmp_exp_emit(math_expr->left, opcodes);
        if(math_expr->right) {
            cmp_exp_emit(math_expr->right, opcodes);
        }
    }

    switch(math_expr->op) {
        case DK_MATH_DOT:
            cmp_add_opcode2(opcodes, math_expr->line_number, OP_INDEX, 0, 0);
            break;
        case DK_MATH_NOT:
            cmp_add_opcode(opcodes, math_expr->line_number, OP_UNOT);
            break;
        case DK_MATH_ADD:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x38);
            break;
        case DK_MATH_SUB:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x39);
            break;
        case DK_MATH_UONECOMP:
            cmp_add_opcode(opcodes, math_expr->line_number, OP_UONECOMP);
            break;
        case DK_MATH_MUL:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x3a);
            break;
        case DK_MATH_DIV:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x3b);
            break;
        case DK_MATH_LSHIFT:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x3c);
            break;
        case DK_MATH_RSHIFT:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x3d);
            break;
        case DK_MATH_MOD:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x3e);
            break;
        case DK_MATH_EQUALS:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x3f);
            break;
        case DK_MATH_NOT_EQUALS:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x40);
            break;
        case DK_MATH_LESS:
            cmp_add_opcode1(opcodes, math_expr->line_number,  OP_MATH, 0x41);
            break;
        case DK_MATH_GREATER:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x42);
            break;
        case DK_MATH_LESSEQUALS:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x43);
            break;
        case DK_MATH_GREATEREQUALS:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x44);
            break;
        case DK_MATH_AND:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x45);
            break;
        case DK_MATH_LAND: {
            dk_compiler* compiler = cmp_current_compiler();
            compiler->label_index++;
            ng_string_t label_and = str_format(compiler->arena, "$land%06d:", compiler->label_index);
            cmp_exp_emit(math_expr->left, opcodes);
            cmp_add_opcode3(opcodes, math_expr->line_number, OP_JUMP_TOPFALSE, 0xffffffff, 0, label_and);
            cmp_add_opcode(opcodes, math_expr->line_number, OP_POP);
            cmp_exp_emit(math_expr->right, opcodes);
            cmp_add_opcode3(opcodes, math_expr->line_number, _OP_COMMENT_, 0, 0, label_and);
            break;
        }
        case DK_MATH_OR:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x46);
            break;
        case DK_MATH_LOR: {
            dk_compiler* compiler = cmp_current_compiler();
            compiler->label_index++;
            ng_string_t label_or = str_format(compiler->arena, "$lor%06d:", compiler->label_index);
            cmp_exp_emit(math_expr->left, opcodes);
            cmp_add_opcode3(opcodes, math_expr->line_number, OP_JUMP_TOPTRUE, 0xffffffff, 0, label_or);
            cmp_add_opcode(opcodes, math_expr->line_number, OP_POP);
            cmp_exp_emit(math_expr->right, opcodes);
            cmp_add_opcode3(opcodes, math_expr->line_number, _OP_COMMENT_, 0, 0, label_or);
            break;
        }
        case DK_MATH_IN:
            cmp_add_opcode1(opcodes, math_expr->line_number, OP_MATH, 0x47);
            break;
        default:
            NG_ASSERT(0 && "Unsupported math operator");
            break;
    }
}

static void cmp_ternary_emit(dk_ternary_expr* ternary_expr, dk_opcodes* opcodes) {
    if(!ternary_expr->then_branch) {
        cmp_exp_emit(ternary_expr->condition, opcodes);
        cmp_add_opcode(opcodes, ternary_expr->line_number, OP_DUP_TOP);
            
        cmp_add_opcode1(opcodes, ternary_expr->line_number, OP_POP, 1);
        cmp_exp_emit(ternary_expr->else_branch, opcodes);
        cmp_add_opcode3(opcodes, ternary_expr->line_number, _OP_COMMENT_, 0, 0, ternary_expr->label_exit);
        return;
    }

    if (ternary_expr->then_branch->type != DK_EXPR_CONST || ternary_expr->else_branch->type != DK_EXPR_CONST ||
        ternary_expr->then_branch->const_expr->type != DK_CONST_INT || ternary_expr->else_branch->const_expr->type != DK_CONST_INT ||
        (((int32_t)ternary_expr->then_branch->const_expr->int_value) + 0x7f > 0xfe) ||
        (((int32_t)ternary_expr->else_branch->const_expr->int_value) + 0x7f > 0xfe)) {
        cmp_exp_emit(ternary_expr->condition, opcodes);
        cmp_add_opcode3(opcodes, ternary_expr->line_number, OP_JUMP_FALSE, 0, 0, ternary_expr->label_false);
        
        cmp_exp_emit(ternary_expr->then_branch, opcodes);
        cmp_add_opcode3(opcodes, ternary_expr->line_number, OP_JUMP, 0, 0, ternary_expr->label_exit);
        cmp_add_opcode3(opcodes, ternary_expr->line_number, _OP_COMMENT_, 0, 0, ternary_expr->label_false);

        cmp_exp_emit(ternary_expr->else_branch, opcodes);
        cmp_add_opcode3(opcodes, ternary_expr->line_number, _OP_COMMENT_, 0, 0, ternary_expr->label_exit);
        return;
    }

    cmp_exp_emit(ternary_expr->condition, opcodes);
    cmp_add_opcode(opcodes, ternary_expr->line_number, OP_TERNARY);
    cmp_add_opcode2(opcodes, ternary_expr->line_number, OP_JUMP, ((int32_t)ternary_expr->then_branch->const_expr->int_value) + 0x80, ((int32_t)ternary_expr->else_branch->const_expr->int_value) + 0x80);
}

static void cmp_array_emit(dk_array_expr* array_expr, dk_opcodes* opcodes) {
    for(uint32_t i = 0; i < array_expr->element_count; i++) {
        cmp_exp_emit(array_expr->elements[i], opcodes);
    }

    uint32_t operand1 = cmp_func_add_const_int(cmp_state.compiler.current_func, array_expr->element_count);
    cmp_add_opcode1(opcodes, array_expr->line_number, OP_NEW_ARRAY, operand1);
}

static void cmp_table_emit(dk_table_expr* table_expr, dk_opcodes* opcodes) {
    cmp_add_opcode(opcodes, table_expr->line_number, OP_NEW_TABLE);
    for(uint32_t i = 0; i < table_expr->element_count; i++) {
        cmp_add_opcode(opcodes, table_expr->line_number, OP_DUP_TOP);
        uint32_t operand1 = cmp_func_add_const_string(cmp_state.compiler.current_func, table_expr->keys[i]);
        cmp_exp_emit(table_expr->values[i], opcodes);
        cmp_add_opcode1(opcodes, table_expr->line_number, OP_NEW_SLOT, operand1);
    }
    cmp_add_opcode1(opcodes, table_expr->line_number, OP_NEW_TABLE, 1);
}

static void cmp_func_def_func_exp_emit(dk_def_func_expr* func_def_expr, dk_opcodes* opcodes) {
    uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), func_def_expr->guid);
    cmp_add_opcode3(opcodes, func_def_expr->line_number, OP_PUSH_FUNCTION, operand1, 0, func_def_expr->guid);
    operand1 = cmp_func_add_const_string(cmp_current_func(), func_def_expr->guid);

    dk_func_t* current_func = cmp_current_func();
    cmp_set_current_func(func_def_expr->func);
    cmp_state.compiler.functions[cmp_state.compiler.function_count++] = func_def_expr->func;
    cmp_add_return(func_def_expr->body);
    cmp_statements_emit(func_def_expr->body, &func_def_expr->func->opcodes);
    cmp_set_current_func(current_func);
}

static void cmp_exp_emit(dk_expr* expr, dk_opcodes* opcodes) {
    switch(expr->type) {
        case DK_EXPR_CONST:
            cmp_const_exp_emit(expr->const_expr, opcodes);
            break;
        case DK_EXPR_SYMBOL:
            cmp_symbol_exp_emit(expr->symbol, opcodes);
            break;
        case DK_EXPR_FUNC_DEF:
            cmp_func_def_func_exp_emit(expr->func_def_expr, opcodes);
            break;
        case DK_EXPR_FUNC_CALL:
            cmp_func_call_exp_emit(expr->func_call, opcodes);
            break;
        case DK_EXPR_MATH:
            cmp_math_exp_emit(expr->math_expr, opcodes);
            break;
        case DK_EXPR_TERNARY:
            cmp_ternary_emit(expr->ternary_expr, opcodes);
            break;
        case DK_EXPR_ARRAY:
            cmp_array_emit(expr->array, opcodes);
            break;
        case DK_EXPR_TABLE:
            cmp_table_emit(expr->table, opcodes);
            break;
        default:
            NG_ASSERT(0 && "Expression type not implemented");
    }
}


static void cmp_func_def_emit(dk_func_def_statement* func_def, dk_opcodes* opcodes) {
    uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), func_def->guid);
    cmp_add_opcode3(opcodes, func_def->line_number, OP_PUSH_FUNCTION, operand1, 0, func_def->guid);

    if(!func_def->local_var) {
        uint32_t slot = cmp_func_add_const_string(cmp_current_func(), func_def->name);
        cmp_add_opcode3(opcodes, func_def->line_number, OP_STORE_ROOT, slot, 0, func_def->name);
    } else {
        cmp_add_opcode3(opcodes, func_def->line_number, OP_STORE_LOCAL, func_def->local_var->slot, 0, func_def->name);
    }

    dk_func_t* current_func = cmp_current_func();
    cmp_set_current_func(func_def->func);
    cmp_state.compiler.functions[cmp_state.compiler.function_count++] = func_def->func;
    cmp_add_return(func_def->body);
    cmp_statements_emit(func_def->body, &func_def->func->opcodes);
    cmp_set_current_func(current_func);
}

static void cmp_if_statement_emit(dk_if_statement* if_stmt, dk_opcodes* opcodes) {
    ng_string_t comment = if_stmt->else_branch ? if_stmt->else_label : if_stmt->end_label;
    cmp_exp_emit(if_stmt->condition, opcodes);
    cmp_add_opcode3(opcodes, if_stmt->line_number, OP_JUMP_FALSE, 0, 0, comment);
    cmp_statements_emit(if_stmt->then_branch, opcodes);
    if(if_stmt->else_branch) {
        cmp_add_opcode3(opcodes, if_stmt->line_number, OP_JUMP, 0, 0, if_stmt->end_label);
        cmp_add_opcode3(opcodes, if_stmt->line_number, _OP_COMMENT_, 0, 0, if_stmt->else_label);
        cmp_statements_emit(if_stmt->else_branch, opcodes);
    }
    cmp_add_opcode3(opcodes, if_stmt->line_number, _OP_COMMENT_, 0, 0, if_stmt->end_label);
}

static void cmp_simple_for_statement_emit(dk_for_statement* for_stmt, dk_opcodes* opcodes) {
    if(for_stmt->var->type != DK_EXPR_SYMBOL) {
        cmp_exp_emit(for_stmt->from, opcodes);
        cmp_exp_emit(for_stmt->var, opcodes);
        if(opcodes->opcodes[opcodes->count - 1].op == OP_INDEX) {
            opcodes->opcodes[opcodes->count - 1].op = OP_STORE_INDEXED;
        }
    } else {
        cmp_exp_emit(for_stmt->from, opcodes);
        if(!for_stmt->from->symbol->global) {
            uint32_t operand2 = for_stmt->from->symbol->local;
            if (!((operand2 + 1) & 0xfffffeff)) {
                dk_local_variable* local = cmp_get_local_var(cmp_current_func(), for_stmt->from->symbol->name);
                if(!local) {
                    uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), for_stmt->from->symbol->name);
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_VAR, operand1, 0, for_stmt->from->symbol->name);
                } else {
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_LOCAL, local->slot, 0, for_stmt->from->symbol->name);
                }
            } else {
                uint32_t upvar_depth = for_stmt->from->symbol->upvar_depth;
                if(!upvar_depth) {
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_LOCAL, operand2, 0, for_stmt->from->symbol->name);
                } else {
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_UPVAR, operand2, upvar_depth, for_stmt->from->symbol->name);
                }
            }
        } else {
            uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), for_stmt->from->symbol->name);
            cmp_add_opcode1(opcodes, for_stmt->line_number, OP_STORE_ROOT, operand1);
        }
    }

    int32_t step_value;
    if(for_stmt->from->type == DK_EXPR_CONST && for_stmt->to->type == DK_EXPR_CONST) {
        step_value = (for_stmt->to->const_expr->int_value - for_stmt->from->const_expr->int_value) > 0 ? 1 : -1;
    } else {
        step_value = 1; // default step is 1
    }
    cmp_add_opcode3(opcodes, for_stmt->line_number, _OP_COMMENT_, 0, 0, for_stmt->label_top);
    cmp_exp_emit(for_stmt->var, opcodes);
    cmp_exp_emit(for_stmt->to, opcodes);
    cmp_add_opcode3(opcodes, for_stmt->line_number, step_value > 0 ? 0x42 : 0x41, 0, 0, for_stmt->label_top);
    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_JUMP_TRUE, 0, 0, for_stmt->label_exit);
    cmp_add_break_continue_labels(for_stmt->label_exit, for_stmt->label_next);
    cmp_statements_emit(for_stmt->body, opcodes);
    cmp_pop_break_continue_labels();
    cmp_add_opcode3(opcodes, for_stmt->line_number, _OP_COMMENT_, 0, 0, for_stmt->label_next);
    uint32_t operand1;
    if(for_stmt->step && for_stmt->step->type != DK_EXPR_CONST) {
        cmp_exp_emit(for_stmt->step, opcodes);
        operand1 = 0xff;
    } else {
        operand1 = cmp_func_add_const_int(cmp_current_func(), step_value);
    }
    cmp_emit_push_var_ref(for_stmt->var, opcodes);
    cmp_add_opcode1(opcodes, for_stmt->line_number, OP_INC_REF, operand1);
    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_JUMP, 0, 0, for_stmt->label_top);
    cmp_add_opcode3(opcodes, for_stmt->line_number, _OP_COMMENT_, 0, 0, for_stmt->label_exit);
}

static void cmp_for_statement_emit(dk_for_statement* for_stmt, dk_opcodes* opcodes) {
    if(!for_stmt->step)
        return cmp_simple_for_statement_emit(for_stmt, opcodes);

    if(for_stmt->var->type != DK_EXPR_SYMBOL) {
        cmp_exp_emit(for_stmt->from, opcodes);
        cmp_exp_emit(for_stmt->var, opcodes);
        if(opcodes->opcodes[opcodes->count - 1].op == OP_INDEX) {
            opcodes->opcodes[opcodes->count - 1].op = OP_STORE_INDEXED;
        }
    } else {
        cmp_exp_emit(for_stmt->from, opcodes);
        if(!for_stmt->from->symbol->global) {
            uint32_t operand2 = for_stmt->from->symbol->local;
            if (!((operand2 + 1) & 0xfffffeff)) {
                dk_local_variable* local = cmp_get_local_var(cmp_current_func(), for_stmt->from->symbol->name);
                if(!local) {
                    uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), for_stmt->from->symbol->name);
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_VAR, operand1, 0, for_stmt->from->symbol->name);
                } else {
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_LOCAL, local->slot, 0, for_stmt->from->symbol->name);
                }
            } else {
                uint32_t upvar_depth = for_stmt->from->symbol->upvar_depth;
                if(!upvar_depth) {
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_LOCAL, operand2, 0, for_stmt->from->symbol->name);
                } else {
                    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_STORE_UPVAR, operand2, upvar_depth, for_stmt->from->symbol->name);
                }
            }
        } else {
            uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), for_stmt->from->symbol->name);
            cmp_add_opcode1(opcodes, for_stmt->line_number, OP_STORE_ROOT, operand1);
        }
    }

    cmp_add_opcode3(opcodes, for_stmt->line_number, _OP_COMMENT_, 0, 0, for_stmt->label_top);
    cmp_exp_emit(for_stmt->to, opcodes);
    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_JUMP_FALSE, 0, 0, for_stmt->label_exit);
    cmp_add_break_continue_labels(for_stmt->label_exit, for_stmt->label_next);
    cmp_statements_emit(for_stmt->body, opcodes);
    cmp_pop_break_continue_labels();
    cmp_add_opcode3(opcodes, for_stmt->line_number, _OP_COMMENT_, 0, 0, for_stmt->label_next);
    cmp_exp_emit(for_stmt->step, opcodes);
    cmp_add_opcode1(opcodes, for_stmt->line_number, OP_POP, 1);
    cmp_add_opcode3(opcodes, for_stmt->line_number, OP_JUMP, 0, 0, for_stmt->label_top);
    cmp_add_opcode3(opcodes, for_stmt->line_number, _OP_COMMENT_, 0, 0, for_stmt->label_exit);
}

static void cmp_foreach_statement_emit(dk_foreach_statement* foreach_stmt, dk_opcodes* opcodes) {
    dk_compiler* compiler = cmp_current_compiler();
    dk_func_t* func = cmp_current_func();
    
    compiler->label_index++;
    dk_local_variable* index_var = cmp_func_add_local(func, str_format(compiler->arena, "@index_var%d@", compiler->label_index));
    foreach_stmt->index_var = index_var;
    uint32_t operand1 = cmp_func_add_const_int(func, 0);
    cmp_add_opcode2(opcodes, foreach_stmt->line_number, OP_SET_LOCAL, operand1, index_var->slot);

    compiler->label_index++;
    dk_local_variable* container_var = cmp_func_add_local(func, str_format(compiler->arena, "@container_var%d@", compiler->label_index));
    foreach_stmt->container_var = container_var;
    cmp_exp_emit(foreach_stmt->container_expr, opcodes);
    cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_LOCAL, container_var->slot, 0, container_var->name);
    cmp_add_opcode3(opcodes, foreach_stmt->line_number, _OP_COMMENT_, 0, 0, foreach_stmt->label_top);
    cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_PUSH_LOCAL, container_var->slot, 0, foreach_stmt->label_top);

    uint32_t index_op = foreach_stmt->key_var ? OP_ITERATEKV : OP_ITERATE;
    cmp_add_opcode3(opcodes, foreach_stmt->line_number, index_op, index_var->slot, 0, foreach_stmt->label_exit);

    // emit key
    if(foreach_stmt->key_var) {
        if(foreach_stmt->key_var->type != DK_EXPR_SYMBOL) {
            cmp_exp_emit(foreach_stmt->key_var, opcodes);
            if(opcodes->opcodes[opcodes->count - 1].op == OP_INDEX) {
                opcodes->opcodes[opcodes->count - 1].op = OP_STORE_INDEXED;
            }
        } else if(!foreach_stmt->key_var->symbol->global) {
            uint32_t operand1_2 = foreach_stmt->key_var->symbol->local;
            // TODO: check this
            if(!operand1_2) {
                dk_local_variable* local_var = cmp_get_local_var(func, foreach_stmt->key_var->symbol->name);
                if(!local_var) {
                    uint32_t operand1_2 = cmp_func_add_const_string(func, foreach_stmt->key_var->symbol->name);
                    cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_VAR, operand1_2, 0, foreach_stmt->key_var->symbol->name);
                } else {
                    cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_LOCAL, local_var->slot, 0, local_var->name);
                }
            } else {
                uint32_t operand2 = foreach_stmt->key_var->symbol->upvar_depth;
                if(!operand2) {
                    cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_LOCAL, operand1_2, 0, foreach_stmt->key_var->symbol->name);   
                } else {
                    cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_UPVAR, operand1_2, operand2, foreach_stmt->key_var->symbol->name);
                }
            }
        } else {
            uint32_t operand1_2 = cmp_func_add_const_string(func, foreach_stmt->key_var->symbol->name);
            cmp_add_opcode1(opcodes, foreach_stmt->line_number, OP_STORE_ROOT, operand1_2);
        }
    }

    // emit value
    if(foreach_stmt->value_var->type != DK_EXPR_SYMBOL) {
        cmp_exp_emit(foreach_stmt->value_var, opcodes);
        if(opcodes->opcodes[opcodes->count - 1].op == OP_INDEX) {
            opcodes->opcodes[opcodes->count - 1].op = OP_STORE_INDEXED;
        }
    } else if(!foreach_stmt->value_var->symbol->global) {
        uint32_t operand1_2 = foreach_stmt->value_var->symbol->local;
        // TODO: check this
        if(!operand1_2) {
            dk_local_variable* local_var = cmp_get_local_var(func, foreach_stmt->value_var->symbol->name);
            if(!local_var) {
                uint32_t operand1_2 = cmp_func_add_const_string(func, foreach_stmt->value_var->symbol->name);
                cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_VAR, operand1_2, 0, foreach_stmt->value_var->symbol->name);
            } else {
                cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_LOCAL, local_var->slot, 0, local_var->name);
            }
        } else {
            uint32_t operand2 = foreach_stmt->value_var->symbol->upvar_depth;
            if(!operand2) {
                cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_LOCAL, operand1_2, 0, foreach_stmt->value_var->symbol->name);   
            } else {
                cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_STORE_UPVAR, operand1_2, operand2, foreach_stmt->value_var->symbol->name);
            }
        }
    } else {
        uint32_t operand1_2 = cmp_func_add_const_string(func, foreach_stmt->value_var->symbol->name);
        cmp_add_opcode1(opcodes, foreach_stmt->line_number, OP_STORE_ROOT, operand1_2);
    }

    cmp_add_break_continue_labels(foreach_stmt->label_exit, foreach_stmt->label_top);
    cmp_statements_emit(foreach_stmt->body, opcodes);
    cmp_pop_break_continue_labels();
    cmp_add_opcode3(opcodes, foreach_stmt->line_number, OP_JUMP, 0, 0, foreach_stmt->label_top);
    cmp_add_opcode3(opcodes, foreach_stmt->line_number, _OP_COMMENT_, 0, 0, foreach_stmt->label_exit);
    cmp_add_opcode1(opcodes, foreach_stmt->line_number, OP_NULL_LOCAL, foreach_stmt->container_var->slot);
}

static void cmp_while_statement_emit(dk_while_statement* while_stmt, dk_opcodes* opcodes) {
    cmp_add_opcode3(opcodes, while_stmt->line_number, _OP_COMMENT_, 0, 0, while_stmt->label_top);
    cmp_exp_emit(while_stmt->condition, opcodes);
    cmp_add_opcode3(opcodes, while_stmt->line_number, OP_JUMP_FALSE, 0, 0, while_stmt->label_exit);
    cmp_add_break_continue_labels(while_stmt->label_exit, while_stmt->label_top);
    cmp_statements_emit(while_stmt->body, opcodes);
    cmp_pop_break_continue_labels();
    cmp_add_opcode3(opcodes, while_stmt->line_number, OP_JUMP, 0, 0, while_stmt->label_top);
    cmp_add_opcode3(opcodes, while_stmt->line_number, _OP_COMMENT_, 0, 0, while_stmt->label_exit);
}

static void cmp_do_while_statement_emit(dk_do_statement* do_stmt, dk_opcodes* opcodes) {
    cmp_add_opcode3(opcodes, do_stmt->line_number, _OP_COMMENT_, 0, 0, do_stmt->label_top);
    cmp_add_break_continue_labels(do_stmt->label_exit, do_stmt->label_next);
    cmp_statements_emit(do_stmt->body, opcodes);
    cmp_pop_break_continue_labels();
    cmp_add_opcode3(opcodes, do_stmt->line_number, _OP_COMMENT_, 0, 0, do_stmt->label_next);
    uint32_t op;
    if(do_stmt->condition) {
        cmp_exp_emit(do_stmt->condition, opcodes);
        op = OP_JUMP_TRUE;
    } else {
        op = OP_JUMP;
    }
    cmp_add_opcode3(opcodes, do_stmt->line_number, op, 0xffffffff, 0, do_stmt->label_top);
    cmp_add_opcode3(opcodes, do_stmt->line_number, _OP_COMMENT_, 0, 0, do_stmt->label_exit);
}

static void cmp_break_statement_emit(dk_opcodes* opcodes, uint32_t line_number) {
    dk_compiler* compiler = cmp_current_compiler();
    NG_ASSERT(compiler->break_label_count > 0 && "Break statement not within a loop or switch");
    ng_string_t label = compiler->break_labels[compiler->break_label_count - 1];
    cmp_add_opcode3(opcodes, line_number, OP_JUMP, 0, 0, label);
}

static void cmp_continue_statement_emit(dk_opcodes* opcodes, uint32_t line_number) {
    dk_compiler* compiler = cmp_current_compiler();
    NG_ASSERT(compiler->continue_label_count > 0 && "Continue statement not within a loop");
    ng_string_t label = compiler->continue_labels[compiler->continue_label_count - 1];
    cmp_add_opcode3(opcodes, line_number, OP_JUMP, 0, 0, label);
}

static void cmp_local_statement_emit(dk_local_statement* local, dk_opcodes* opcodes) {
    cmp_exp_emit(local->expr, opcodes);
    cmp_add_opcode3(opcodes, local->line_number, OP_STORE_LOCAL, local->local->slot, 0, str_format(cmp_state.compiler.arena, "Store local variable %.*s", (int)local->name.size, local->name.data));
}

static void cmp_return_statement_emit(dk_return_statement* return_stmt, dk_opcodes* opcodes) {
    uint32_t operand1 = 0;
    if(return_stmt->expr) {
        operand1 = 1;
        cmp_exp_emit(return_stmt->expr, opcodes);
    }
    cmp_add_opcode1(opcodes, return_stmt->line_number, OP_RETURN, operand1);
}

static void cmp_newslot_statement_emit(dk_newslot_statement* newslot_stmt, dk_opcodes* opcodes) {
    if(newslot_stmt->var->type != DK_EXPR_SYMBOL) {
        if(newslot_stmt->expr) {
            cmp_exp_emit(newslot_stmt->expr, opcodes);
        }
        cmp_exp_emit(newslot_stmt->var, opcodes);
        if(opcodes->opcodes[opcodes->count - 1].op == OP_INDEX) {
            opcodes->opcodes[opcodes->count - 1].op = OP_STORE_INDEXED;
            opcodes->opcodes[opcodes->count - 1].operand1 = newslot_stmt->expr ? 1 : 2;
            opcodes->opcodes[opcodes->count - 1].operand2 = 0;
        }
        return;
    }
    if(newslot_stmt->expr) {
        cmp_exp_emit(newslot_stmt->expr, opcodes);
    }
    if((newslot_stmt->var->symbol->local+1) & 0xfffffeff) {
        NG_ASSERT(0 && "Can't use <- with local variable");
        exit(1);
    }
    dk_local_variable* local_var = cmp_get_local_var(cmp_current_func(), newslot_stmt->var->symbol->name);
    if(local_var) {
        NG_ASSERT(0 && "Can't use <- with local variable");
        exit(1);
    }

    uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), newslot_stmt->var->symbol->name);
    cmp_add_opcode1(opcodes, newslot_stmt->line_number, OP_PUSH_CONST, operand1);

    if(newslot_stmt->expr) {
        cmp_add_opcode1(opcodes, newslot_stmt->line_number, OP_NEW_THIS_SLOT, newslot_stmt->var->symbol->global);
    } else {
        cmp_add_opcode1(opcodes, newslot_stmt->line_number, OP_DELETE_SLOT, newslot_stmt->var->symbol->global);
    }
}

static void cmp_assignment_statement_emit(dk_assign_statement* assignment_stmt, dk_opcodes* opcodes) {
    if(assignment_stmt->var->type != DK_EXPR_SYMBOL) {
        cmp_exp_emit(assignment_stmt->expr, opcodes);
        cmp_exp_emit(assignment_stmt->var, opcodes);
        if(opcodes->opcodes[opcodes->count - 1].op == OP_INDEX) {
            opcodes->opcodes[opcodes->count - 1].op = OP_STORE_INDEXED;
            return;
        }
        return;
    }
    cmp_exp_emit(assignment_stmt->expr, opcodes);

    uint32_t op;
    uint32_t slot;
    ng_string_t comment = {0};
    if(!assignment_stmt->var->symbol->global) {
        slot = assignment_stmt->var->symbol->local;
        comment = assignment_stmt->var->symbol->name;
        if (!((slot + 1) & 0xfffffeff)) {
            dk_local_variable* local = cmp_get_local_var(cmp_current_func(), assignment_stmt->var->symbol->name);
            if(!local) {
                slot = cmp_func_add_const_string(cmp_current_func(), assignment_stmt->var->symbol->name);
                op = OP_STORE_VAR;
            } else {
                slot = local->slot;
                op = OP_STORE_LOCAL;
            }
        } else {
            uint32_t upvar_depth = assignment_stmt->var->symbol->upvar_depth;
            if(upvar_depth) {
                cmp_add_opcode3(opcodes, assignment_stmt->line_number, OP_STORE_UPVAR, slot, upvar_depth, assignment_stmt->var->symbol->name);
                return;
            }
            op = OP_STORE_LOCAL;
        }
    } else {
        slot = cmp_func_add_const_string(cmp_current_func(), assignment_stmt->var->symbol->name);
        op = OP_STORE_ROOT;
    }
    cmp_add_opcode3(opcodes, assignment_stmt->line_number, op, slot, 0, comment);
}

static void cmp_global_statement_emit(dk_global_statement* global_stmt, dk_opcodes* opcodes) {
    cmp_exp_emit(global_stmt->expr, opcodes);
    dk_local_variable* local_var = cmp_get_local_var(cmp_current_func(), global_stmt->var);
    if(local_var) {
        NG_ASSERT(0 && "Can't use global statement with local variable");
        exit(1);
    }
    uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), global_stmt->var);
    cmp_add_opcode1(opcodes, global_stmt->line_number, OP_PUSH_CONST, operand1);
    cmp_add_opcode1(opcodes, global_stmt->line_number, OP_NEW_THIS_SLOT, 1);
}

static void cmp_statements_emit(dk_statements* statements, dk_opcodes* opcodes) {
    for(uint32_t i = 0; i < statements->count; i++) {
        dk_statement* stmt = statements->statements[i];
        switch(stmt->type) {
            case DK_STATEMENT_IF:
                cmp_if_statement_emit(stmt->if_statement, opcodes);
                break;
            case DK_STATEMENT_EXPR:
                cmp_exp_emit(stmt->expr, opcodes);
                if(stmt->expr->type == DK_EXPR_FUNC_CALL) {
                    opcodes->opcodes[opcodes->count - 1].op = OP_CALL;
                }
                break;
            case DK_STATEMENT_FUNC_DEF:
                cmp_func_def_emit(stmt->def_func_statement, opcodes);
                break;
            case DK_STATEMENT_FOR:
                cmp_for_statement_emit(stmt->for_statement, opcodes);
                break;
            case DK_STATEMENT_FOREACH:
                cmp_foreach_statement_emit(stmt->foreach_statement, opcodes);
                break;
            case DK_STATEMENT_BREAK:
            // TODO:
                cmp_break_statement_emit(opcodes, 0);
                break;
            case DK_STATEMENT_CONTINUE:
            // TODO:
                cmp_continue_statement_emit(opcodes, 0);
                break;
            case DK_STATEMENT_DO:
                cmp_do_while_statement_emit(stmt->do_statement, opcodes);
                break;
            case DK_STATEMENT_WHILE:
                cmp_while_statement_emit(stmt->while_statement, opcodes);
                break;
            case DK_STATEMENT_LOCAL:
                cmp_local_statement_emit(stmt->local_statement, opcodes);
                break;
            case DK_STATEMENT_RETURN:
                cmp_return_statement_emit(stmt->return_statement, opcodes);
                break;
            case DK_STATEMENT_NEWSLOT:
                cmp_newslot_statement_emit(stmt->newslot_statement, opcodes);
                break;
            case DK_STATEMENT_ASSIGNMENT:
                cmp_assignment_statement_emit(stmt->assignment, opcodes);
                break;
            case DK_STATEMENT_GLOBAL:
                cmp_global_statement_emit(stmt->global_statement, opcodes);
                break;
            default:
                printf("Statement type not implemented: %x\n", stmt->type);
                break;
        }
    }
}

static dk_local_variable* cmp_func_add_local(dk_func_t* func, ng_string_t var_name) {
    uint32_t slot_index = func->local_count;
    func->locals[slot_index] = (dk_local_variable){ .name = var_name, .depth = 0, .slot = slot_index };
    func->local_count++;
    return &func->locals[slot_index];
}

static uint32_t cmp_func_add_const(dk_func_t* func, dk_const_expr* const_expr) {
    switch (const_expr->type) {
    case DK_CONST_NULL:
        return 0xFFFFFFFF;
    case DK_CONST_INT:
        return cmp_func_add_const_int(func, const_expr->int_value);
    case DK_CONST_FLOAT:
        return cmp_func_add_const_float(func, const_expr->float_value);
    case DK_CONST_STRING:
        return cmp_func_add_const_string(func, const_expr->string);
    default:
        NG_ASSERT(0 && "Unsupported constant type");
        return -1;
    }
}

static uint32_t cmp_func_add_const_int(dk_func_t* func, int32_t value) {
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* const_expr = &func->consts[i];
        if(const_expr->type == DK_CONST_INT && const_expr->int_value == value) {
            return i;
        }
    }
    
    dk_const_expr* const_expr = ARENA_ALLOC(cmp_state.compiler.arena, dk_const_expr);
    *const_expr = (dk_const_expr){ .type = DK_CONST_INT, .int_value = value };
    func->consts[func->const_count++] = *const_expr;
    return func->const_count - 1;
}

static uint32_t cmp_func_add_const_float(dk_func_t* func, float value) {
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* const_expr = &func->consts[i];
        if(const_expr->type == DK_CONST_FLOAT && const_expr->float_value == value) {
            return i;
        }
    }
    
    dk_const_expr* const_expr = ARENA_ALLOC(cmp_state.compiler.arena, dk_const_expr);
    *const_expr = (dk_const_expr){ .type = DK_CONST_FLOAT, .float_value = value };
    func->consts[func->const_count++] = *const_expr;
    return func->const_count - 1;
}

static uint32_t cmp_func_add_const_string(dk_func_t* func, ng_string_t value) {
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* const_expr = &func->consts[i];
        if(const_expr->type == DK_CONST_STRING && str_equals(const_expr->string, value)) {
            return i;
        }
    }

    dk_const_expr* const_expr = ARENA_ALLOC(cmp_state.compiler.arena, dk_const_expr);
    *const_expr = (dk_const_expr){ .type = DK_CONST_STRING, .string = value };
    func->consts[func->const_count++] = *const_expr;
    return func->const_count - 1;
}

static void cmp_dump_opcode(uint32_t index, dk_opcode* opcode) {
    if(opcode->op == _OP_COMMENT_) {
        printf("[%04u:%04u]   %.*s\n", index, opcode->line_number, opcode->comment.size, opcode->comment.data);
        return;
    }
    const char* opcode_name = opcode_names[opcode->op & 0x3f];
    uint32_t data = cmp_opcode_data(opcode);
    uint32_t p1 = NG_PARAM2(data);
    uint32_t p2 = NG_PARAM3(data);
    if(opcode->comment.size > 0) {
        printf("[%04u:%04u]   %s %u %u PC: %u  // %.*s\n", index, opcode->line_number, opcode_name, p1, p2, opcode->pc, opcode->comment.size, opcode->comment.data);
    } else {
        printf("[%04u:%04u]   %s %u %u PC: %u\n", index, opcode->line_number, opcode_name, p1, p2, opcode->pc);
    }
}

static void cmp_dump_opcodes(dk_opcodes* opcodes) {
    for (uint32_t i = 0; i < opcodes->count; i++) {
        cmp_dump_opcode(i, &opcodes->opcodes[i]);
    }
}

static void dump_func(dk_func_t * func) {
    printf("Compiled function '%.*s' (%.*s) with %u opcodes, %u constants and %u locals:\n", func->name.size, func->name.data, func->guid.size, func->guid.data, func->opcodes.count, func->const_count, func->local_count);
    printf("Constants:\n");
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* const_expr = &func->consts[i];
        switch (const_expr->type) {
        case DK_CONST_STRING:
            printf("%04u: STRING '%.*s'\n", i, const_expr->string.size, const_expr->string.data);
            break;
        case DK_CONST_INT:
            printf("%04u: INT %d\n", i, const_expr->int_value);
            break;
        case DK_CONST_FLOAT:
            printf("%04u: FLOAT %f\n", i, const_expr->float_value);
            break;
        case DK_CONST_NULL:
            printf("%04u: NULL\n", i);
            break;
        default:
            printf("%04u: UNKNOWN CONST TYPE %d\n", i, const_expr->type);
            break;
        }
    }
    cmp_dump_opcodes(&func->opcodes);
}

static dk_opcode* cmp_find_opcode(dk_opcodes* opcodes, ng_string_t comment) {
    dk_func_t* func = cmp_current_func();
    for (uint32_t i = 0; i < func->opcodes.count; i++) {
        dk_opcode* opcode = &func->opcodes.opcodes[i];
        if(opcode->op == _OP_COMMENT_ && str_equals(opcode->comment, comment)) {
            return opcode;
        }
    }
    NG_ASSERT(0 && "Failed to find opcode for comment");
    return 0;
}

static void cmp_fixup(dk_opcodes* opcodes) {
    // PC assignment
    uint32_t pc = 0;
    for (uint32_t i = 0; i < opcodes->count; i++) {
        dk_opcode* opcode = &opcodes->opcodes[i];
        if(opcode->op != _OP_COMMENT_ && opcode->op != OP_REMOVED) {
            pc++;
        }
        opcode->pc = pc;
    }

    printf("Before fixup:\n");
    cmp_dump_opcodes(opcodes);

    // Fix up jump offsets
    for (uint32_t i = 0; i < opcodes->count; i++) {
        dk_opcode* opcode = &opcodes->opcodes[i];
        uint32_t op = opcode->op;
        switch (op) {
        case OP_ITERATE: case OP_ITERATEKV:
        case OP_JUMP: case OP_JUMP_TRUE:
        case OP_JUMP_FALSE: case OP_JUMP_TOPTRUE: case OP_JUMP_TOPFALSE: {
            dk_opcode* target_opcode = cmp_find_opcode(opcodes, opcode->comment); // look up the target label by name
            NG_ASSERT(target_opcode && "Failed to find target opcode for jump");
            // Encode relative offset into the upper bits of _op:
            opcode->op |= ((((int32_t)(target_opcode->pc - opcode->pc) + 0x7fff) << 7) & 0x7fff80);
            if(op != OP_ITERATE && op != OP_ITERATEKV) {
                opcode->operand1 = 0; // clear operand1, since we encoded the offset into _op
            }
            opcode->operand2 = 0; // clear operand2, since we encoded the offset into _op
        }
        break;
        default:
            break;
        }
    }

    // remove comment opcodes
    for (uint32_t i = 0; i < opcodes->count; i++) {
        dk_opcode* opcode = &opcodes->opcodes[i];
        uint8_t op = opcode->op & 0xff;
        if(op == _OP_COMMENT_ || op == OP_REMOVED) {
            // remove comment opcodes
            for (uint32_t j = i; j < opcodes->count - 1; j++) {
                opcodes->opcodes[j] = opcodes->opcodes[j + 1];
            }
            opcodes->count--;
            i--;
        }
    }
}

static void cmp_optimize(dk_opcodes* opcodes) {
    for (uint32_t i = 0; i < opcodes->count; i++) {
        dk_opcode* opcode = &opcodes->opcodes[i];
        uint8_t op = opcode->op & 0x3f;
        if(op >= OP_JUMP && op <= OP_JUMP_TOPFALSE) {
            dk_opcode* target_opcode = cmp_find_opcode(opcodes, opcode->comment);
            if(target_opcode->op == OP_JUMP) {
                 // jump threading optimization: if the target is an unconditional jump, we can jump directly to the final destination
                dk_opcode* final_target_opcode = cmp_find_opcode(opcodes, target_opcode->comment);
                opcode->comment = final_target_opcode->comment;
            }
        }
    }

    // PC assignment
    uint32_t pc = 0;
    for (uint32_t i = 0; i < opcodes->count; i++) {
        dk_opcode* opcode = &opcodes->opcodes[i];
        if(opcode->op != _OP_COMMENT_ && opcode->op != OP_REMOVED) {
            opcode->pc = pc++;
        }
    }

    // remove jumps to the next instruction
    for (uint32_t i = 0; i < opcodes->count; i++) {
        dk_opcode* opcode = &opcodes->opcodes[i];
        if(opcode->op == OP_JUMP) {
            dk_opcode* target_opcode = cmp_find_opcode(opcodes, opcode->comment);
            if(opcode->pc == target_opcode->pc) {
                // remove jumps to the next instruction
                opcode->op = OP_REMOVED;
            }
        }
    }

    // remove comment opcodes
    for (uint32_t i = 0; i < opcodes->count; i++) {
        dk_opcode* opcode = &opcodes->opcodes[i];
        uint8_t op = opcode->op & 0xff;
        if(op == OP_REMOVED) {
            // remove comment opcodes
            for (uint32_t j = i; j < opcodes->count - 1; j++) {
                opcodes->opcodes[j] = opcodes->opcodes[j + 1];
            }
            opcodes->count--;
            i--;
        }
    }
}

static void cmp_optimize_all(void) {
    dk_compiler* compiler = cmp_current_compiler();
    for (uint32_t i = 0; i < compiler->function_count; i++) {
        dk_func_t* func = compiler->functions[i];
        cmp_set_current_func(func);
        printf("Before optimization:\n");
        dump_func(func);
        cmp_optimize(&func->opcodes);
        cmp_fixup(&func->opcodes);
        printf("After optimization:\n");
        dump_func(func);
    }
}

static void cmp_add_return(dk_statements* statements) {
    dk_return_statement* return_stmt = ARENA_ALLOC(cmp_state.compiler.arena, dk_return_statement);
    return_stmt->expr = 0;
    dk_statement* return_statement = ARENA_ALLOC(cmp_state.compiler.arena, dk_statement);
    return_statement->type = DK_STATEMENT_RETURN;
    return_statement->return_statement = return_stmt;
    statements->statements[statements->count++] = return_statement;
}

static void cmp_compile(arena_t* arena, ng_string_t filename, ng_pack_data data) {
    dk_parser parser = parser_create(arena, data);
    cmp_state.compiler.arena = arena;
    cmp_state.compiler.filename = filename;
    dk_func_t* func = ARENA_ALLOC(arena, dk_func_t);
    func->guid = randomidentifier();
    func->filename = filename;
    func->name = NG_STRING("$root$");
    cmp_state.compiler.current_func = func;
    cmp_state.compiler.functions[cmp_state.compiler.function_count++] = func;
    dk_statements* statements = parser_parse_statements(&parser);
    cmp_add_return(statements);
    cmp_statements_emit(statements, &func->opcodes);
}

uint32_t cmp_opcode_data(dk_opcode* opcode) {
    uint32_t opcode_data;
    uint8_t code = opcode->op & 0x7f;
    if(code == 1 || code == 3 || code == 5 || code == 6 || code == 7 || code == 8 || code == 9 || code == 0xb || code == 0x15 || code == 0x16 || code == 0x17 || code == 0x18 || code == 0x1d || code == 0x1f || code == 0x20 || code == 0x21 || code == 0x23 || code == 0x24 || code == 0x25 || code == 0x26 || code == 0x2e || code == 0x2f || code == 0x30 || code == 0x31 || code == 0x32 || code == 0x33) {
        opcode_data =  (opcode->operand1 << 0x17) | opcode->op;
    } else if(code == 0 || code == 2 || code == 0x0c || code == 0x0d || code == 0xe || code == 0xf || code == 0x10 || code == 0x14 || code == 0x28 || code == 0x29 || code == 0x2a || code == 0x2b || code == 0x2c || code == 0x34 || code == 0x35) {
        opcode_data = opcode->op;
    } else {
        opcode_data =  (opcode->operand1 << 0x17) | (opcode->operand2 << 0x0F) | opcode->op;
    }
    return opcode_data;
}

static dk_compiler* cmp_current_compiler() {
    return &cmp_state.compiler;
}

static ng_pack_data ng_pack_data_from_file(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        printf("Failed to open file: %s\n", path);
        return (ng_pack_data){0};
    }
    fseek(file, 0, SEEK_END);
    size_t size = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t* data = malloc(size);
    fread(data, 1, size, file);
    fclose(file);
    return (ng_pack_data){ .data = data, .size = size };
}

static void write_string(ng_stream_writer* writer, ng_string_t str) {
    writer->write(writer, str.data, str.size);
    uint8_t null = 0;
    writer->write(writer, &null, sizeof(null));
}

static void write_func_bytecode(ng_stream_writer* writer, dk_func_t* func) {
    // unkwnown section
    uint32_t unk_marker =  0x7F46a125;
    writer->write(writer, (uint8_t*)&unk_marker, sizeof(unk_marker));
    uint32_t unk = 0;
    writer->write(writer, (uint8_t*)&unk, sizeof(unk));
    uint32_t unk2 = 1;
    writer->write(writer, (uint8_t*)&unk2, sizeof(unk2));
    uint16_t unk3 = 1025;
    writer->write(writer, (uint8_t*)&unk3, sizeof(unk3));

    // function header section
    uint32_t func_marker = 0x16F94B62;
    uint32_t func_size = 0; // placeholder, to be updated later
    writer->write(writer, (uint8_t*)&func_marker, sizeof(func_marker));
    uint64_t pos = writer->get_pos(writer);
    writer->write(writer, (uint8_t*)&func_size, sizeof(func_size));
    write_string(writer, func->guid);
    write_string(writer, func->name);
    write_string(writer, func->filename);
    
    uint32_t flags = 0;
    if (func->uses_upvars) flags |= 1;
    flags |= (func->arg_count & 0xFF);
    flags |= ((func->param_defaults.count & 0xFF) << 8);
    flags |= ((func->local_count & 0xFF) << 16);
    writer->write(writer, (uint8_t*)&flags, sizeof(flags));
    writer->write(writer, (uint8_t*)&func->const_count, sizeof(func->const_count));
    for (uint32_t i = 0; i < func->param_defaults.count; i++) {
        writer->write(writer, (uint8_t*)&func->param_defaults.data[i], sizeof(uint32_t));
    }
    writer->write(writer, (uint8_t*)"\xFF", sizeof(uint8_t)); // marker for end of function header
    uint64_t end_pos = writer->get_pos(writer);
    writer->set_pos(writer, pos);
    func_size = (uint32_t)(end_pos - pos - 4);
    writer->write(writer, (uint8_t*)&func_size, sizeof(func_size)); // update size
    writer->set_pos(writer, end_pos);

    // strings section
    uint32_t str_marker = 0x983f1cfa;
    writer->write(writer, (uint8_t*)&str_marker, sizeof(str_marker));
    dk_compiler* compiler = cmp_current_compiler();
    ng_mem_stream_t context;
    pos = arena_pos(compiler->arena);
    uint8_t* buf = ARENA_ALLOC_ARRAY(compiler->arena, uint8_t, MB(6));
    ng_stream_writer mem_writer = ng_mem_stream(&context, buf, MB(6));
    uint32_t* string_offsets = ARENA_ALLOC_ARRAY(compiler->arena, uint32_t, func->const_count);
    uint32_t j = 0;
    uint32_t string_offset = 0;
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* expr = &func->consts[i];
        if(expr->type == DK_CONST_STRING) {
            mem_writer.write(&mem_writer, expr->string.data, expr->string.size);        
            mem_writer.write(&mem_writer, (uint8_t*)"\0", 1);
            string_offsets[j++] = string_offset;
            string_offset += expr->string.size + 1;
        }
    }
    
    uint32_t str_data_size = (uint32_t)mem_writer.get_pos(&mem_writer);
    writer->write(writer, (uint8_t*)&str_data_size, sizeof(str_data_size));
    writer->write(writer, buf, str_data_size);  

    // consts section
    uint32_t const_marker = 0xfd4bc33a;
    writer->write(writer, (uint8_t*)&const_marker, sizeof(const_marker));
    uint32_t const_data_size = 2 * sizeof(uint32_t) * func->const_count; // type + value for each const, only supporting string consts for now
    writer->write(writer, (uint8_t*)&const_data_size, sizeof(const_data_size));
    j = 0;
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* expr = &func->consts[i];
        if(expr->type == DK_CONST_STRING) {
            uint32_t type = 0x204; // string
            writer->write(writer, (uint8_t*)&type, sizeof(type));
            writer->write(writer, (uint8_t*)&string_offsets[j++], sizeof(uint32_t)); // offset in strings section
        } else if(expr->type == DK_CONST_INT) {
            uint32_t type = 0x102; // int
            writer->write(writer, (uint8_t*)&type, sizeof(type));
            writer->write(writer, (uint8_t*)&expr->int_value, sizeof(expr->int_value));
        } else if(expr->type == DK_CONST_FLOAT) {
            uint32_t type = 0x103; // float
            writer->write(writer, (uint8_t*)&type, sizeof(type));
            writer->write(writer, (uint8_t*)&expr->float_value, sizeof(expr->float_value));
        } else {
            NG_ASSERT(0 && "Unsupported constant type");
        }
    }
    arena_restore(compiler->arena, pos);

    // instructions section
    uint32_t instr_marker =  0x55ed4d1d;
    uint32_t instr_data_size = func->opcodes.count * sizeof(uint32_t);
    writer->write(writer, (uint8_t*)&instr_marker, sizeof(instr_marker));
    writer->write(writer, (uint8_t*)&instr_data_size, sizeof(instr_data_size));
    for (uint32_t i = 0; i < func->opcodes.count; i++) {
        dink_opcode_t* opcode = &func->opcodes.opcodes[i];
        uint32_t opcode_data = cmp_opcode_data(opcode);
        writer->write(writer, (uint8_t*)&opcode_data, sizeof(opcode_data));
    }

    // line infos section
    uint32_t line_info_marker = 0x62D34042;
    writer->write(writer, (uint8_t*)&line_info_marker, sizeof(line_info_marker));
    uint64_t line_info_pos = writer->get_pos(writer);
    uint32_t line_info_data_size = 0;
    writer->write(writer, (uint8_t*)&line_info_data_size, sizeof(line_info_data_size));
    if(func->opcodes.count) {
        uint32_t line = func->opcodes.opcodes[0].line_number;
        uint32_t from = 0;
        uint32_t to = 0;
        for (uint32_t i = 0; i < func->opcodes.count; i++) {
            if(line != func->opcodes.opcodes[i].line_number) {
                to = i - 1;
                // write each line info
                writer->write(writer, (uint8_t*)&line, sizeof(line));
                writer->write(writer, (uint8_t*)&from, sizeof(from));
                writer->write(writer, (uint8_t*)&to, sizeof(to)); 
                line = func->opcodes.opcodes[i].line_number;
                from = i;
            }   
        }

        // write last line info
        to = func->opcodes.count - 1;
        writer->write(writer, (uint8_t*)&line, sizeof(line));
        writer->write(writer, (uint8_t*)&from, sizeof(from));
        writer->write(writer, (uint8_t*)&to, sizeof(to));

        // update line info size
        uint64_t end_line_info_pos = writer->get_pos(writer);
        writer->set_pos(writer, line_info_pos);
        line_info_data_size = (uint32_t)(end_line_info_pos - line_info_pos - 4);
        writer->write(writer, (uint8_t*)&line_info_data_size, sizeof(line_info_data_size)); // update size
        writer->set_pos(writer, end_line_info_pos);
    }
    
    // end marker
    uint32_t end_marker = 0x470DA31C;
    uint32_t end_size = 0;
    writer->write(writer, (uint8_t*)&end_marker, sizeof(end_marker));
    writer->write(writer, (uint8_t*)&end_size, sizeof(end_size));

}

/// @brief Write the bytecode of a compiler to a file
/// @param compiler The compiler containing the bytecode
/// @param path The path to the output file
static void write_bytecode_to_file(dk_compiler* compiler, const char* path) {
    FILE* file = fopen(path, "wb");
    ng_mem_stream_t context;
    uint64_t pos = arena_pos(compiler->arena);
    uint8_t* buf = ARENA_ALLOC_ARRAY(compiler->arena, uint8_t, MB(6));
    for (uint32_t i = 0; i < compiler->function_count; i++) {
        dk_func_t* func = compiler->functions[i];
        uint32_t func_marker = 0x3441789C;
        fwrite(&func_marker, sizeof(uint32_t), 1, file);
        ng_stream_writer writer = ng_mem_stream(&context, buf, MB(6));
        write_func_bytecode(&writer, func);
        uint32_t func_size = (uint32_t)writer.get_pos(&writer);
        fwrite(&func_size, sizeof(uint32_t), 1, file);
        fwrite(buf, 1, func_size, file);
    }
    fclose(file);
    arena_restore(compiler->arena, pos);
}

static char* to_c_string(ng_string_t str) {
  char* slot_key = ARENA_ALLOC_ARRAY(state.arena, char, str.size + 1);
  memcpy(slot_key, str.data, str.size);
  slot_key[str.size] = '\0';
  return slot_key;
}

static void compile_script(const char* path) {
    ng_pack_data script = ng_pack_data_from_file(path);
    if (!script.size) {
        printf("Failed to parse script: %s\n", path);
        return;
    }
    ng_string_t filename = NG_STRING(get_filename(path));
    cmp_compile(state.arena, filename, script);

    ng_string_t dir = get_dir(path);

    for (uint32_t i = 0; i < cmp_state.compiler.import_count; i++) {
        ng_string_t import_filename = cmp_state.compiler.imports[i];
        ng_string_t import_path = str_format(state.arena, "%.*s/%.*s", (int)dir.size, dir.data, (int)import_filename.size, import_filename.data);
        printf("Importing module: %.*s\n", import_filename.size, import_filename.data);
        script = ng_pack_data_from_file(to_c_string(import_path));
        cmp_compile(state.arena, import_filename, script);
    }

    cmp_optimize_all();
}

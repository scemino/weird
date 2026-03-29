static struct {
    dk_compiler compiler;
} cmp_state;

static void cmp_compile(arena_t* arena, ng_string_t filename, ng_pack_data data);
static void dump_func(dk_func_t * func);
static void cmp_add_opcode(dk_opcodes* opcodes, uint32_t op);
static void cmp_add_opcode1(dk_opcodes* opcodes, uint32_t op, uint32_t operand1);
static void cmp_add_opcode2(dk_opcodes* opcodes, uint32_t op, uint32_t operand1, uint32_t operand2);
static void cmp_add_opcode3(dk_opcodes* opcodes, uint32_t op, uint32_t operand1, uint32_t operand2, ng_string_t comment);
static uint32_t cmp_func_add_const(dk_func_t* func, dk_const_expr* const_expr);
static uint32_t cmp_func_add_const_int(dk_func_t* func, int32_t value);
static uint32_t cmp_func_add_const_string(dk_func_t* func, ng_string_t value);
static dk_local_variable* cmp_func_add_local(dk_func_t* func, ng_string_t var_name);

static void cmp_const_exp_emit(dk_const_expr* const_expr, dk_opcodes* opcodes);
static void cmp_symbol_exp_emit(ng_string_t symbol, dk_opcodes* opcodes);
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

static dk_func_t* cmp_current_func() {
    NG_ASSERT(cmp_state.compiler.current_func && "No current function in compiler state");
    return cmp_state.compiler.current_func;
}

static void cmp_add_opcode(dk_opcodes* opcodes, uint32_t op) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = 0, .operand2 = 0 };
}

static void cmp_add_opcode1(dk_opcodes* opcodes, uint32_t op, uint32_t operand1) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = operand1, .operand2 = 0 };
}

static void cmp_add_opcode2(dk_opcodes* opcodes, uint32_t op, uint32_t operand1, uint32_t operand2) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = operand1, .operand2 = operand2 };
}

static void cmp_add_opcode3(dk_opcodes* opcodes, uint32_t op, uint32_t operand1, uint32_t operand2, ng_string_t comment) {
    NG_ASSERT(opcodes->count < MAX_OPCODES);
    opcodes->opcodes[opcodes->count++] = (dk_opcode){ .op = op, .operand1 = operand1, .operand2 = operand2, .comment = comment };
}

static void cmp_const_exp_emit(dk_const_expr* const_expr, dk_opcodes* opcodes) {
    if(const_expr->type == DK_CONST_NULL) {
        cmp_add_opcode(opcodes, OP_PUSH_NULL);
        return;
    }
    uint32_t const_index = cmp_func_add_const(cmp_state.compiler.current_func, const_expr);
    cmp_add_opcode1(opcodes, OP_PUSH_CONST, const_index);
}

static void cmp_symbol_exp_emit(ng_string_t symbol, dk_opcodes* opcodes) {
    uint32_t const_index = cmp_func_add_const_string(cmp_state.compiler.current_func, symbol);
    cmp_add_opcode1(opcodes, OP_PUSH_VAR, const_index);
}

static void cmp_func_call_exp_emit(dk_func_call_expr* func_call_expr, dk_opcodes* opcodes) {
    for(uint32_t i = 0; i < func_call_expr->arg_count; i++) {
        cmp_exp_emit(func_call_expr->args[i], opcodes);
    }
    cmp_exp_emit(func_call_expr->target, opcodes);
    cmp_add_opcode1(opcodes, OP_CALL, func_call_expr->arg_count);
}

static void cmp_math_exp_emit(dk_math_expr* math_expr, dk_opcodes* opcodes) {
    cmp_exp_emit(math_expr->left, opcodes);
    if(math_expr->right) {
        cmp_exp_emit(math_expr->right, opcodes);
    }
    switch(math_expr->op) {
        case '.': {
            cmp_add_opcode2(opcodes, OP_INDEX, 0, 0);
            break;
        }
        case '!':
            cmp_add_opcode(opcodes, OP_UNOT);
            break;
        case '-':
            cmp_add_opcode(opcodes, OP_UMINUS);
            break;
        case '~':
            cmp_add_opcode(opcodes, OP_UONECOMP);
            break;
        default:
            cmp_add_opcode2(opcodes, OP_MATH, 0, math_expr->op); // TODO: math op
            break;
    }
}

static void cmp_ternary_emit(dk_ternary_expr* ternary_expr, dk_opcodes* opcodes) {
    cmp_exp_emit(ternary_expr->condition, opcodes);
    cmp_add_opcode(opcodes, OP_JUMP_FALSE); // TODO: jump offset
    cmp_exp_emit(ternary_expr->then_branch, opcodes);
    cmp_add_opcode(opcodes, OP_JUMP); // TODO: jump offset
    cmp_exp_emit(ternary_expr->else_branch, opcodes);
}

static void cmp_array_emit(dk_array_expr* array_expr, dk_opcodes* opcodes) {
    for(uint32_t i = 0; i < array_expr->element_count; i++) {
        cmp_exp_emit(array_expr->elements[i], opcodes);
    }

    uint32_t operand1 = cmp_func_add_const_int(cmp_state.compiler.current_func, array_expr->element_count);
    cmp_add_opcode1(opcodes, OP_NEW_ARRAY, operand1);
}

static void cmp_table_emit(dk_table_expr* table_expr, dk_opcodes* opcodes) {
    cmp_add_opcode(opcodes, OP_NEW_TABLE);
    for(uint32_t i = 0; i < table_expr->element_count; i++) {
        cmp_add_opcode(opcodes, OP_DUP_TOP);
        uint32_t operand1 = cmp_func_add_const_string(cmp_state.compiler.current_func, table_expr->keys[i]);
        cmp_exp_emit(table_expr->values[i], opcodes);
        cmp_add_opcode1(opcodes, OP_NEW_SLOT, operand1);
    }
    cmp_add_opcode1(opcodes, OP_NEW_TABLE, 1);
}

static void cmp_exp_emit(dk_expr* expr, dk_opcodes* opcodes) {
    switch(expr->type) {
        case DK_EXPR_CONST:
            cmp_const_exp_emit(expr->const_expr, opcodes);
            break;
        case DK_EXPR_SYMBOL:
            cmp_symbol_exp_emit(expr->symbol, opcodes);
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
    cmp_add_opcode3(opcodes, OP_PUSH_FUNCTION, operand1, 0, func_def->guid);
    // TODO: OP_STORE_LOCAL
    operand1 = cmp_func_add_const_string(cmp_current_func(), func_def->name);
    cmp_add_opcode3(opcodes, OP_STORE_ROOT, operand1, 0, func_def->name);
}

static void cmp_if_statement_emit(dk_if_statement* if_stmt, dk_opcodes* opcodes) {
    ng_string_t comment = if_stmt->else_branch ? if_stmt->else_label : if_stmt->end_label;
    cmp_exp_emit(if_stmt->condition, opcodes);
    cmp_add_opcode3(opcodes, OP_JUMP_FALSE, 0, 0, comment);
    cmp_statements_emit(if_stmt->then_branch, opcodes);
    if(if_stmt->else_branch) {
        cmp_add_opcode3(opcodes, OP_JUMP, 0, 0, if_stmt->end_label);
        cmp_add_opcode3(opcodes, _OP_COMMENT_, 0, 0, if_stmt->else_label);
        cmp_statements_emit(if_stmt->else_branch, opcodes);
    }
    cmp_add_opcode3(opcodes, _OP_COMMENT_, 0, 0, if_stmt->end_label);
}

static void cmp_for_statement_emit(dk_for_statement* for_stmt, dk_opcodes* opcodes) {
    if(for_stmt->var->type != DK_EXPR_SYMBOL) {
        NG_ASSERT(0 && "For loop variable must be a symbol");
        return;
    }

    cmp_exp_emit(for_stmt->from, opcodes);
}

static void cmp_local_statement_emit(dk_local_statement* local, dk_opcodes* opcodes) {
    cmp_exp_emit(local->expr, opcodes);
    cmp_add_opcode3(opcodes, OP_STORE_LOCAL, local->local->slot, 0, NG_STRING("Store local variable"));
}

static void cmp_return_statement_emit(dk_return_statement* return_stmt, dk_opcodes* opcodes) {
    uint32_t operand1 = 0;
    if(return_stmt->expr) {
        operand1 = 1;
        cmp_exp_emit(return_stmt->expr, opcodes);
    }
    cmp_add_opcode1(opcodes, OP_RETURN, operand1);
}

static void cmp_newslot_statement_emit(dk_newslot_statement* newslot_stmt, dk_opcodes* opcodes) {
    NG_ASSERT(newslot_stmt->var->type == DK_EXPR_SYMBOL && "New slot target must be a symbol");
    if(newslot_stmt->expr) {
        cmp_exp_emit(newslot_stmt->expr, opcodes);
    }
    uint32_t operand1 = cmp_func_add_const_string(cmp_current_func(), newslot_stmt->var->symbol);
    cmp_add_opcode1(opcodes, OP_PUSH_CONST, operand1);
    cmp_add_opcode1(opcodes, OP_NEW_THIS_SLOT, 0);
}

static void cmp_statements_emit(dk_statements* statements, dk_opcodes* opcodes) {
    for(uint32_t i = 0; i < statements->count; i++) {
        dk_statement* stmt = statements->statements[i];
        switch(stmt->type) {
            case DK_STATEMENT_EXPR:
                cmp_exp_emit(stmt->expr, opcodes);
                break;
            case DK_STATEMENT_FUNC_DEF:
                cmp_func_def_emit(stmt->def_func_statement, opcodes);
                break;
            case DK_STATEMENT_IF:
                cmp_if_statement_emit(stmt->if_statement, opcodes);
                break;
            case DK_STATEMENT_FOR:
                cmp_for_statement_emit(stmt->for_statement, opcodes);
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
            default:
                printf("Statement type not implemented: %x\n", stmt->type);
                break;
        }
    }
}

static dk_local_variable* cmp_func_add_local(dk_func_t* func, ng_string_t var_name) {
    func->locals[func->local_count++] = (dk_local_variable){ .name = var_name, .depth = 0, .slot = func->local_count };
    return &func->locals[func->local_count - 1];
}

static uint32_t cmp_func_add_const(dk_func_t* func, dk_const_expr* const_expr) {
    switch (const_expr->type)
    {
    case DK_CONST_INT:
        return cmp_func_add_const_int(func, const_expr->int_value);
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

static uint32_t cmp_func_add_const_string(dk_func_t* func, ng_string_t value) {
    for (uint32_t i = 0; i < func->const_count; i++)
    {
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
    if(opcode->op == 0x48) {
        printf("[%04u]   %.*s\n", index, opcode->comment.size, opcode->comment.data);
        return;
    }
    const char* opcode_name = opcode_names[opcode->op & 0x3f];
    if(opcode->comment.size > 0) {
        printf("[%04u]   %s %u // %.*s\n", index, opcode_name, opcode->operand1, opcode->comment.size, opcode->comment.data);
    } else {
        printf("[%04u]   %s %u\n", index, opcode_name, opcode->operand1);
    }
}

static void dump_func(dk_func_t * func) {
    printf("Compiled function '%.*s' with %u opcodes and %u constants:\n", func->name.size, func->name.data, func->opcodes.count, func->const_count);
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
        case DK_CONST_NULL:
            printf("%04u: NULL\n", i);
            break;
        default:
            printf("%04u: UNKNOWN CONST TYPE %d\n", i, const_expr->type);
            break;
        }
    }
    for (uint32_t i = 0; i < func->opcodes.count; i++) {
        dk_opcode* opcode = &func->opcodes.opcodes[i];
        cmp_dump_opcode(i, opcode);
    }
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
    dk_return_statement* return_stmt = ARENA_ALLOC(arena, dk_return_statement);
    return_stmt->expr = 0;

    dk_statement* return_statement = ARENA_ALLOC(arena, dk_statement);
    return_statement->type = DK_STATEMENT_RETURN;
    return_statement->return_statement = return_stmt;
    statements->statements[statements->count++] = return_statement;
    cmp_statements_emit(statements, &func->opcodes);
    dump_func(func);

    for (uint32_t i = 0; i < statements->count; i++) {
        dk_statement* statement = statements->statements[i];
        if(statement->type == DK_STATEMENT_FUNC_DEF) {
            if(statement->def_func_statement->body) {
                cmp_state.compiler.current_func = statement->def_func_statement->func;
                cmp_state.compiler.functions[cmp_state.compiler.function_count++] = statement->def_func_statement->func;
                dk_statement* return_statement = ARENA_ALLOC(arena, dk_statement);
                return_statement->type = DK_STATEMENT_RETURN;
                return_statement->return_statement = return_stmt;
                statement->def_func_statement->body->statements[statement->def_func_statement->body->count++] = return_statement;
                cmp_statements_emit(statement->def_func_statement->body, &statement->def_func_statement->func->opcodes);
                dump_func(statement->def_func_statement->func);
            }
        }
    }
}

static dk_compiler* cmp_current_compiler() {
    return &cmp_state.compiler;
}
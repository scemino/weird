#define MAX_TABLE_VALUES 64
#define MAX_STATEMENTS 2048

typedef enum dk_expr_type {
    DK_EXPR_CONST,
    DK_EXPR_FUNC_CALL,
    DK_EXPR_MATH,
    DK_EXPR_TERNARY,
    DK_EXPR_SYMBOL,
    DK_EXPR_ARRAY,
    DK_EXPR_TABLE,
} dk_expr_type;

typedef struct dk_expr dk_expr;

typedef enum dk_const_type {
    DK_CONST_STRING,
    DK_CONST_INT,
    DK_CONST_HEX_INT,
    DK_CONST_HEX_NULL,
} dk_const_type;

typedef struct dk_const_expr {
    dk_const_type type;
    ng_string_t string;
    int32_t int_value;
    float float_value;
    int32_t user_data;
} dk_const_expr;

typedef struct dk_func_call_expr {
    ng_string_t target;
    dk_expr* args[10];
    uint32_t arg_count;
} dk_func_call_expr;

typedef struct dk_math_expr {
    char op;
    dk_expr* left;
    dk_expr* right;
} dk_math_expr;

typedef struct dk_ternary_expr {
    dk_expr* condition;
    dk_expr* then_branch;
    dk_expr* else_branch;
} dk_ternary_expr;

typedef struct dk_array_expr {
    dk_expr* elements[10];
    uint32_t element_count;
} dk_array_expr;

typedef struct dk_table_expr {
    ng_string_t keys[MAX_TABLE_VALUES];
    dk_expr* values[MAX_TABLE_VALUES];
    uint32_t element_count;
} dk_table_expr;

typedef struct dk_expr {
    dk_expr_type type;
    union {
        dk_const_expr* const_expr;
        dk_func_call_expr* func_call;
        dk_math_expr* math_expr;
        dk_ternary_expr* ternary_expr;
        ng_string_t symbol;
        dk_array_expr* array;
        dk_table_expr* table;
    };
} dk_expr;

typedef struct dk_statements dk_statements;

typedef struct dk_func_def {
    ng_string_t name;
    ng_string_t args[10];
    uint8_t arg_count;
    ng_string_t script_name;
    dk_statements* body;
} dk_func_def;

typedef struct dk_if {
    dk_expr* condition;
    dk_statements* then_branch;
    dk_statements* else_branch;
} dk_if;

typedef struct dk_local {
    ng_string_t name;
    dk_expr* value;
} dk_local;

typedef enum dk_statement_type {
    DK_STATEMENT_EXPR,
    DK_STATEMENT_FUNC_DEF,
    DK_STATEMENT_LOCAL,
    DK_STATEMENT_RETURN,
    DK_STATEMENT_IF,
} dk_statement_type;

typedef struct dk_statement {
    dk_statement_type type;
    union {
        dk_expr* expr;
        dk_func_def* func;
        dk_if* if_statement;
        dk_local* local;
    };
} dk_statement;

typedef struct dk_statements {
    dk_statement* statements[MAX_STATEMENTS];
    uint32_t count;
} dk_statements;

typedef struct dk_parser {
    arena_t* arena;
    dk_lexer lexer;
    dk_statements statements;
} dk_parser;

dk_expr* parser_parse_expression(dk_parser* parser);
dk_statement* parser_parse_statement(dk_parser* parser);
dk_statements* parser_parse_statements(dk_parser* parser);

dk_parser parser_create(arena_t* arena, ng_pack_data data) {
    dk_lexer lex = lex_create_lexer(data);
    return (dk_parser){ .lexer = lex, .arena = arena };
}

bool parser_read_token(dk_lexer* lex, dk_token* token) {
    bool res = lex_read_token(lex, token);
    while(res && (token->id == DK_TOKEN_COMMENT || token->id == DK_TOKEN_WHITESPACE || token->id == DK_TOKEN_NEWLINE)) {
        res = lex_read_token(lex, token);
    }
    return res;
}

void parser_expect_token(dk_lexer* lex, dk_token_id token_id) {
    dk_token token;
    bool res = lex_read_token(lex, &token);
    while(res && (token.id == DK_TOKEN_COMMENT || token.id == DK_TOKEN_WHITESPACE || token.id == DK_TOKEN_NEWLINE)) {
        res = lex_read_token(lex, &token);
    }
    NG_ASSERT(res && token.id == token_id);
}

dk_token_id parser_read_token_id(dk_lexer* lex) {
    dk_token tmp = {0};
    parser_read_token(lex, &tmp);
    return tmp.id;
}

bool parser_match(dk_parser* parser, ...) {
    va_list args;
    va_start(args, parser);
    uint32_t pos = parser->lexer._pos;
    int id = parser_read_token_id(&parser->lexer);
    while(1) {
        int expected = va_arg(args, int);
        if(expected == -1 || id != expected) {
            parser->lexer._pos = pos;
            va_end(args);
            return expected == -1;
        }
        id = parser_read_token_id(&parser->lexer);
    }
    va_end(args);
    parser->lexer._pos = pos;
    return false;
}

ng_string_t parser_identifier(dk_parser* parser) {
    dk_token tmp;
    parser_read_token(&parser->lexer, &tmp);
    NG_ASSERT(tmp.id == DK_TOKEN_IDENTIFIER);
    return (ng_string_t){ .data = parser->lexer._data.data + tmp.start, .size = tmp.end - tmp.start };
}

dk_func_call_expr* parser_parse_func_call(dk_parser* parser) {
    dk_func_call_expr* func_call = ARENA_ALLOC(parser->arena, dk_func_call_expr);
    func_call->target = parser_identifier(parser); // function name
    func_call->arg_count = 0;
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    do {
        parser_read_token(&parser->lexer, &tmp);
        if(tmp.id == DK_TOKEN_RIGHTPAREN) {
            break;
        }
        parser->lexer._pos = tmp.start; // unconsume token
        dk_expr* arg = parser_parse_expression(parser);
        parser_read_token(&parser->lexer, &tmp); // consume ',' or ')'
        NG_ASSERT(tmp.id == DK_TOKEN_COMMA || tmp.id == DK_TOKEN_RIGHTPAREN);
        func_call->args[func_call->arg_count++] = arg;
    } while(tmp.id != DK_TOKEN_RIGHTPAREN);

    return func_call;
}

dk_array_expr* parser_array(dk_parser* parser) {
    dk_array_expr* array = ARENA_ALLOC(parser->arena, dk_array_expr);
    array->element_count = 0;
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTBRACKET); // consume '['
    do {
        parser_read_token(&parser->lexer, &tmp);
        if(tmp.id == DK_TOKEN_RIGHTBRACKET) {
            break;
        }
        parser->lexer._pos = tmp.start; // unconsume token
        dk_expr* element = parser_parse_expression(parser);
        parser_read_token(&parser->lexer, &tmp); // consume ',' or ']'
        if(tmp.id != DK_TOKEN_COMMA && tmp.id != DK_TOKEN_RIGHTBRACKET) {
            parser->lexer._pos = tmp.start; // unconsume token
        }
        array->elements[array->element_count++] = element;
    } while(tmp.id != DK_TOKEN_RIGHTBRACKET);

    return array;
}

ng_string_t parser_string(dk_parser* parser) {
    dk_token tmp;
    parser_read_token(&parser->lexer, &tmp);
    NG_ASSERT(tmp.id == DK_TOKEN_STRING);
    return (ng_string_t){ .data = parser->lexer._data.data + tmp.start, .size = tmp.end - tmp.start };
}

dk_table_expr* parser_table(dk_parser* parser) {
    dk_table_expr* table = ARENA_ALLOC(parser->arena, dk_table_expr);
    table->element_count = 0;
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTCURLY); // consume '{'
    do {
        parser_read_token(&parser->lexer, &tmp);
        if(tmp.id == DK_TOKEN_RIGHTCURLY) {
            break;
        }
        parser->lexer._pos = tmp.start; // unconsume token
        ng_string_t key = parser_string(parser);
        parser_expect_token(&parser->lexer, DK_TOKEN_COLON); // consume ':'
        dk_expr* value = parser_parse_expression(parser);
        parser_read_token(&parser->lexer, &tmp); // consume ',' or '}'
        // NG_ASSERT(tmp.id == DK_TOKEN_COMMA || tmp.id == DK_TOKEN_RIGHTCURLY);

        if(tmp.id != DK_TOKEN_COMMA && tmp.id != DK_TOKEN_RIGHTCURLY) {
            parser->lexer._pos = tmp.start; // unconsume token
        }
        table->keys[table->element_count] = key;
        table->values[table->element_count] = value;
        table->element_count++;
    } while(tmp.id != DK_TOKEN_RIGHTCURLY);

    return table;
}

dk_expr* parser_parse_factor(dk_parser* parser) {
    dk_expr* expr = ARENA_ALLOC(parser->arena, dk_expr);
    if(parser_match(parser, DK_TOKEN_STRING, -1)) {
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume string token
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_STRING;
        expr->const_expr->string = (ng_string_t){ .data = parser->lexer._data.data + tmp.start, .size = tmp.end - tmp.start };
    } else if(parser_match(parser, DK_TOKEN_NUMBER, -1)) {
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_INT;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume number token
        // expr->const_expr->int_value = lex_parse_number(&parser->lexer); // TODO
    } else if(parser_match(parser, DK_TOKEN_HEX_NUMBER, -1)) {
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_HEX_INT;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume hex number token
        // expr->const_expr->int_value = lex_parse_hex_number(&parser->lexer); // TODO
    } else if(parser_match(parser, DK_TOKEN_NULL, -1)) {
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_HEX_NULL;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume null token
    } else if(parser_match(parser, DK_TOKEN_IDENTIFIER, DK_TOKEN_LEFTPAREN, -1)) {
        expr->type = DK_EXPR_FUNC_CALL;
        expr->func_call = parser_parse_func_call(parser);
    } else if(parser_match(parser, DK_TOKEN_IDENTIFIER, -1)) {
        expr->type = DK_EXPR_SYMBOL;
        expr->symbol = parser_identifier(parser);
    } else if(parser_match(parser, DK_TOKEN_LEFTBRACKET, -1)) {
        expr->type = DK_EXPR_ARRAY;
        expr->array = parser_array(parser);
    } else if(parser_match(parser, DK_TOKEN_LEFTCURLY, -1)) {
        expr->type = DK_EXPR_TABLE;
        expr->table = parser_table(parser);
    } else if(parser_match(parser, DK_TOKEN_NOT, -1)) {
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume ! token
        dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
        math_expr->op = '!';
        math_expr->left = parser_parse_expression(parser);
        expr->type = DK_EXPR_MATH;
        expr->math_expr = math_expr;
    } else {
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp);
        NG_ASSERT(0 && "unexpected token");
    }
    return expr;
}

dk_expr* parser_parse_prefixed_expr(dk_parser* parser) {
    dk_expr* exp = parser_parse_factor(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_DOT: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = '.';
                math_expr->left = exp;
                math_expr->right = parser_parse_expression(parser);
                exp = ARENA_ALLOC(parser->arena, dk_expr);
                exp->type = DK_EXPR_MATH;
                exp->math_expr = math_expr;
                break;
            }
            case DK_TOKEN_LEFTBRACKET: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = '.';
                math_expr->left = exp;
                math_expr->right = parser_parse_factor(parser);
                exp = ARENA_ALLOC(parser->arena, dk_expr);
                exp->type = DK_EXPR_MATH;
                exp->math_expr = math_expr;
                parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTBRACKET); // consume ']'
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return exp;
        }
    }
}

dk_expr* parser_parse_mult_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_prefixed_expr(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_MULTIPLY:
            case DK_TOKEN_DIVIDE: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_MULTIPLY ? '*' : '/';
                math_expr->left = expr;
                math_expr->right = parser_parse_prefixed_expr(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
    return expr;
}

dk_expr* parser_parse_plus_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_mult_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_PLUS:
            case DK_TOKEN_MINUS: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_PLUS ? '+' : '-';
                math_expr->left = expr;
                math_expr->right = parser_parse_mult_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_shift_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_plus_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_SHIFT_LEFT:
            case DK_TOKEN_SHIFT_RIGHT: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_SHIFT_LEFT ? '<' : '>';
                math_expr->left = expr;
                math_expr->right = parser_parse_plus_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_comp_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_shift_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_LESS:
            case DK_TOKEN_LESSEQUALS:
            case DK_TOKEN_GREATER:
            case DK_TOKEN_GREATEREQUALS: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id;
                math_expr->left = expr;
                math_expr->right = parser_parse_shift_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_eq_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_comp_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_EQUALS:
            case DK_TOKEN_NOT_EQUALS: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_EQUALS ? '=' : '!';
                math_expr->left = expr;
                math_expr->right = parser_parse_comp_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_bitwise_and_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_eq_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_AMPERSAND: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = '&';
                math_expr->left = expr;
                math_expr->right = parser_parse_eq_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_bitwise_xor_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_and_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_CARET: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = '^';
                math_expr->left = expr;
                math_expr->right = parser_parse_bitwise_and_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_bitwise_or_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_xor_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_OR: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = '|';
                math_expr->left = expr;
                math_expr->right = parser_parse_bitwise_xor_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_bitwise_logical_and_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_xor_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_AND: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = '&';
                math_expr->left = expr;
                math_expr->right = parser_parse_bitwise_xor_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_bitwise_logical_or_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_logical_and_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_OR: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = '|';
                math_expr->left = expr;
                math_expr->right = parser_parse_bitwise_logical_and_expression(parser);
                expr = ARENA_ALLOC(parser->arena, dk_expr);
                expr->type = DK_EXPR_MATH;
                expr->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return expr;
        }
    }
}

dk_expr* parser_parse_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_logical_or_expression(parser);
    dk_token tmp;
    parser_read_token(&parser->lexer, &tmp);
    switch(tmp.id) {
        case DK_TOKEN_ASSIGN: {
            dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
            math_expr->op = '=';
            math_expr->left = expr;
            math_expr->right = parser_parse_expression(parser);
            expr = ARENA_ALLOC(parser->arena, dk_expr);
            expr->type = DK_EXPR_MATH;
            expr->math_expr = math_expr;
            break;
        }
        case DK_TOKEN_SLOTASSIGN: {
            dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
            math_expr->op = '=';
            math_expr->left = expr;
            math_expr->right = parser_parse_expression(parser);
            expr = ARENA_ALLOC(parser->arena, dk_expr);
            expr->type = DK_EXPR_MATH;
            expr->math_expr = math_expr;
            break;
        }
        case DK_TOKEN_QUESTION: {
            dk_ternary_expr* ternary_expr = ARENA_ALLOC(parser->arena, dk_ternary_expr);
            ternary_expr->condition = expr;
            ternary_expr->then_branch = parser_parse_expression(parser);
            parser_expect_token(&parser->lexer, DK_TOKEN_COLON);
            ternary_expr->else_branch = parser_parse_expression(parser);
            expr = ARENA_ALLOC(parser->arena, dk_expr);
            expr->type = DK_EXPR_TERNARY;
            expr->ternary_expr = ternary_expr;

            break;
        }
        default:
            parser->lexer._pos = tmp.start;
            return expr;
    }
    return expr;
}

dk_statements* parser_parse_statements(dk_parser* parser) {
    dk_statements* statements = ARENA_ALLOC(parser->arena, dk_statements);
    while(1) {
        dk_statement* statement = parser_parse_statement(parser);
        if(!statement) {
            break;
        }
        statements->statements[statements->count++] = statement;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp);
        if(tmp.id == DK_TOKEN_END) {
            break;
        }
        parser->lexer._pos = tmp.start;
    }
    return statements;
}

dk_if* parser_parse_if(dk_parser* parser) {
    dk_if* if_stmt = ARENA_ALLOC(parser->arena, dk_if);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_IF); // consume 'if' keyword
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    if_stmt->condition = parser_parse_expression(parser);
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
    parser_read_token(&parser->lexer, &tmp); // consume '{'
    if(tmp.id != DK_TOKEN_LEFTCURLY) {
        parser->lexer._pos = tmp.start; // unconsume token
        dk_statements* true_branch = ARENA_ALLOC(parser->arena, dk_statements);
        true_branch->count = 1;
        true_branch->statements[0] = parser_parse_statement(parser);
        if_stmt->then_branch = true_branch;
    } else {
        if_stmt->then_branch = parser_parse_statements(parser);
        parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
    }
    if(parser_match(parser, DK_TOKEN_ELSE, -1)) {
        parser_expect_token(&parser->lexer, DK_TOKEN_ELSE); // consume 'else' keyword
        parser_read_token(&parser->lexer, &tmp); // consume '{'
        if(tmp.id != DK_TOKEN_LEFTCURLY) {
            parser->lexer._pos = tmp.start; // unconsume token
            parser_parse_statement(parser);
            dk_statements* false_branch = ARENA_ALLOC(parser->arena, dk_statements);
            false_branch->count = 1;
            false_branch->statements[0] = parser_parse_statement(parser);
            if_stmt->else_branch = false_branch;
        } else {
            if_stmt->else_branch = parser_parse_statements(parser);
            parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
        }
    }
    return if_stmt;
}

dk_func_def* parser_parse_function(dk_parser* parser) {
    dk_func_def* func = ARENA_ALLOC(parser->arena, dk_func_def);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_FUNCTION); // consume 'function' keyword
    func->name = parser_identifier(parser); // function name
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    while(parser_match(parser, DK_TOKEN_IDENTIFIER, -1)) {
        ng_string_t arg = parser_identifier(parser); // parameter name
        func->args[func->arg_count++] = arg;
        parser_read_token(&parser->lexer, &tmp); // consume ',' or ')'
        NG_ASSERT(tmp.id == DK_TOKEN_COMMA || tmp.id == DK_TOKEN_RIGHTPAREN);
        if(tmp.id == DK_TOKEN_RIGHTPAREN) {
            parser->lexer._pos = tmp.start; // unconsume ')'
            break;
        }
    }
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTCURLY); // consume '{'
    while(!parser_match(parser, DK_TOKEN_RIGHTCURLY, -1)) {
        func->body = parser_parse_statements(parser);
    }
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
    return func;
}

dk_local* parser_parse_local(dk_parser* parser) {
    dk_local* local = ARENA_ALLOC(parser->arena, dk_local);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_LOCAL); // consume 'local' keyword
    local->name = parser_identifier(parser); // variable name
    parser_expect_token(&parser->lexer, DK_TOKEN_ASSIGN); // consume '='
    local->value = parser_parse_expression(parser);
    return local;
}

dk_statement* parser_parse_statement(dk_parser* parser) {
    if(parser_match(parser, DK_TOKEN_IF, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_IF;
        statement->if_statement = parser_parse_if(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_FUNCTION, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_FUNC_DEF;
        statement->func = parser_parse_function(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_LOCAL, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_LOCAL;
        statement->local = parser_parse_local(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_RETURN, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_RETURN;
        dk_token token;
        lex_read_token(&parser->lexer, &token);
        return statement;
    }
    
    if(parser_match(parser, DK_TOKEN_RIGHTCURLY, -1)) {
        return 0; // end of block
    }
    dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
    statement->type = DK_STATEMENT_EXPR;
    statement->expr = parser_parse_expression(parser);
    return statement;
}

dk_statements* parser_parse(dk_parser* parser) {
    return parser_parse_statements(parser);
}
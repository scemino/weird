#define MAX_TABLE_VALUES 64
#define MAX_STATEMENTS 2048
#define MAX_FUNCTIONS 256
#define MAX_OPCODES 1024
#define MAX_LOCAL_VARIABLES 256

typedef struct dk_opcode {
    uint32_t op;
    uint32_t operand1;
    uint32_t operand2;
    uint32_t pc;
    ng_string_t comment;
} dk_opcode;

typedef struct dk_opcodes {
    dk_opcode opcodes[MAX_OPCODES];
    uint32_t count;
} dk_opcodes;

typedef struct dk_local_variable {
    ng_string_t name;
    uint32_t depth;
    uint32_t slot;
} dk_local_variable;

/// @brief Represents a constant expression, which can be a string, integer, hex integer, or null.
typedef enum dk_const_type {
    DK_CONST_STRING,
    DK_CONST_INT,
    DK_CONST_FLOAT,
    DK_CONST_NULL,
} dk_const_type;

/// @brief Represents a constant expression, which can be a string, integer, hex integer, or null.
typedef struct dk_const_expr {
    dk_const_type type;
    ng_string_t string;
    int32_t int_value;
    float float_value;
    int32_t user_data;
} dk_const_expr;

typedef struct dk_func_t dk_func_t;

typedef struct dk_func_t {
    ng_string_t filename;
    ng_string_t name;
    ng_string_t guid;
    dk_local_variable locals[MAX_LOCAL_VARIABLES];
    uint32_t local_count;
    dk_const_expr consts[MAX_LOCAL_VARIABLES];
    uint32_t const_count;
    uint32_t arg_count;
    dk_opcodes opcodes;
    dk_func_t* parent_func;
    uint8_t uses_upvars;
    struct {
        uint32_t data[MAX_PARAM_DEFAULTS];
        uint32_t count;
    } param_defaults;
} dk_func_t;

typedef struct dk_compiler {
    arena_t* arena;
    ng_string_t filename;
    dk_func_t* current_func;
    dk_func_t* functions[MAX_FUNCTIONS];
    uint32_t function_count;
    uint32_t label_index;
} dk_compiler;

static dk_compiler* cmp_current_compiler();
static dk_func_t* cmp_current_func();
static void cmp_set_current_func(dk_func_t* func);
static dk_local_variable* cmp_func_add_local(dk_func_t* func, ng_string_t var_name);

/// @brief Parser for the scripting language. Converts a stream of tokens into an AST.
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

/// @brief Represents a function call expression, which consists of a target (function name) and a list of arguments.
typedef struct dk_func_call_expr {
    dk_expr* target;
    dk_expr* args[10];
    uint32_t arg_count;
} dk_func_call_expr;

typedef enum dk_math_op {
    DK_MATH_ADD,
    DK_MATH_SUB,
    DK_MATH_UONECOMP,
    DK_MATH_MUL,
    DK_MATH_MULEQUALS,
    DK_MATH_MODEQUALS,
    DK_MATH_ANDEQUALS,
    DK_MATH_OREQUALS,
    DK_MATH_XOREQUALS,
    DK_MATH_DIV,
    DK_MATH_DIVEQUALS,
    DK_MATH_MOD,
    DK_MATH_NOT,
    DK_MATH_LAND,
    DK_MATH_AND,
    DK_MATH_LOR,
    DK_MATH_OR,
    DK_MATH_EQUALS,
    DK_MATH_NOT_EQUALS,
    DK_MATH_ASSIGN,
    DK_MATH_DOT,
    DK_MATH_LSHIFT,
    DK_MATH_RSHIFT,
    DK_MATH_LESS,
    DK_MATH_LESSEQUALS,
    DK_MATH_GREATER,
    DK_MATH_GREATEREQUALS,
    DK_MATH_XOR,
    DK_MATH_IN,
    DK_MATH_PLUSPLUS,
    DK_MATH_MINUSMINUS,
    DK_MATH_PLUSEQ,
    DK_MATH_MINUSEQ,
} dk_math_op;

/// @brief Represents a mathematical expression, which consists of an operator and two operands (left and right).
typedef struct dk_math_expr {
    dk_math_op op;
    dk_expr* left;
    dk_expr* right;
} dk_math_expr;

/// @brief Represents a ternary expression, which consists of a condition, a then branch, and an else branch.
typedef struct dk_ternary_expr {
    dk_expr* condition;
    dk_expr* then_branch;
    dk_expr* else_branch;
} dk_ternary_expr;

/// @brief Represents an array expression, which consists of a list of elements.
typedef struct dk_array_expr {
    dk_expr* elements[10];
    uint32_t element_count;
} dk_array_expr;

/// @brief Represents a table expression, which consists of a list of key-value pairs.
typedef struct dk_table_expr {
    ng_string_t keys[MAX_TABLE_VALUES];
    dk_expr* values[MAX_TABLE_VALUES];
    uint32_t element_count;
} dk_table_expr;

typedef struct dk_symbol_expr {
    ng_string_t name;
    uint8_t global;
    uint8_t local;
    uint32_t upvar_depth;
} dk_symbol_expr;

/// @brief Represents an expression, which can be a constant, function call, mathematical expression, ternary expression, symbol, array, or table.
typedef struct dk_expr {
    dk_expr_type type;
    union {
        dk_const_expr* const_expr;
        dk_func_call_expr* func_call;
        dk_math_expr* math_expr;
        dk_ternary_expr* ternary_expr;
        dk_symbol_expr* symbol;
        dk_array_expr* array;
        dk_table_expr* table;
    };
} dk_expr;

typedef struct dk_statements dk_statements;

/// @brief Represents a function definition, which consists of a name, arguments, and a body.

typedef struct dk_func_def_statement {
    ng_string_t name;
    ng_string_t guid;
    ng_string_t args[10];
    uint8_t arg_count;
    ng_string_t script_name;
    dk_statements* body;
    dk_func_t* func;
    dk_local_variable* locals[MAX_LOCAL_VARIABLES];
} dk_func_def_statement;

/// @brief Represents an if statement, which consists of a condition, a then branch, and an optional else branch.
typedef struct dk_if_statement {
    dk_expr* condition;
    dk_statements* then_branch;
    dk_statements* else_branch;
    ng_string_t else_label;
    ng_string_t end_label;
} dk_if_statement;

/// @brief Represents a local variable declaration, which consists of a name and an optional value.
typedef struct dk_local_statement {
    ng_string_t name;
    dk_expr* expr;
    dk_local_variable* local;
} dk_local_statement;

/// @brief Represents a return statement, which consists of an optional expression.
typedef struct dk_return_statement {
    dk_expr* expr;
} dk_return_statement;

/// @brief Represents a new slot statement, which consists of a variable (which can be a symbol or a table access) and an expression to assign to it.
typedef struct dk_newslot_statement {
    dk_expr* var;
    dk_expr* expr;
} dk_newslot_statement;

/// @brief Represents a for statement, which consists of a loop variable, a from expression, a to expression, a step expression, and a body.
typedef struct dk_for_statement {
    dk_expr* var;
    dk_expr* from;
    dk_expr* to;
    dk_expr* step;
    dk_statements* body;
    ng_string_t label_top;
    ng_string_t label_exit;
    ng_string_t label_next;
} dk_for_statement;

typedef struct dk_foreach_statement {
    // ng_string_t var_name;
    dk_expr* value_var;
    dk_expr* container_expr;
    dk_statements* body;
    dk_local_variable* index_var;
    dk_local_variable* container_var;
    ng_string_t label_top;
    ng_string_t label_exit;
} dk_foreach_statement;

/// @brief Represents a while statement, which consists of a condition and a body.
typedef struct dk_while_statement {
    dk_expr* condition;
    dk_statements* body;
    ng_string_t label_top;
    ng_string_t label_exit;
    ng_string_t label_next;
} dk_while_statement;

/// @brief Represents a do-while statement, which consists of a condition and a body.
typedef struct dk_do_statement {
    dk_expr* condition;
    dk_statements* body;
    ng_string_t label_top;
    ng_string_t label_exit;
    ng_string_t label_next;
} dk_do_statement;

/// @brief Represents a case statement, which consists of a case expression and a body.
typedef struct dk_switch_case {
    dk_expr* case_expr[10];
    uint32_t case_count;
    dk_statements* body;
    ng_string_t label_case;
} dk_switch_case;

/// @brief Represents a switch statement, which consists of an expression to switch on and a list of cases (each with a case expression and a body).
typedef struct dk_switch_statement {
    dk_expr* expr;
    dk_switch_case* cases[10];
    uint32_t case_count;
} dk_switch_statement;

/// @brief  Represents an assignment statement, which consists of a variable (which can be a symbol or a table access) and an expression to assign to it.
typedef struct dk_assign_statement {
    dk_expr* var;
    dk_expr* expr;
} dk_assign_statement;

/// @brief Represents a statement, which can be an expression statement, function definition, local variable declaration, return statement, if statement, or assignment statement.
typedef enum dk_statement_type {
    DK_STATEMENT_EXPR,
    DK_STATEMENT_FUNC_DEF,
    DK_STATEMENT_LOCAL,
    DK_STATEMENT_RETURN,
    DK_STATEMENT_IF,
    DK_STATEMENT_ASSIGNMENT,
    DK_STATEMENT_NEWSLOT,
    DK_STATEMENT_FOR,
    DK_STATEMENT_FOREACH,
    DK_STATEMENT_WHILE,
    DK_STATEMENT_DO,
    DK_STATEMENT_SWITCH,
    DK_STATEMENT_BREAK,
    DK_STATEMENT_CONTINUE,
} dk_statement_type;

// TODO: break, continue, dowhile, for, foreach, global, simple for, switch, while,

/// @brief Represents a statement, which can be an expression statement, function definition, local variable declaration, return statement, if statement, or assignment statement.
typedef struct dk_statement {
    dk_statement_type type;
    union {
        dk_expr* expr;
        dk_func_def_statement* def_func_statement;
        dk_if_statement* if_statement;
        dk_for_statement* for_statement;
        dk_foreach_statement* foreach_statement;
        dk_while_statement* while_statement;
        dk_do_statement* do_statement;
        dk_switch_statement* switch_statement;
        dk_local_statement* local_statement;
        dk_return_statement* return_statement;
        dk_assign_statement* assignment;
        dk_newslot_statement* newslot_statement;
    };
} dk_statement;

/// @brief Represents a list of statements, which can be used as the body of a function or an if statement.
typedef struct dk_statements {
    dk_statement* statements[MAX_STATEMENTS];
    uint32_t count;
} dk_statements;

/// @brief Represents the parser, which holds the lexer and the arena for memory allocation.
typedef struct dk_parser {
    arena_t* arena;
    dk_lexer lexer;
    dk_statements statements;
} dk_parser;

dk_expr* parser_parse_expression(dk_parser* parser);
dk_statement* parser_parse_statement(dk_parser* parser);
dk_statements* parser_parse_statements(dk_parser* parser);

/// @brief Creates a new parser instance.
/// @param arena The memory arena to use for allocations.
/// @param data The input data to parse.
/// @return A new parser instance.
dk_parser parser_create(arena_t* arena, ng_pack_data data) {
    dk_lexer lex = lex_create_lexer(data);
    return (dk_parser){ .lexer = lex, .arena = arena };
}

/// @brief Reads the next token from the lexer, skipping comments, whitespace, and newlines.
/// @param lex The lexer to read from.
/// @param token The token to populate with the read data.
/// @return True if a token was successfully read, false otherwise.
bool parser_read_token(dk_lexer* lex, dk_token* token) {
    bool res = lex_read_token(lex, token);
    while(res && (token->id == DK_TOKEN_COMMENT || token->id == DK_TOKEN_WHITESPACE || token->id == DK_TOKEN_NEWLINE)) {
        res = lex_read_token(lex, token);
    }
    return res;
}

/// @brief Expects the next token from the lexer to match the given token ID.
/// @param lex The lexer to read from.
/// @param token_id The expected token ID.
void parser_expect_token(dk_lexer* lex, dk_token_id token_id) {
    dk_token token;
    bool res = lex_read_token(lex, &token);
    while(res && (token.id == DK_TOKEN_COMMENT || token.id == DK_TOKEN_WHITESPACE || token.id == DK_TOKEN_NEWLINE)) {
        res = lex_read_token(lex, &token);
    }
    NG_ASSERT(res && token.id == token_id);
}

/// @brief Reads the next token ID from the lexer, skipping comments, whitespace, and newlines.
/// @param lex The lexer to read from.
/// @return The ID of the next token.
dk_token_id parser_read_token_id(dk_lexer* lex) {
    dk_token tmp = {0};
    parser_read_token(lex, &tmp);
    return tmp.id;
}

/// @brief Matches the next token(s) from the lexer against the given token IDs.
/// @param parser The parser to read from.
/// @param ... A list of expected token IDs, terminated by -1.
/// @return True if the next token(s) match the expected IDs, false otherwise.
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

/// @brief Parses an identifier from the input.
/// @param parser The parser to read from.
/// @return The parsed identifier as a string.
ng_string_t parser_identifier(dk_parser* parser) {
    dk_token tmp;
    parser_read_token(&parser->lexer, &tmp);
    NG_ASSERT(tmp.id == DK_TOKEN_IDENTIFIER);
    return (ng_string_t){ .data = parser->lexer._data.data + tmp.start, .size = tmp.end - tmp.start };
}

/// @brief Parses a function call expression from the input.
/// @param parser The parser to read from.
/// @return The parsed function call expression.
dk_func_call_expr* parser_parse_func_call(dk_parser* parser) {
    dk_func_call_expr* func_call = ARENA_ALLOC(parser->arena, dk_func_call_expr);
    dk_expr* target_expr = ARENA_ALLOC(parser->arena, dk_expr);
    target_expr->type = DK_EXPR_SYMBOL;
    target_expr->symbol = ARENA_ALLOC(parser->arena, dk_symbol_expr);
    target_expr->symbol->name = parser_identifier(parser);
    func_call->target = target_expr; // function name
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

/// @brief Parses an array expression from the input.
/// @param parser The parser to read from.
/// @return The parsed array expression.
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

/// @brief Parses a string literal from the input.
/// @param parser The parser to read from.
/// @return The parsed string literal.
ng_string_t parser_string(dk_parser* parser) {
    dk_token tmp;
    parser_read_token(&parser->lexer, &tmp);
    NG_ASSERT(tmp.id == DK_TOKEN_STRING);
    return (ng_string_t){ .data = parser->lexer._data.data + tmp.start, .size = tmp.end - tmp.start };
}

/// @brief Parses a table expression from the input.
/// @param parser The parser to read from.
/// @return The parsed table expression.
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

/// @brief Parses a factor expression from the input. A factor can be a constant, a function call, a symbol, an array, a table, or a parenthesized expression.
/// @param parser The parser to read from.
/// @return The parsed factor expression.
dk_expr* parser_parse_factor(dk_parser* parser) {
    dk_expr* expr = ARENA_ALLOC(parser->arena, dk_expr);
    if(parser_match(parser, DK_TOKEN_STRING, -1)) {
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume string token
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_STRING;
        expr->const_expr->string = (ng_string_t){ .data = parser->lexer._data.data + tmp.start + 1, .size = tmp.end - tmp.start - 2 };
    } else if(parser_match(parser, DK_TOKEN_NUMBER, -1)) {
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_INT;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume number token
        expr->const_expr->int_value = atoi((char*)parser->lexer._data.data + tmp.start);
    } else if(parser_match(parser, DK_TOKEN_FLOAT, -1)) {
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_FLOAT;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume number token
        expr->const_expr->float_value = atof((char*)parser->lexer._data.data + tmp.start);
    } else if(parser_match(parser, DK_TOKEN_HEX_NUMBER, -1)) {
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_INT;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume hex number token
        expr->const_expr->int_value = strtol((char*)parser->lexer._data.data + tmp.start, 0, 16);
    } else if(parser_match(parser, DK_TOKEN_NULL, -1)) {
        expr->type = DK_EXPR_CONST;
        expr->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        expr->const_expr->type = DK_CONST_NULL;
        dk_token tmp;
        parser_read_token(&parser->lexer, &tmp); // consume null token
    } else if(parser_match(parser, DK_TOKEN_IDENTIFIER, DK_TOKEN_LEFTPAREN, -1)) {
        expr->type = DK_EXPR_FUNC_CALL;
        expr->func_call = parser_parse_func_call(parser);
    } else if(parser_match(parser, DK_TOKEN_IDENTIFIER, -1)) {
        expr->type = DK_EXPR_SYMBOL;
        expr->symbol = ARENA_ALLOC(parser->arena, dk_symbol_expr);
        expr->symbol->name = parser_identifier(parser);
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
        math_expr->op = DK_MATH_NOT;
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

static dk_math_op parser_token_to_math_op(dk_token_id token_id) {
    switch(token_id) {
        case DK_TOKEN_ASSIGN: return DK_MATH_ASSIGN;
        case DK_TOKEN_PLUS: return DK_MATH_ADD;
        case DK_TOKEN_PLUSPLUS: return DK_MATH_PLUSPLUS;
        case DK_TOKEN_PLUSEQUALS: return DK_MATH_PLUSEQ;
        case DK_TOKEN_MINUS: return DK_MATH_SUB;
        case DK_TOKEN_MINUSMINUS: return DK_MATH_MINUSMINUS;
        case DK_TOKEN_MINUSEQUALS: return DK_MATH_MINUSEQ;
        case DK_TOKEN_MULTIPLY: return DK_MATH_MUL;
        case DK_TOKEN_MULEQUALS: return DK_MATH_MULEQUALS;
        case DK_TOKEN_DIVIDE: return DK_MATH_DIV;
        case DK_TOKEN_DIVEQUALS: return DK_MATH_DIVEQUALS;
        case DK_TOKEN_SHIFT_LEFT: return DK_MATH_LSHIFT;
        case DK_TOKEN_SHIFT_RIGHT: return DK_MATH_RSHIFT;
        case DK_TOKEN_LESS: return DK_MATH_LESS;
        case DK_TOKEN_LESSEQUALS: return DK_MATH_LESSEQUALS;
        case DK_TOKEN_GREATER: return DK_MATH_GREATER;
        case DK_TOKEN_GREATEREQUALS: return DK_MATH_GREATEREQUALS;
        case DK_TOKEN_EQUALS: return DK_MATH_EQUALS;
        case DK_TOKEN_NOT_EQUALS: return DK_MATH_NOT_EQUALS;
        case DK_TOKEN_AMPERSAND: return DK_MATH_AND;
        case DK_TOKEN_AND: return DK_MATH_LAND;
        case DK_TOKEN_PIPE: return DK_MATH_LOR;
        case DK_TOKEN_CARET: return DK_MATH_XOR;
        case DK_TOKEN_XOREQUALS: return DK_MATH_XOREQUALS;
        case DK_TOKEN_OR: return DK_MATH_OR;
        case DK_TOKEN_OREQUALS: return DK_MATH_OREQUALS;
        case DK_TOKEN_ANDEQUALS: return DK_MATH_ANDEQUALS;
        case DK_TOKEN_MODEQUALS: return DK_MATH_MODEQUALS;
        default:
            NG_ASSERT(0 && "Unsupported operator");
            return 0; // to silence compiler warning
    }
}

/// @brief Parses a postfix/prefixed expression chain.
/// @param parser The parser to read from.
/// @return The parsed expression, including field access and index access.
dk_expr* parser_parse_prefixed_expr(dk_parser* parser) {
    dk_expr* exp = parser_parse_factor(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_DOT: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = DK_MATH_DOT;
                math_expr->left = exp;
                math_expr->right = parser_parse_expression(parser);
                exp = ARENA_ALLOC(parser->arena, dk_expr);
                exp->type = DK_EXPR_MATH;
                exp->math_expr = math_expr;
                break;
            }
            case DK_TOKEN_LEFTBRACKET: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = DK_MATH_DOT;
                math_expr->left = exp;
                math_expr->right = parser_parse_factor(parser);
                exp = ARENA_ALLOC(parser->arena, dk_expr);
                exp->type = DK_EXPR_MATH;
                exp->math_expr = math_expr;
                parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTBRACKET); // consume ']'
                break;
            }
            case DK_TOKEN_PLUSPLUS:
            case DK_TOKEN_MINUSMINUS: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = parser_token_to_math_op(tmp.id);
                math_expr->left = exp;
                math_expr->right = 0;
                exp = ARENA_ALLOC(parser->arena, dk_expr);
                exp->type = DK_EXPR_MATH;
                exp->math_expr = math_expr;
                break;
            }
            default:
                parser->lexer._pos = tmp.start;
                return exp;
        }
    }
}

/// @brief Parses multiplicative expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for '*' and '/' operators.
dk_expr* parser_parse_mult_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_prefixed_expr(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_MULTIPLY:
            case DK_TOKEN_DIVIDE: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_MULTIPLY ? DK_MATH_MUL : DK_MATH_DIV;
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

/// @brief Parses additive expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for '+' and '-' operators.
dk_expr* parser_parse_plus_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_mult_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_PLUS:
            case DK_TOKEN_MINUS: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_PLUS ? DK_MATH_ADD : DK_MATH_SUB;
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

/// @brief Parses shift expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for shift operators.
dk_expr* parser_parse_shift_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_plus_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_SHIFT_LEFT:
            case DK_TOKEN_SHIFT_RIGHT: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_SHIFT_LEFT ? DK_MATH_LSHIFT : DK_MATH_RSHIFT;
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

/// @brief Parses comparison expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for relational operators.
dk_expr* parser_parse_comp_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_shift_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_LESS:
            case DK_TOKEN_LESSEQUALS:
            case DK_TOKEN_GREATER:
            case DK_TOKEN_IN:
            case DK_TOKEN_GREATEREQUALS: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                switch (tmp.id) {
                    case DK_TOKEN_LESS: math_expr->op = DK_MATH_LESS; break;
                    case DK_TOKEN_LESSEQUALS: math_expr->op = DK_MATH_LESSEQUALS; break;
                    case DK_TOKEN_GREATER: math_expr->op = DK_MATH_GREATER; break;
                    case DK_TOKEN_GREATEREQUALS: math_expr->op = DK_MATH_GREATEREQUALS; break;
                    case DK_TOKEN_IN: math_expr->op = DK_MATH_IN; break;
                    default: NG_ASSERT(0 && "Unsupported comparison operator"); break;
                }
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

/// @brief Parses equality expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for '==' and '!=' operators.
dk_expr* parser_parse_eq_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_comp_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_EQUALS:
            case DK_TOKEN_NOT_EQUALS: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = tmp.id == DK_TOKEN_EQUALS ? DK_MATH_EQUALS : DK_MATH_NOT_EQUALS;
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

/// @brief Parses bitwise AND expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for '&' operators.
dk_expr* parser_parse_bitwise_and_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_eq_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_AMPERSAND: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = DK_MATH_AND;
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

/// @brief Parses bitwise XOR expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for '^' operators.
dk_expr* parser_parse_bitwise_xor_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_and_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_CARET: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = DK_MATH_XOR;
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

/// @brief Parses bitwise OR expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for bitwise OR operators.
dk_expr* parser_parse_bitwise_or_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_xor_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_PIPE: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = DK_MATH_OR;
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

/// @brief Parses logical AND expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for logical AND operators.
dk_expr* parser_parse_bitwise_logical_and_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_or_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_AND: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = DK_MATH_LAND;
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

/// @brief Parses logical OR expressions.
/// @param parser The parser to read from.
/// @return The parsed expression tree for logical OR operators.
dk_expr* parser_parse_bitwise_logical_or_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_logical_and_expression(parser);
    dk_token tmp;
    while(1) {
        parser_read_token(&parser->lexer, &tmp);
        switch(tmp.id) {
            case DK_TOKEN_OR: {
                dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
                math_expr->op = DK_MATH_LOR;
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

/// @brief Parses a full expression, including assignment and ternary operators.
/// @param parser The parser to read from.
/// @return The parsed expression tree.
dk_expr* parser_parse_expression(dk_parser* parser) {
    dk_expr* expr = parser_parse_bitwise_logical_or_expression(parser);
    dk_token tmp;
    parser_read_token(&parser->lexer, &tmp);
    switch(tmp.id) {
        case DK_TOKEN_PLUSEQUALS: 
        case DK_TOKEN_MINUSEQUALS:
        case DK_TOKEN_MULEQUALS:
        case DK_TOKEN_DIVEQUALS:
        case DK_TOKEN_MODEQUALS:
        case DK_TOKEN_XOREQUALS:
        case DK_TOKEN_ANDEQUALS:
        case DK_TOKEN_OREQUALS:
        case DK_TOKEN_ASSIGN: {
            dk_math_expr* math_expr = ARENA_ALLOC(parser->arena, dk_math_expr);
            math_expr->op = parser_token_to_math_op(tmp.id);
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

/// @brief Parses a sequence of statements until the end of the block or input.
/// @param parser The parser to read from.
/// @return The parsed statement list.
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

/// @brief Parses an if statement, including optional else branches.
/// @param parser The parser to read from.
/// @return The parsed if statement node.
dk_if_statement* parser_parse_if(dk_parser* parser) {
    dk_if_statement* if_stmt = ARENA_ALLOC(parser->arena, dk_if_statement);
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
    dk_compiler* compiler = cmp_current_compiler();
    compiler->label_index++;
    if_stmt->else_label = str_format(compiler->arena, "$else%06d:", compiler->label_index);
    compiler->label_index++;
    if_stmt->end_label = str_format(compiler->arena, "$end%06d:", compiler->label_index);
    return if_stmt;
}

// dk_for_statement* parser_parse_for_range(dk_parser* parser) {
//     // parse for(local i in 0..10) { ... }
//     dk_for_statement* for_stmt = ARENA_ALLOC(parser->arena, dk_for_statement);
//     dk_token tmp;
//     parser_expect_token(&parser->lexer, DK_TOKEN_FOR); // consume 'for' keyword
//     parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
//     parser_expect_token(&parser->lexer, DK_TOKEN_LOCAL); // consume 'local' keyword
//     dk_expr* exp = parser_parse_expression(parser);
//     NG_ASSERT(exp->type == DK_EXPR_MATH && exp->math_expr->op == DK_MATH_IN);
//     for_stmt->var = exp->math_expr->left;
//     dk_expr* range_expr = exp->math_expr->right;
//     for_stmt->from = range_expr->math_expr->left;
//     for_stmt->to = range_expr->math_expr->right;
//     for_stmt->step = ARENA_ALLOC(parser->arena, dk_expr);
//     for_stmt->step->type = DK_EXPR_CONST;
//     for_stmt->step->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
//     for_stmt->step->const_expr->type = DK_CONST_INT;
//     for_stmt->step->const_expr->int_value = 1; // default step is 1
//     parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
//     parser_read_token(&parser->lexer, &tmp); // consume '{'
//     if(tmp.id != DK_TOKEN_LEFTCURLY) {
//         parser->lexer._pos = tmp.start; // unconsume token
//         dk_statements* body = ARENA_ALLOC(parser->arena, dk_statements);
//         body->count = 1;
//         body->statements[0] = parser_parse_statement(parser);
//         for_stmt->body = body;
//     } else {
//         for_stmt->body = parser_parse_statements(parser);
//         parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
//     }
//     dk_compiler* compiler = cmp_current_compiler();
//     compiler->label_index++;
//     for_stmt->label_top = str_format(compiler->arena, "$for_top%06d:", compiler->label_index);
//     compiler->label_index++;
//     for_stmt->label_exit = str_format(compiler->arena, "$for_exit%06d:", compiler->label_index);
//     compiler->label_index++;
//     for_stmt->label_next = str_format(compiler->arena, "$for_next%06d:", compiler->label_index);
//     return for_stmt;
// }

dk_for_statement* parser_parse_for(dk_parser* parser) {
    dk_for_statement* for_stmt = ARENA_ALLOC(parser->arena, dk_for_statement);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_FOR); // consume 'for' keyword
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    for_stmt->var = parser_parse_expression(parser);
    parser_expect_token(&parser->lexer, DK_TOKEN_ASSIGN); // consume '='
    for_stmt->from = parser_parse_expression(parser);
    parser_expect_token(&parser->lexer, DK_TOKEN_SEMICOLON); // consume ';'
    for_stmt->to = parser_parse_expression(parser);
    if(parser_match(parser, DK_TOKEN_SEMICOLON, -1)) {
        parser_expect_token(&parser->lexer, DK_TOKEN_SEMICOLON); // consume ';'
        for_stmt->step = parser_parse_expression(parser); // step expression
    } else {
        for_stmt->step = ARENA_ALLOC(parser->arena, dk_expr);
        for_stmt->step->type = DK_EXPR_CONST;
        for_stmt->step->const_expr = ARENA_ALLOC(parser->arena, dk_const_expr);
        for_stmt->step->const_expr->type = DK_CONST_INT;
        for_stmt->step->const_expr->int_value = 1; // default step is 1
    }
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
    parser_read_token(&parser->lexer, &tmp); // consume '{'
    if(tmp.id != DK_TOKEN_LEFTCURLY) {
        parser->lexer._pos = tmp.start; // unconsume token
        dk_statements* body = ARENA_ALLOC(parser->arena, dk_statements);
        body->count = 1;
        body->statements[0] = parser_parse_statement(parser);
        for_stmt->body = body;
    } else {
        for_stmt->body = parser_parse_statements(parser);
        parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
    }
    dk_compiler* compiler = cmp_current_compiler();
    compiler->label_index++;
    for_stmt->label_top = str_format(compiler->arena, "$for_top%06d:", compiler->label_index);
    compiler->label_index++;
    for_stmt->label_exit = str_format(compiler->arena, "$for_exit%06d:", compiler->label_index);
    compiler->label_index++;
    for_stmt->label_next = str_format(compiler->arena, "$for_next%06d:", compiler->label_index);
    return for_stmt;
}

dk_foreach_statement* parser_parse_foreach(dk_parser* parser) {
    dk_foreach_statement* foreach_stmt = ARENA_ALLOC(parser->arena, dk_foreach_statement);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_FOREACH); // consume 'foreach' keyword
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    parser_expect_token(&parser->lexer, DK_TOKEN_LOCAL); // consume 'local' keyword
    dk_expr* exp = parser_parse_expression(parser);
    NG_ASSERT(exp->type == DK_EXPR_MATH && exp->math_expr->op == DK_MATH_IN);
    foreach_stmt->value_var = exp->math_expr->left;
    foreach_stmt->container_expr = exp->math_expr->right;
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
    parser_read_token(&parser->lexer, &tmp); // consume '{'
    if(tmp.id != DK_TOKEN_LEFTCURLY) {
        parser->lexer._pos = tmp.start; // unconsume token
        dk_statements* body = ARENA_ALLOC(parser->arena, dk_statements);
        body->count = 1;
        body->statements[0] = parser_parse_statement(parser);
        foreach_stmt->body = body;
    } else {
        foreach_stmt->body = parser_parse_statements(parser);
        parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
    }
    dk_compiler* compiler = cmp_current_compiler();
    compiler->label_index++;
    foreach_stmt->label_top = str_format(compiler->arena, "$foreach_top%06d:", compiler->label_index);
    compiler->label_index++;
    foreach_stmt->label_exit = str_format(compiler->arena, "$foreach_exit%06d:", compiler->label_index);
    return foreach_stmt;
}

dk_while_statement* parser_parse_while(dk_parser* parser) {
    dk_while_statement* while_stmt = ARENA_ALLOC(parser->arena, dk_while_statement);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_WHILE); // consume 'while' keyword
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    while_stmt->condition = parser_parse_expression(parser);
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
    parser_read_token(&parser->lexer, &tmp); // consume '{'
    if(tmp.id != DK_TOKEN_LEFTCURLY) {
        parser->lexer._pos = tmp.start; // unconsume token
        dk_statements* body = ARENA_ALLOC(parser->arena, dk_statements);
        body->count = 1;
        body->statements[0] = parser_parse_statement(parser);
        while_stmt->body = body;
    } else {
        while_stmt->body = parser_parse_statements(parser);
        parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
    }
    dk_compiler* compiler = cmp_current_compiler();
    compiler->label_index++;
    while_stmt->label_top = str_format(compiler->arena, "$while_top%06d:", compiler->label_index);
    compiler->label_index++;
    while_stmt->label_exit = str_format(compiler->arena, "$while_exit%06d:", compiler->label_index);
    return while_stmt;
}

dk_do_statement* parser_parse_do(dk_parser* parser) {
    dk_do_statement* do_stmt = ARENA_ALLOC(parser->arena, dk_do_statement);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_DO); // consume 'do' keyword
    parser_read_token(&parser->lexer, &tmp); // consume '{'
    if(tmp.id != DK_TOKEN_LEFTCURLY) {
        parser->lexer._pos = tmp.start; // unconsume token
        dk_statements* body = ARENA_ALLOC(parser->arena, dk_statements);
        body->count = 1;
        body->statements[0] = parser_parse_statement(parser);
        do_stmt->body = body;
    } else {
        do_stmt->body = parser_parse_statements(parser);
        parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
    }
    dk_compiler* compiler = cmp_current_compiler();
    compiler->label_index++;
    do_stmt->label_top = str_format(compiler->arena, "$dowhile_top%06d:", compiler->label_index);
    compiler->label_index++;
    do_stmt->label_exit = str_format(compiler->arena, "$dowhile_exit%06d:", compiler->label_index);
    compiler->label_index++;
    do_stmt->label_next = str_format(compiler->arena, "$dowhile_next%06d:", compiler->label_index);
    return do_stmt;
}

dk_switch_statement* parser_parse_switch(dk_parser* parser) {
    dk_switch_statement* switch_stmt = ARENA_ALLOC(parser->arena, dk_switch_statement);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_SWITCH); // consume 'switch' keyword
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    switch_stmt->expr = parser_parse_expression(parser);
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTCURLY); // consume '{'
    while(!parser_match(parser, DK_TOKEN_RIGHTCURLY, -1)) {
        dk_token case_token;
        parser_read_token(&parser->lexer, &case_token);
        NG_ASSERT(0 && "not implemented");
    }
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'
    return switch_stmt;
}

static ng_string_t randomidentifier() {
    static const char* alphaCharacters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    uint8_t* buffer= ARENA_ALLOC_ARRAY(cmp_current_compiler()->arena, uint8_t, 16);
    for(int i = 0; i < 16; i++) {
        buffer[i] = (uint8_t)alphaCharacters[rand() % 26];
    }
    return (ng_string_t){.data = buffer, .size = 16};
}

/// @brief Parses a function definition.
/// @param parser The parser to read from.
/// @return The parsed function definition node.
dk_func_def_statement* parser_parse_function(dk_parser* parser) {
    dk_func_def_statement* def_func = ARENA_ALLOC(parser->arena, dk_func_def_statement);
    def_func->guid = randomidentifier();
    def_func->script_name = cmp_current_compiler()->filename;
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_FUNCTION); // consume 'function' keyword
    def_func->name = parser_identifier(parser); // function name
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTPAREN); // consume '('
    while(parser_match(parser, DK_TOKEN_IDENTIFIER, -1)) {
        ng_string_t arg = parser_identifier(parser); // parameter name
        def_func->args[def_func->arg_count++] = arg;
        parser_read_token(&parser->lexer, &tmp); // consume ',' or ')'
        NG_ASSERT(tmp.id == DK_TOKEN_COMMA || tmp.id == DK_TOKEN_RIGHTPAREN);
        if(tmp.id == DK_TOKEN_RIGHTPAREN) {
            parser->lexer._pos = tmp.start; // unconsume ')'
            break;
        }
    }
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTPAREN); // consume ')'
    parser_expect_token(&parser->lexer, DK_TOKEN_LEFTCURLY); // consume '{'
    dk_func_t* parent_func = cmp_current_func();
    dk_func_t* func = ARENA_ALLOC(cmp_current_compiler()->arena, dk_func_t);
    func->filename = def_func->script_name;
    func->name = def_func->name;
    func->guid = def_func->guid;
    func->arg_count = def_func->arg_count;
    func->parent_func = parent_func;
    def_func->func = func;

    cmp_func_add_local(func, NG_STRING("this"));
    for (uint32_t i = 0; i < func->arg_count; i++) {
        cmp_func_add_local(func, def_func->args[i]);
    }

    cmp_set_current_func(func);
    do {
        def_func->body = parser_parse_statements(parser);
    } while(!parser_match(parser, DK_TOKEN_RIGHTCURLY, -1));
    parser_expect_token(&parser->lexer, DK_TOKEN_RIGHTCURLY); // consume '}'

    cmp_set_current_func(parent_func);
    return def_func;
}

/// @brief Parses a local variable declaration.
/// @param parser The parser to read from.
/// @return The parsed local declaration node.
dk_local_statement* parser_parse_local(dk_parser* parser) {
    dk_local_statement* local = ARENA_ALLOC(parser->arena, dk_local_statement);
    dk_token tmp;
    parser_expect_token(&parser->lexer, DK_TOKEN_LOCAL); // consume 'local' keyword
    local->name = parser_identifier(parser); // variable name
    parser_expect_token(&parser->lexer, DK_TOKEN_ASSIGN); // consume '='
    local->expr = parser_parse_expression(parser);
    local->local = cmp_func_add_local(cmp_current_func(), local->name);
    return local;
}

/// @brief Parses a new slot declaration, which assigns a value to a slot on an object.
/// @param parser The parser to read from.
/// @return The parsed new slot statement node.
dk_newslot_statement* parser_parse_newslot(dk_parser* parser) {
    dk_newslot_statement* newslot = ARENA_ALLOC(parser->arena, dk_newslot_statement);
    dk_token tmp;
    newslot->var = parser_parse_expression(parser); // slot name
    parser_expect_token(&parser->lexer, DK_TOKEN_SLOTASSIGN); // consume '<-' operator
    newslot->expr = parser_parse_expression(parser);
    return newslot;
}

/// @brief Parses a single statement.
/// @param parser The parser to read from.
/// @return The parsed statement, or null when the end of a block is reached.
dk_statement* parser_parse_statement(dk_parser* parser) {
    if(parser_match(parser, DK_TOKEN_IF, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_IF;
        statement->if_statement = parser_parse_if(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_FOR, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_FOR;
        statement->for_statement = parser_parse_for(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_FOREACH, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_FOREACH;
        statement->foreach_statement = parser_parse_foreach(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_WHILE, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_WHILE;
        statement->while_statement = parser_parse_while(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_DO, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_DO;
        statement->do_statement = parser_parse_do(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_SWITCH, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_SWITCH;
        statement->switch_statement = parser_parse_switch(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_BREAK, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_BREAK;
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_CONTINUE, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_CONTINUE;
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_FUNCTION, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_FUNC_DEF;
        statement->def_func_statement = parser_parse_function(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_LOCAL, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_LOCAL;
        statement->local_statement = parser_parse_local(parser);
        cmp_current_func()->locals[cmp_current_func()->local_count++].name = statement->local_statement->name;
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_IDENTIFIER, DK_TOKEN_SLOTASSIGN, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->type = DK_STATEMENT_NEWSLOT;
        statement->newslot_statement = parser_parse_newslot(parser);
        return statement;
    }
    if(parser_match(parser, DK_TOKEN_RETURN, -1)) {
        dk_statement* statement = ARENA_ALLOC(parser->arena, dk_statement);
        statement->return_statement = ARENA_ALLOC(parser->arena, dk_return_statement);
        statement->type = DK_STATEMENT_RETURN;
        // TODO:
        //statement->expr = parser_parse_expression(parser);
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

/// @brief Parses the full input into a statement list.
/// @param parser The parser to read from.
/// @return The root statement list for the parsed input.
dk_statements* parser_parse(dk_parser* parser) {
    return parser_parse_statements(parser);
}
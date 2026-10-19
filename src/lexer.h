typedef enum dk_token_id {
	DK_TOKEN_AT,
	DK_TOKEN_END,
	DK_TOKEN_NEWLINE,
    DK_TOKEN_COMMA,
    DK_TOKEN_COLON,
    DK_TOKEN_COLONCOLON,
    DK_TOKEN_SEMICOLON,
    DK_TOKEN_DOT,
    DK_TOKEN_DOTDOT,
    DK_TOKEN_QUESTION,
    DK_TOKEN_QUESTIONDOT,
	DK_TOKEN_IDENTIFIER,
	DK_TOKEN_FUNCTION,
	DK_TOKEN_LOCAL,
    DK_TOKEN_IN,
    DK_TOKEN_IF,
    DK_TOKEN_ELSE,
    DK_TOKEN_SWITCH,
    DK_TOKEN_DO,
    DK_TOKEN_WHILE,
    DK_TOKEN_UNTIL,
    DK_TOKEN_FOR,
    DK_TOKEN_FOREACH,
    DK_TOKEN_CASE,
    DK_TOKEN_BREAK,
    DK_TOKEN_CONTINUE,
    DK_TOKEN_DEFAULT,
    DK_TOKEN_RETURN,
    DK_TOKEN_AMPERSAND,
    DK_TOKEN_PIPE,
    DK_TOKEN_OR,
    DK_TOKEN_AND,
    DK_TOKEN_LEFTPAREN,
    DK_TOKEN_RIGHTPAREN,
    DK_TOKEN_LEFTBRACKET,
    DK_TOKEN_RIGHTBRACKET,
    DK_TOKEN_LEFTCURLY,
    DK_TOKEN_RIGHTCURLY,
    DK_TOKEN_EQUALS,
    DK_TOKEN_ASSIGN,
    DK_TOKEN_CHAR,
    DK_TOKEN_STRING,
    DK_TOKEN_WHITESPACE,
    DK_TOKEN_MINUS,
    DK_TOKEN_MINUSMINUS,
    DK_TOKEN_MINUSEQUALS,
    DK_TOKEN_PLUS,
    DK_TOKEN_PLUSPLUS,
    DK_TOKEN_PLUSEQUALS,
    DK_TOKEN_LESS,
    DK_TOKEN_LESSEQUALS,
    DK_TOKEN_GREATER,
    DK_TOKEN_GREATEREQUALS,
    DK_TOKEN_SHIFT_LEFT,
    DK_TOKEN_SHIFT_RIGHT,
    DK_TOKEN_SLOTASSIGN,
    DK_TOKEN_NUMBER,
    DK_TOKEN_FLOAT,
    DK_TOKEN_HEX_NUMBER,
    DK_TOKEN_NULL,
    DK_TOKEN_DIVEQUALS,
    DK_TOKEN_COMMENT,
    DK_TOKEN_DIVIDE,
    DK_TOKEN_MODULO,
    DK_TOKEN_MULTIPLY,
    DK_TOKEN_MULEQUALS,
    DK_TOKEN_MODEQUALS,
    DK_TOKEN_NOT,
    DK_TOKEN_NOT_EQUALS,
    DK_TOKEN_XOREQUALS,
    DK_TOKEN_OREQUALS,
    DK_TOKEN_ANDEQUALS,
    DK_TOKEN_CARET,
    DK_TOKEN_DELETE,
    DK_TOKEN_IMPORT,
} dk_token_id;

typedef struct dk_token {
    dk_token_id id;
    uint32_t start;
    uint32_t end;
} dk_token;

typedef struct dk_lexer {
    ng_pack_data _data;
    uint32_t _pos;
    uint32_t current_line;
    uint32_t last_token_line;
} dk_lexer;

typedef struct dk_lexer_state {
    uint32_t pos;
    uint32_t current_line;
    uint32_t last_token_line;
} dk_lexer_state;

int lex_read_char(dk_lexer* lex);
dk_token_id lex_read_token_id(dk_lexer* lex);
dk_token_id lex_read_string(dk_lexer* lex, char quote);
dk_token_id lex_read_white_space(dk_lexer* lex);
dk_token_id lex_read_number(dk_lexer* lex);
dk_token_id lex_read_identifier(dk_lexer* lex);
dk_lexer lex_create_lexer(ng_pack_data data);

dk_lexer lex_create_lexer(ng_pack_data data) {
    dk_lexer lex={0};
    lex._data = data;
    lex.current_line = 1;
    return lex;
}

dk_lexer_state lex_save_state(dk_lexer* lex) {
    dk_lexer_state state;
    state.pos = lex->_pos;
    state.current_line = lex->current_line;
    state.last_token_line = lex->last_token_line;
    return state;
}

void lex_restore_state(dk_lexer* lex, dk_lexer_state state) {
    lex->_pos = state.pos;
    lex->current_line = state.current_line;
    lex->last_token_line = state.last_token_line;
}

bool lex_read_token(dk_lexer* lex, dk_token* token) {
    lex->last_token_line = lex->current_line;
    token->start = lex->_pos;
    dk_token_id id = lex_read_token_id(lex);
    token->id = id;
    token->end = lex->_pos;
    if(id == DK_TOKEN_IDENTIFIER) {
        ng_string_t str = { .data = lex->_data.data + token->start, .size = token->end - token->start };
        static const char* keywords[] = {"function", "if", "else", "null", "local","return", "for", "script", "in", "foreach", "do", "while", "until", "break", "continue", "case", "default", "delete", "import"};
        static const dk_token_id keyword_ids[] = {DK_TOKEN_FUNCTION, DK_TOKEN_IF, DK_TOKEN_ELSE, DK_TOKEN_NULL, DK_TOKEN_LOCAL, DK_TOKEN_RETURN, DK_TOKEN_FOR, DK_TOKEN_FUNCTION, DK_TOKEN_IN, DK_TOKEN_FOREACH, DK_TOKEN_DO, DK_TOKEN_WHILE, DK_TOKEN_UNTIL, DK_TOKEN_BREAK, DK_TOKEN_CONTINUE, DK_TOKEN_CASE, DK_TOKEN_DEFAULT, DK_TOKEN_DELETE, DK_TOKEN_IMPORT};
        for(int i = 0; i < NG_ARRAY_SIZE(keywords); i++) {
            if(str_cequals(str, keywords[i])) {
                token->id = keyword_ids[i];
                break;
            }
        }
    }
    return id != DK_TOKEN_END;
}

dk_token_id lex_read_string(dk_lexer* lex, char quote) {
    int c;
    uint8_t escape = 0;
    do {
        c = lex_read_char(lex);
        if(c == '\\' && !escape) {
            escape = 1;
            continue;
        }
    } while(c != quote && c != -1);
    return DK_TOKEN_STRING;
}

dk_token_id lex_read_white_space(dk_lexer* lex) {
    int c;
    do {
        c = lex_read_char(lex);
    } while((c == '\t' || c == '\r' || c == ' ') && c != -1);
    if (c == -1) {
        return DK_TOKEN_END;
    }
    lex->_pos--;
    return DK_TOKEN_WHITESPACE;
}

int lex_read_char(dk_lexer* lex) {
    if (lex->_pos >= lex->_data.size) {
        return -1;
    }
    return lex->_data.data[lex->_pos++];
}

int lex_peek_char(dk_lexer* lex) {
    if (lex->_pos >= lex->_data.size) {
        return -1;
    }
    return lex->_data.data[lex->_pos];
}

bool isAlpha(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool isDigit(int c) {
    return (c >= '0' && c <= '9');
}

dk_token_id lex_read_number(dk_lexer* lex) {
    int c;
    uint8_t num_dots = 0;
    do {
        c = lex_read_char(lex);
        if(c == '.') {
            if(lex->_data.data[lex->_pos-2]=='.') {
                num_dots = 0;
                lex->_pos -= 1;
                break;
            }
            num_dots++;
        } else if(c == 'e' || c == 'E') {
             num_dots++;
             if(lex_peek_char(lex) == '+' || lex_peek_char(lex) == '-') {
                lex_read_char(lex);
             }
        }
    } while((isDigit(c) || c == '.') && c != -1);
    if(c != -1) lex->_pos--;
    return num_dots == 1 ? DK_TOKEN_FLOAT : DK_TOKEN_NUMBER;
}

dk_token_id lex_read_hex_number(dk_lexer* lex) {
    int c;
    uint8_t pos = lex->_pos;
    do {
        c = lex_read_char(lex);
    } while((isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) && c != -1);
    if(lex->_pos == pos) return DK_TOKEN_END;
    if(c != -1) lex->_pos--;
    return DK_TOKEN_HEX_NUMBER;
}

dk_token_id lex_read_identifier(dk_lexer* lex) {
    int c;
    uint8_t pos = lex->_pos;
    do {
        c = lex_read_char(lex);
    } while((isAlpha(c) || isDigit(c) || c == '_') && c != -1);
    if(lex->_pos == pos) return DK_TOKEN_END;
    if(c != -1) lex->_pos--;
    return DK_TOKEN_IDENTIFIER;
}

dk_token_id lex_read_token_id(dk_lexer* lex) {
    int c = lex_read_char(lex);
    if (c == -1) {
        return DK_TOKEN_END;
    }

    switch (c) {
    case '\r':
    case '\t':
    case ' ':
        return lex_read_white_space(lex);
    case '\n':
        lex->current_line++;
        return DK_TOKEN_NEWLINE;
    case ',':
        return DK_TOKEN_COMMA;
    case ';':
        return DK_TOKEN_SEMICOLON;
    case ':':
        if(lex_peek_char(lex) == ':') {
            lex_read_char(lex);
            return DK_TOKEN_COLONCOLON;
        }
        return DK_TOKEN_COLON;
    case '.':
        if(lex_peek_char(lex) == '.') {
            lex_read_char(lex);
            return DK_TOKEN_DOTDOT;
        }
        return DK_TOKEN_DOT;
    case '?':
        if(lex_peek_char(lex) == '.') {
            lex_read_char(lex);
            return DK_TOKEN_QUESTIONDOT;
        }
        return DK_TOKEN_QUESTION;
    case '|':
        if(lex_peek_char(lex) == '|') {
            lex_read_char(lex);
            return DK_TOKEN_OR;
        }
        if(lex_peek_char(lex) == '=') {
             lex_read_char(lex);
             return DK_TOKEN_OREQUALS;
        }
        return DK_TOKEN_PIPE;
    case '&':
        if(lex_peek_char(lex) == '&') {
            lex_read_char(lex);
            return DK_TOKEN_AND;
        }
        if(lex_peek_char(lex) == '=') {
             lex_read_char(lex);
             return DK_TOKEN_ANDEQUALS;
        }
        return DK_TOKEN_AMPERSAND;
    case '(':
        return DK_TOKEN_LEFTPAREN;
    case ')':
        return DK_TOKEN_RIGHTPAREN;
    case '[':
        return DK_TOKEN_LEFTBRACKET;
    case ']':
        return DK_TOKEN_RIGHTBRACKET;
    case '{':
        return DK_TOKEN_LEFTCURLY;
    case '}':
        return DK_TOKEN_RIGHTCURLY;
    case '=':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_EQUALS;
        }
        return DK_TOKEN_ASSIGN;
    case '\"':
        return lex_read_string(lex, '\"');
    case '\'':
        lex_read_char(lex);
        if(lex_peek_char(lex) == '\'') {
            lex_read_char(lex);
        }
        return DK_TOKEN_CHAR;
    case '<':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_LESSEQUALS;
        }
        if(lex_peek_char(lex) == '-') {
            lex_read_char(lex);
            return DK_TOKEN_SLOTASSIGN;
        }
        if(lex_peek_char(lex) == '<') {
            lex_read_char(lex);
            return DK_TOKEN_SHIFT_LEFT;
        }
        return DK_TOKEN_LESS;
    case '-':
        if(isDigit(lex_peek_char(lex))) {
            return lex_read_number(lex);
        }
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_MINUSEQUALS;
        }
        if(lex_peek_char(lex) == '-') {
            lex_read_char(lex);
            return DK_TOKEN_MINUSMINUS;
        }
        return DK_TOKEN_MINUS;
    case '+':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_PLUSEQUALS;
        }
        if(lex_peek_char(lex) == '+') {
            lex_read_char(lex);
            return DK_TOKEN_PLUSPLUS;
        }
        return DK_TOKEN_PLUS;
    case '>':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_GREATEREQUALS;
        }
        if(lex_peek_char(lex) == '>') {
            lex_read_char(lex);
            return DK_TOKEN_SHIFT_RIGHT;
        }
        return DK_TOKEN_GREATER;
    case '/':
        if(lex_peek_char(lex) == '/') {
             while(lex_peek_char(lex) != '\n' && lex_peek_char(lex) != -1) {
                lex_read_char(lex);
            }
            if(lex_peek_char(lex) == '\n') {
                lex->current_line++;
                lex_read_char(lex);
            }
            return DK_TOKEN_COMMENT;
        }
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_DIVEQUALS;
        }
        return DK_TOKEN_DIVIDE;
    case '*':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_MULEQUALS;
        }
        return DK_TOKEN_MULTIPLY;
    case '%':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_MODEQUALS;
        }
        return DK_TOKEN_MODULO;
    case '^':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_XOREQUALS;
        }
        return DK_TOKEN_CARET;
    case '!':
        if(lex_peek_char(lex) == '=') {
            lex_read_char(lex);
            return DK_TOKEN_NOT_EQUALS;
        }
        return DK_TOKEN_NOT;
    case '@':
        return DK_TOKEN_AT;
    default:
        if (isDigit(c)) {
            if(lex_peek_char(lex) == 'x' || lex_peek_char(lex) == 'X') {
                lex_read_char(lex);
                return lex_read_hex_number(lex);
            }
            return lex_read_number(lex);
        }
        if (isAlpha(c) || c == '_' || c == '$') {
            lex->_pos--;
            return lex_read_identifier(lex);
        }
        NG_ASSERT(0 && "unknown character");
        return DK_TOKEN_END;
    }
}


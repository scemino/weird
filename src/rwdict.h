typedef struct dict_reader_t {
    ng_pack_data data;
    uint32_t pos;
} dict_reader_t;

typedef struct dict_writer_t {
    arena_t* arena;
    ng_value_t dict;
    uint32_t level;
    FILE* file;
} dict_writer_t;

typedef enum rwd_token_type_t {
    RWD_TOKEN_STRING,
    RWD_TOKEN_SPACE,
    RWD_TOKEN_NUMBER,
    RWD_TOKEN_COLON,
    RWD_TOKEN_COMMA,
    RWD_TOKEN_LBRACE,
    RWD_TOKEN_RBRACE,
    RWD_TOKEN_LBRACKET,
    RWD_TOKEN_RBRACKET,
    RWD_TOKEN_EOF
} rwd_token_type_t;

typedef struct rwd_token_t {
    rwd_token_type_t type;
    uint32_t start;
    uint32_t len;
} rwd_token_t;

static rwd_token_t rwd_read_token(dict_reader_t* reader) {
    if(reader->pos>=reader->data.size) {
        return (rwd_token_t){ .type = RWD_TOKEN_EOF, .start = reader->pos, .len = 0 };
    }
    uint8_t c = reader->data.data[reader->pos];
    switch(c) {
        case '{':
            reader->pos++;
            return (rwd_token_t){ .type = RWD_TOKEN_LBRACE, .start = reader->pos - 1, .len = 1 };
        case '}':
            reader->pos++;
            return (rwd_token_t){ .type = RWD_TOKEN_RBRACE, .start = reader->pos - 1, .len = 1 };
        case '[':
            reader->pos++;
            return (rwd_token_t){ .type = RWD_TOKEN_LBRACKET, .start = reader->pos - 1, .len = 1 };
        case ']':
            reader->pos++;
            return (rwd_token_t){ .type = RWD_TOKEN_RBRACKET, .start = reader->pos - 1, .len = 1 };
        case ':':
            reader->pos++;
            return (rwd_token_t){ .type = RWD_TOKEN_COLON, .start = reader->pos - 1, .len = 1 };
        case ',':
            reader->pos++;
            return (rwd_token_t){ .type = RWD_TOKEN_COMMA, .start = reader->pos - 1, .len = 1 };
        case '"': {
            reader->pos++;
            uint32_t start = reader->pos;
            while(reader->pos<reader->data.size && reader->data.data[reader->pos]!='"') {
                if(reader->data.data[reader->pos]=='\\') {
                    reader->pos+=2;
                } else {
                    reader->pos++;
                }
            }
            uint32_t end = reader->pos;
            if(reader->pos<reader->data.size) {
                reader->pos++;
            }
            return (rwd_token_t){ .type = RWD_TOKEN_STRING, .start = start, .len = end - start };
        }
        default: {
            if((c>='0' && c<='9') || c=='-') {
                uint32_t start = reader->pos;
                reader->pos++;
                while(reader->pos<reader->data.size && ((reader->data.data[reader->pos]>='0' && reader->data.data[reader->pos]<='9') || reader->data.data[reader->pos]=='.' || reader->data.data[reader->pos]=='e' || reader->data.data[reader->pos]=='E' || reader->data.data[reader->pos]=='+' || reader->data.data[reader->pos]=='-')) {
                    reader->pos++;
                }
                return (rwd_token_t){ .type = RWD_TOKEN_NUMBER, .start = start, .len = reader->pos - start };
            } else if((c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_') {
                uint32_t start = reader->pos;
                reader->pos++;
                while(reader->pos<reader->data.size && ((reader->data.data[reader->pos]>='0' && reader->data.data[reader->pos]<='9') || (reader->data.data[reader->pos]>='a' && reader->data.data[reader->pos]<='z') || (reader->data.data[reader->pos]>='A' && reader->data.data[reader->pos]<='Z') || reader->data.data[reader->pos]=='_' || reader->data.data[reader->pos]=='-')) {
                    reader->pos++;
                }
                return (rwd_token_t){ .type = RWD_TOKEN_STRING, .start = start, .len = reader->pos - start };
            } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                uint32_t start = reader->pos;
                reader->pos++;
                while(reader->pos<reader->data.size && (reader->data.data[reader->pos] ==' ' || reader->data.data[reader->pos] == '\t' || reader->data.data[reader->pos] == '\n' || reader->data.data[reader->pos] == '\r')) {
                    reader->pos++;
                }
                return (rwd_token_t){ .type = RWD_TOKEN_SPACE, .start = start, .len = reader->pos - start };
            } else {
                NG_ASSERT(0 && "Unexpected character in dict reader");
                reader->pos++;
                return rwd_read_token(reader);
            }
        }
    }
}

static ng_value_t rwd_read_value(arena_t* arena, dict_reader_t* reader) {
    rwd_token_t token = rwd_read_token(reader);
    switch(token.type) {
        case RWD_TOKEN_SPACE:
            return rwd_read_value(arena, reader);
        case RWD_TOKEN_STRING: {
            ng_string_t s =  (ng_string_t){ .data = reader->data.data + token.start, .size = token.len };
            if(str_equals(s, NG_STRING("null"))) {
                return ng_null();
            }
            return ng_string(arena, s.data, s.size);
        }
        case RWD_TOKEN_NUMBER: {
            ng_string_t num_str = { .data = reader->data.data + token.start, .size = token.len };
            // TODO: do better than this
            if(str_find(num_str, '.').found || str_find(num_str, 'e').found || str_find(num_str, 'E').found) {
                str_parse_f32_result_t res = str_parse_f32(num_str);
                NG_ASSERT(res.success && "Invalid float in dict reader");
                return ng_float(res.value);
            } else {
                str_parse_i32_result_t res = str_parse_i32(num_str);
                NG_ASSERT(res.success && "Invalid integer in dict reader");
                return ng_integer(res.value);
            }
        }
        case RWD_TOKEN_LBRACE: {
            ng_value_t dict = ng_dictionary(arena);
            rwd_token_t next_token;
            while((next_token = rwd_read_token(reader)).type != RWD_TOKEN_RBRACE) {
                NG_ASSERT(next_token.type == RWD_TOKEN_STRING && "Expected string key in dict");
                uint8_t* key = reader->data.data + next_token.start;
                uint32_t key_len = next_token.len;
                next_token = rwd_read_token(reader);
                NG_ASSERT(next_token.type == RWD_TOKEN_COLON && "Expected colon after key in dict");
                ng_value_t value = rwd_read_value(arena, reader);
                ng_dict_set(arena, ng_dict(dict), (char*)key, value);
                next_token = rwd_read_token(reader);
                if(next_token.type == RWD_TOKEN_COMMA) {
                    continue;
                } else if(next_token.type == RWD_TOKEN_RBRACE) {
                    break;
                } else {
                    NG_ASSERT(0 && "Expected comma or closing brace in dict");
                    break;
                }
            }
            return dict;
        }
        case RWD_TOKEN_LBRACKET: {
            ng_value_t arr = ng_array(arena);
            rwd_token_t next_token;
            while((next_token = rwd_read_token(reader)).type != RWD_TOKEN_RBRACKET) {
                reader->pos -= next_token.len; // put back the token for the value reader
                ng_value_t value = rwd_read_value(arena, reader);
                ng_arr_append(arena, ng_arr(arr), value);
                next_token = rwd_read_token(reader);
                if(next_token.type == RWD_TOKEN_COMMA) {
                    continue;
                } else if(next_token.type == RWD_TOKEN_RBRACKET) {
                    break;
                } else {
                    NG_ASSERT(0 && "Expected comma or closing bracket in array");
                    break;
                }
            }
            return arr;
        }
        default:
            NG_ASSERT(0 && "Unexpected token in dict reader");
            break;
    }
    return ng_null();
}

static ng_value_t rwd_read_from_data(arena_t* arena, ng_pack_data data) {
    dict_reader_t reader = { .data = data, .pos = 0 };
    ng_value_t dict = ng_dictionary(arena);
    rwd_token_t token;
    while((token = rwd_read_token(&reader)).type != RWD_TOKEN_EOF) {
        if(token.type == RWD_TOKEN_COMMA || token.type == RWD_TOKEN_SPACE) {
            continue;
        } else if(token.type == RWD_TOKEN_STRING) {
            ng_string_t key =  { .data = reader.data.data + token.start, .size = token.len };
            token = rwd_read_token(&reader);
            NG_ASSERT(token.type == RWD_TOKEN_COLON && "Expected colon after key in dict");
            ng_value_t value = rwd_read_value(arena, &reader);
            ng_dict_set(arena, ng_dict(dict), to_cstr(key), value);
        } else {
            NG_ASSERT(0 && "Expected string key in dict");
        }
    }
    
    return dict;
}

static ng_value_t rwd_read_from_file(arena_t* arena, ng_string_t filename) {
    FILE* f = fopen(to_cstr(filename), "rt");
    ng_pack_data data = {0};
    if(f) {
        fseek(f, 0, SEEK_END);
        data.size = ftell(f);
        fseek(f, 0, SEEK_SET);
        data.data = ARENA_ALLOC_ARRAY(arena, uint8_t, data.size);
        fread(data.data, 1, data.size, f);
        fclose(f);
        return rwd_read_from_data(arena, data);
    }
    return ng_dictionary(arena);
}

static void rwd_write_value(dict_writer_t* writer, ng_value_t value) {
    int indent = writer->level*2;
    switch(value.type) {
        case NGNull:
            fprintf(writer->file, "%.*snull", indent, " ");
            break;
        case NGString:
            fprintf(writer->file, "%.*s\"%.*s\"", indent, " ", (int)value.value.string->size, value.value.string->data);
            break;
        case NGInteger:
            fprintf(writer->file, "%.*s%d", indent, " ", value.value.integer);
            break;
        case NGFloat:
            fprintf(writer->file, "%.*s%g", indent, " ", value.value.fvalue);
            break;
        case NGArray: {
            fprintf(writer->file, "%.*s[\n", indent, " ");
            writer->level++;
            ng_array_t* arr = ng_arr(value);
            for(uint32_t i=0; i<arr->size; i++) {
                rwd_write_value(writer, arr->data[i]);
                if(i<arr->size-1) {
                    fprintf(writer->file, ",\n");
                }
            }
            fprintf(writer->file, "%.*s]\n", indent, " ");
            writer->level--;
            break;
        }
        case NGDictionary: {
            if(writer->level != 0) {
                fprintf(writer->file, "%.*s{\n", indent, " ");
            }
            writer->level++;
            ng_dictionary_t* dict = ng_dict(value);
            ng_dict_iter_t iter = ng_dict_iter(dict);
            char* key;
            while((key = ng_dict_next(&iter))) {
                ng_value_t v = ng_dict_get(dict, key);
                fprintf(writer->file, "%.*s%s: ", writer->level*2, " ", key);
                rwd_write_value(writer, v);
                fprintf(writer->file, "\n");
            }
            if(writer->level != 1) {
                fprintf(writer->file, "%.*s}\n", indent, " ");
            }
            writer->level--;
            break;
        }
        default:
            NG_ASSERT(0 && "Unsupported type in dict writer");
            break;
    }
}

static void rwd_write_to_file(arena_t* arena, ng_string_t filename, ng_value_t value) {
    FILE* f = fopen(to_cstr(filename), "wt");
    if(f) {
        dict_writer_t writer = { .arena = arena, .dict = value, .level = 0, .file = f };
        rwd_write_value(&writer, value);
        fclose(f);
    }
}

static void rwd_sync_prefs(void) {
    rwd_write_to_file(state.arena, NG_STRING("Prefs.json"), state.default_prefs.data);
    rwd_write_to_file(state.arena, NG_STRING("Save.dat"), state.private_prefs.data);
}
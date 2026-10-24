static translation_entry_t* _translations = 0;
static void dumpf(FILE* f, ng_value_t value, int type);

#if 0
static char* _to_cstr(arena_t* arena, ng_string_t str) {
  char* slot_key = ARENA_ALLOC_ARRAY(arena, char, str.size + 1);
  memcpy(slot_key, str.data, str.size);
  slot_key[str.size] = '\0';
  return slot_key;
}
#endif

static ng_value_t _parse_cell(arena_t* arena, ng_string_t cell) {
  if(cell.size==0) return ng_null();
  str_find_result_t result = str_find(cell, '.');
  if(result.found) {
    if(result.index && (result.index+1) < cell.size && cell.data[result.index+1] == '.') {
      return ng_string(arena, cell.data, cell.size);
    }
    str_parse_f32_result_t flt_result = str_parse_f32(cell);
    if(flt_result.success) {
      return ng_float(flt_result.value);
    }
  }
  str_parse_u32_result_t u32_result = str_parse_u32(cell);
  if(u32_result.success) {
    return ng_integer(u32_result.value);
  }
  return ng_string(arena, cell.data, cell.size);
}

static ng_value_t load_lines(arena_t* arena, ng_pack_data data) {
  ng_value_t arr_value = ng_array(arena);
  ng_array_t* arr = ng_arr(arr_value);
  uint64_t pos = 0;
  uint64_t last_pos = 0;
  while(pos < data.size) {
    char c = data.data[pos++];
    switch(c) {
      case '\n': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        ng_arr_append(arena, arr, ng_string(arena, s.data, s.size));
        last_pos = pos;
      } break;
    }
  }
  return arr_value;
}

static ng_value_t load_tsv(arena_t* arena, ng_pack_data data) {
  ng_value_t arr_value = ng_array(arena);
  ng_array_t* arr = ng_arr(arr_value);
  uint64_t pos = 0;
  uint64_t last_pos = 0;

  ng_value_t arr_line_v = ng_array(arena);
  ng_array_t* arr_line = ng_arr(arr_line_v);
  while(pos < data.size) {
    char c = data.data[pos++];
    switch(c) {
      case '\t': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        ng_arr_append(arena, arr_line, ng_string(arena, s.data, s.size));
        last_pos=pos;
      } break;
      case '\r':
      case '\n': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        ng_arr_append(arena, arr_line, ng_string(arena, s.data, s.size));
        ng_arr_append(arena, arr, arr_line_v);
        last_pos=pos;
        arr_line_v = ng_array(arena);
        arr_line = ng_arr(arr_line_v);
      } break;
    }
  }
  return arr_value;
}

static ng_value_t load_tsv_array_dict(arena_t* arena, ng_pack_data data) {
  uint64_t pos = 0;
  uint64_t last_pos = 0;
  ng_string_t fields[32];
  uint8_t num_fields = 0;
  bool end_field = false;
  while(pos < data.size && !end_field) {
    char c = data.data[pos++];
    switch(c) {
      case '\t': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        fields[num_fields++] = s;
        last_pos=pos;
      } break;
      case '\n': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        fields[num_fields++] = s;
        last_pos=pos;
        end_field = true;
      } break;
    }
  }
  ng_value_t dict_value = ng_dictionary(arena);
  ng_value_t arr_value = ng_array(arena);
  ng_array_t* arr = ng_arr(arr_value);
  ng_dictionary_t * dict = ng_dict(dict_value);
  uint8_t field_index = 0;
  while(pos < data.size) {
    char c = data.data[pos++];
    switch(c) {
      case '\t': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        last_pos=pos;
        ng_value_t value = _parse_cell(arena, s);
        ng_dict_set(arena, dict, fields[field_index], value);
        field_index++;
      } break;
      case '\n': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        last_pos=pos;
        ng_value_t value = _parse_cell(arena, s);
        ng_dict_set(arena, dict, fields[field_index], value);
        ng_arr_append(arena, arr, dict_value);
        dict_value = ng_dictionary(arena);
        dict = ng_dict(dict_value);
        field_index=0;
      } break;
    }
  }
  return arr_value;
}

static ng_value_t load_tsv_array_array(arena_t* arena, ng_pack_data data) {
  uint64_t pos = 0;
  uint64_t last_pos = 0;
  ng_value_t main_arr_value = ng_array(arena);
  ng_array_t* main_arr = ng_arr(main_arr_value);
  ng_value_t arr_value = ng_array(arena);
  ng_array_t* arr = ng_arr(arr_value);
  while(pos < data.size) {
    char c = data.data[pos++];
    switch(c) {
      case '\t': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        ng_arr_append(arena, arr, _parse_cell(arena, s));
        last_pos=pos;
      } break;
      case '\n': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        ng_arr_append(arena, arr, _parse_cell(arena, s));
        ng_arr_append(arena, main_arr, arr_value);
        last_pos=pos;
        arr_value = ng_array(arena);
        arr = ng_arr(arr_value);
      } break;
    }
  }
  return main_arr_value;
}

static ng_value_t load_array(arena_t* arena, ng_pack_data data) {
  uint64_t pos = 0;
  uint64_t last_pos = 0;
  ng_value_t arr_value = ng_array(arena);
  ng_array_t* arr = ng_arr(arr_value);
  while(pos < data.size) {
    char c = data.data[pos++];
    switch(c) {
      case '\n': {
        ng_string_t s = {data.data + last_pos, (uint32_t)(pos - last_pos - 1)};
        if(s.size > 0) {
          ng_arr_append(arena, arr, ng_string(arena, s.data, s.size));
        } else {
          ng_arr_append(arena, arr, ng_null());
        }
        last_pos=pos;
      } break;
    }
  }
  return arr_value;
}

static void load_language_table(arena_t* arena) {
  ng_string_t path = str_format(state->arena, "Text_%.*s.tsv", state->game.language.size, state->game.language.data);
  ng_pack_data text_data = ng_packs_read(path);
  ng_array_t* text_values = ng_arr(load_tsv_array_dict(arena, text_data));
  for (uint32_t i = 0; i < ng_arr_count(text_values); i++) {
      ng_dictionary_t* dict = ng_arr_dict(text_values, i);
      int text_id = ng_dict_int(dict, NG_STRING("text_id"));
      ng_string_t text = ng_dict_str(dict, state->game.language);
      ng_hmput(_translations, text_id, text);
  }
}

static ng_string_t translate_id(arena_t* arena, int text_id) {
  translation_entry_t* entry = ng_hmgetp(_translations, text_id);
  if(entry) {
    return entry->value;
  }
  return (ng_string_t){0};
}

static ng_string_t translate_text(arena_t* arena, ng_string_t text) {
  if(text.size > 0) {
    if(text.data[0] == '@') {
      str_find_result_t res = str_find(text, ':');
      if(res.found) {
        ng_string_t id = {text.data + 1, (uint32_t)res.index-1};
        str_parse_u32_result_t id_result = str_parse_u32(id);
        if(id_result.success) {
          int text_id = id_result.value;
          return translate_id(arena, text_id);
        }
      }
    } else if(text.data[0] == '^') {
      return (ng_string_t){text.data + 1, text.size - 1};
    }
  }
  return text;
}

static translate_t translate(arena_t* arena, ng_string_t text) {
  if(text.size > 0) {
    if(text.data[0] == '@') {
      str_find_result_t res = str_find(text, ':');
      if(res.found) {
        ng_string_t id = {text.data + 1, (uint32_t)res.index-1};
        str_parse_u32_result_t id_result = str_parse_u32(id);
        if(id_result.success) {
          int text_id = id_result.value;
          return (translate_t){text_id, translate_id(arena, text_id)};
        }
      }
    } else if(text.data[0] == '^') {
      return (translate_t){0, {text.data + 1, text.size - 1}};
    } else {
      return (translate_t){0, text};
    }
  }
  return (translate_t){0, text};
}

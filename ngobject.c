typedef struct ng_string_t {
  uint8_t *data;
  uint32_t size;
} ng_string_t;

typedef struct ng_array_t {
  ng_value_t *data;
  uint32_t size;
} ng_array_t;

typedef union ng_value_value {
  float fvalue;
  int integer;
  ng_string_t string;
  ng_array_t array;
  ng_dictionary_t dictionary;
} ng_value_value;

struct ng_value_t {
  enum ng_value_type type;
  ng_value_value value;
};

ng_value_t *ng_null(arena_t *arena) {
  ng_value_t *value = ARENA_ALLOC(arena, ng_value_t);
  value->type = NGNull;
  return value;
}

ng_value_t *ng_float(arena_t *arena, float value) {
  ng_value_t *new_value = ARENA_ALLOC(arena, ng_value_t);
  new_value->type = NGFloat;
  new_value->value.fvalue = value;
  return new_value;
}

ng_value_t *ng_int(arena_t *arena, int value) {
  ng_value_t *new_value = ARENA_ALLOC(arena, ng_value_t);
  new_value->type = NGInteger;
  new_value->value.integer = value;
  return new_value;
}

ng_value_t *ng_string(arena_t *arena, const uint8_t *str, uint32_t size) {
  ng_value_t *new_value = ARENA_ALLOC(arena, ng_value_t);
  new_value->type = NGString;
  new_value->value.string.data = ARENA_ALLOC_ARRAY(arena, uint8_t, size);
  memcpy(new_value->value.string.data, str, size);
  new_value->value.string.size = size;
  return new_value;
}

ng_value_t *ng_array(arena_t *arena) {
  ng_value_t *new_value = ARENA_ALLOC(arena, ng_value_t);
  new_value->type = NGArray;
  new_value->value.array.size = 0;
  new_value->value.array.data = 0;
  return new_value;
}

ng_array_t *ng_arr(ng_value_t *value) {
    NG_ASSERT(value->type == NGArray);
    return &value->value.array;
}

ng_value_t *ng_dictionary(arena_t *arena) {
  ng_value_t *new_value = ARENA_ALLOC(arena, ng_value_t);
  new_value->type = NGDictionary;
  return new_value;
}

ng_dictionary_t *ng_dict(ng_value_t *value) {
    NG_ASSERT(value->type == NGDictionary);
    return &value->value.dictionary;
}

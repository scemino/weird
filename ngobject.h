typedef struct ng_object_t ng_object_t;
typedef struct ng_array_t ng_array_t;
typedef struct ng_value_t ng_value_t;
typedef map_t(ng_value_t*) ng_dictionary_t;
typedef struct ng_string_t ng_string_t;

enum ng_value_type {
  NGNull,
  NGString,
  NGInteger,
  NGFloat,
  NGDictionary,
  NGArray,
};

ng_value_t *ng_null(arena_t *arena);
ng_value_t *ng_int(arena_t *arena, int value);
ng_value_t *ng_string(arena_t *arena, const uint8_t *str, uint32_t size);
ng_value_t *ng_float(arena_t *arena, float value);
ng_value_t *ng_array(arena_t *arena);
ng_value_t *ng_dictionary(arena_t *arena);

#define NG_STR(arena, str) ng_string(arena, (const uint8_t *)str, strlen(str))

ng_array_t *ng_arr(ng_value_t *value);
ng_dictionary_t *ng_dict(ng_value_t *value);

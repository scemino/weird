typedef struct ng_array_t ng_array_t;
typedef struct ng_value_t ng_value_t;
typedef struct ng_dictionary_t ng_dictionary_t;
typedef struct ng_string_t ng_string_t;
typedef struct ng_dict_iter_t ng_dict_iter_t;

#define ALIGN_LEFT      0x10000000
#define ALIGN_CENTER    0x20000000
#define ALIGN_RIGHT     0x40000000
#define ALIGN_TOP       0x80000000
#define ALIGN_BOTTOM    0x01000000
#define ALIGN_VCENTER   0x02000000
#define LESS_SPACING    0x00200000

typedef struct ng_point_t {
  float x;
  float y;
} ng_point_t;

static ng_point_t ng_sub(ng_point_t a, ng_point_t b) {
  return (ng_point_t){a.x - b.x, a.y - b.y};
}

static ng_point_t ng_add(ng_point_t a, ng_point_t b) {
  return (ng_point_t){a.x + b.x, a.y + b.y};
}

static ng_point_t ng_mul(ng_point_t a, ng_point_t b) {
  return (ng_point_t){a.x * b.x, a.y * b.y};
}

typedef struct ng_image ng_image;

typedef enum ng_image_type {
  IMG_IMAGE,
  IMG_TEXT
} ng_game_image_type;

typedef struct color_t {
    float r;
    float g;
    float b;
    float a;
} color_t;

typedef struct ng_game_image ng_game_image;

typedef enum ng_value_type {
  NGNull,
  NGString,
  NGInteger,
  NGFloat,
  NGDictionary,
  NGArray,
  NGPoint,
  NGClosure,
  NGNatFunction,
  NGNatPtr,
  NGImage,
  NGReference
} ng_value_type;

typedef struct dink_func_t dink_func_t;
typedef struct dink_func_closure_t dink_func_closure_t;
typedef struct dink_nat_func_t dink_nat_func_t;

ng_value_t *ng_null(arena_t *arena);
ng_value_t *ng_integer(arena_t *arena, int value);
ng_value_t *ng_string(arena_t *arena, const uint8_t *str, uint32_t size);
ng_value_t *ng_float(arena_t *arena, float value);
ng_value_t *ng_array(arena_t *arena);
ng_value_t *ng_array_with_size(arena_t *arena, uint32_t size, ng_value_t* v);
ng_value_t *ng_dictionary(arena_t *arena);
ng_value_t *ng_point(arena_t *arena, int x, int y);
ng_value_t* ng_function(arena_t* arena, dink_func_closure_t* func);
ng_value_t* ng_nat_function(arena_t* arena, dink_nat_func_t* nat_func);
ng_value_t *ng_pointer(arena_t *arena, void *ptr);
ng_value_t *ng_reference(arena_t *arena, ng_value_t *value);

#define NG_STRING(str) (ng_string_t){(uint8_t *)str, strlen(str)}
#define NG_STR(arena, str) ng_string(arena, (const uint8_t *)str, (uint32_t)strlen(str))


ng_string_t ng_str(ng_value_t *value);
int ng_int(ng_value_t *value);
float ng_flt(ng_value_t *value);
ng_point_t ng_pt(ng_value_t *value);
dink_func_closure_t* ng_func(ng_value_t* value);
dink_nat_func_t* ng_nat_func(ng_value_t* value);
void *ng_ptr(ng_value_t *value);
ng_value_t* ng_ref(ng_value_t *value);

ng_array_t *ng_arr(ng_value_t *value);
void ng_arr_append(arena_t *arena, ng_array_t *arr, ng_value_t *value);
uint32_t ng_arr_count(ng_array_t *arr);
ng_value_t *ng_arr_v(ng_array_t *arr, uint32_t index);
void ng_arr_set_v(ng_array_t *arr, uint32_t index, ng_value_t* value);
ng_dictionary_t *ng_arr_dict(ng_array_t *arr, uint32_t index);
ng_string_t ng_arr_str(ng_array_t *arr, uint32_t index);
int ng_arr_int(ng_array_t *arr, uint32_t index);
float ng_arr_float(ng_array_t *arr, uint32_t index);
ng_array_t *ng_arr_arr(ng_array_t *arr, uint32_t index);

ng_dictionary_t *ng_dict(ng_value_t *value);
void ng_dict_set(arena_t *arena, ng_dictionary_t *dict, char *key, ng_value_t *value);
ng_value_t *ng_dict_get(ng_dictionary_t *dict, char *key);
ng_value_t *ng_dict_get_i(ng_dictionary_t *dict, uint32_t index);
ng_string_t ng_dict_str(ng_dictionary_t *dict, char *key);
int ng_dict_int(ng_dictionary_t *dict, char *key);
float ng_dict_float(ng_dictionary_t *dict, char *key);
ng_array_t *ng_dict_arr(ng_dictionary_t *dict, char *key);
ng_dictionary_t *ng_dict_dict(ng_dictionary_t *dict, char *key);
ng_dict_iter_t ng_dict_iter(ng_dictionary_t *dict);
char *ng_dict_next(ng_dict_iter_t *iter);

int ng_equals(ng_value_t* a, ng_value_t* b);
int ng_compare(ng_value_t* a, ng_value_t* b);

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

ng_value_t* ng_dict_get_ref(ng_dictionary_t *dict, char *key);
static float to_float(ng_value_t value);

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

typedef enum ng_game_image_type {
  IMG_IMAGE,
  IMG_TEXT,
  IMG_SHAPE,
  IMG_LINE,
  IMG_SPINE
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

ng_value_t ng_null();
ng_value_t ng_integer(int value);
ng_value_t ng_string(arena_t *arena, const uint8_t *str, uint32_t size);
ng_value_t ng_float(float value);
ng_value_t ng_array(arena_t *arena);
ng_value_t ng_array_with_size(arena_t *arena, uint32_t size, ng_value_t v);
ng_value_t ng_dictionary(arena_t *arena);
ng_value_t ng_point(int x, int y);
ng_value_t ng_function(dink_func_closure_t* func);
ng_value_t ng_nat_function(int nat_func);
ng_value_t ng_pointer(void *ptr);
ng_value_t ng_reference(ng_value_t* value, ng_string_t name);

ng_string_t ng_str(ng_value_t value);
int ng_int(ng_value_t value);
float ng_flt(ng_value_t value);
ng_point_t ng_pt(ng_value_t value);
dink_func_closure_t* ng_func(ng_value_t value);
int ng_nat_func(ng_value_t value);
void *ng_ptr(ng_value_t value);
ng_value_t* ng_ref(ng_value_t value);

ng_array_t *ng_arr(ng_value_t value);
void ng_arr_append(arena_t *arena, ng_array_t *arr, ng_value_t value);
uint32_t ng_arr_count(ng_array_t *arr);
ng_value_t ng_arr_v(ng_array_t *arr, uint32_t index);
void ng_arr_set_v(ng_array_t *arr, uint32_t index, ng_value_t value);
ng_dictionary_t *ng_arr_dict(ng_array_t *arr, uint32_t index);
ng_string_t ng_arr_str(ng_array_t *arr, uint32_t index);
int ng_arr_int(ng_array_t *arr, uint32_t index);
float ng_arr_float(ng_array_t *arr, uint32_t index);
ng_array_t *ng_arr_arr(ng_array_t *arr, uint32_t index);
ng_value_t ng_arr_resize(arena_t *arena, ng_value_t v_arr, uint32_t size, ng_value_t v);

ng_dictionary_t *ng_dict(ng_value_t value);
void ng_dict_set(arena_t *arena, ng_dictionary_t *dict, char *key, ng_value_t value);
void ng_dict_rm(arena_t *arena, ng_dictionary_t *dict, char *key);
ng_value_t ng_dict_get(ng_dictionary_t *dict, char *key);
ng_value_t ng_dict_get_i(ng_dictionary_t *dict, uint32_t index);
char* ng_dict_get_key(ng_dictionary_t *dict, uint32_t index);
ng_string_t ng_dict_str(ng_dictionary_t *dict, char *key);
int ng_dict_int(ng_dictionary_t *dict, char *key);
float ng_dict_float(ng_dictionary_t *dict, char *key);
ng_array_t *ng_dict_arr(ng_dictionary_t *dict, char *key);
ng_dictionary_t *ng_dict_dict(ng_dictionary_t *dict, char *key);
ng_dict_iter_t ng_dict_iter(ng_dictionary_t *dict);
char *ng_dict_next(ng_dict_iter_t *iter);
uint32_t ng_dict_count(ng_dictionary_t *dict);

#define NG_STRING(str) (ng_string_t){(uint8_t *)str, strlen(str)}
#define NG_STR(arena, str) ng_string(arena, (const uint8_t *)str, (uint32_t)strlen(str))
typedef struct ng_string_t {
  uint8_t *data;
  uint32_t size;
} ng_string_t;

typedef struct ng_font ng_font;

typedef enum ng_game_flip_type {
  FLIP_NONE,
  FLIP_Y,
} ng_game_flip_type;

typedef struct ng_game_image {
  ng_game_image_type type;
  ng_game_flip_type flip;
  union {
    struct {
      ng_font* font;
      ng_string_t text;
      uint32_t flags;
    } text;
    struct {
      ng_rect rect;
      float radius;
    } shape;
    struct {
      ng_point_t p1;
      ng_point_t p2;
      float width;
    } line;
    struct {
      sspine_atlas atlas;
      sspine_skeleton skeleton;
      sspine_instance instance;
    } spine;
    struct {
      ng_image* image;
    } image;
  };

  color_t color;
  int sort;
  ng_point_t pos;
  ng_point_t origin;
  float rotation;
  ng_game_image* parent;
  ng_motor alpha_motor;
  ng_motor pos_motor;
  ng_motor scale_motor;
  uint32_t frozen;
  ng_point_t scale;
  uint8_t deleted;
  uint8_t hidden;
  uint8_t untouchable;
} ng_game_image;

// TODO: add capacity to arrays to avoid reallocating on every append/set
typedef struct ng_array_t {
  ng_value_t *data;
  uint32_t size;
} ng_array_t;

typedef struct ng_map_t ng_map_t;
typedef struct ng_value_t ng_value_t;

typedef union ng_value_value {
  float fvalue;
  int integer;
  ng_string_t* string;
  ng_array_t* array;
  ng_dictionary_t* dictionary;
  ng_point_t point;
  dink_func_closure_t* function;
  ng_game_image* image;
  void* nat_ptr;
  struct {
    ng_value_t* value;
    ng_string_t name;
  } ref_value;
} ng_value_value;

typedef struct ng_value_t {
  enum ng_value_type type;
  ng_value_value value;
} ng_value_t;

typedef struct ng_map_t {
  char* key;
  ng_value_t value;
} ng_map_t;

typedef struct ng_dictionary_t {
  ng_map_t* map;
  ng_value_t parent_table;
  ng_value_t delegate_table;
} ng_dictionary_t;

typedef struct ng_dict_iter_t {
    ng_dictionary_t* dictionary;
    size_t index;
} ng_dict_iter_t;

ng_value_t ng_null(void) {
  ng_value_t value;
  value.type = NGNull;
  return value;
}

ng_value_t ng_float(float value) {
  ng_value_t new_value;
  new_value.type = NGFloat;
  new_value.value.fvalue = value;
  return new_value;
}

ng_value_t ng_integer(int value) {
  ng_value_t new_value;
  new_value.type = NGInteger;
  new_value.value.integer = value;
  return new_value;
}

ng_value_t ng_string(arena_t *arena, const uint8_t *str, uint32_t size) {
  ng_value_t new_value;
  new_value.type = NGString;
  new_value.value.string = ARENA_ALLOC(arena, ng_string_t);
  new_value.value.string->data = ARENA_ALLOC_ARRAY(arena, uint8_t, size);
  memcpy(new_value.value.string->data, str, size);
  new_value.value.string->size = size;
  return new_value;
}

ng_value_t ng_array(arena_t *arena) {
  ng_value_t new_value;
  new_value.type = NGArray;
  new_value.value.array = ARENA_ALLOC(arena, ng_array_t);
  new_value.value.array->size = 0;
  new_value.value.array->data = 0;
  return new_value;
}

ng_value_t ng_array_with_size(arena_t *arena, uint32_t size, ng_value_t v) {
  ng_value_t new_value;
  new_value.type = NGArray;
  new_value.value.array = ARENA_ALLOC(arena, ng_array_t);
  new_value.value.array->size = size;
  new_value.value.array->data = ARENA_ALLOC_ARRAY(arena, ng_value_t, size);
  for (uint32_t i = 0; i < size; i++) {
    new_value.value.array->data[i] = v;
  }
  return new_value;
}

ng_array_t *ng_arr(ng_value_t value) {
  NG_ASSERT(value.type == NGArray);
  return value.value.array;
}

void ng_arr_prepend(arena_t *arena, ng_array_t *arr, ng_value_t value) {
  ng_value_t *data = ARENA_ALLOC_ARRAY(arena, ng_value_t, arr->size + 1);
  memmove(data+1, arr->data, sizeof(ng_value_t) * arr->size);
  arr->data = data;
  arr->data[0] = value;
  arr->size++;
}

void ng_arr_append(arena_t *arena, ng_array_t *arr, ng_value_t value) {
  ng_value_t *data = ARENA_ALLOC_ARRAY(arena, ng_value_t, arr->size + 1);
  memcpy(data, arr->data, sizeof(ng_value_t) * arr->size);
  arr->data = data;
  arr->data[arr->size] = value;
  arr->size++;
}

void ng_arr_insert(arena_t *arena, ng_array_t *arr, uint32_t index, ng_value_t value) {
  NG_ASSERT(index <= arr->size && "Array index out of bounds");
  ng_value_t *data = ARENA_ALLOC_ARRAY(arena, ng_value_t, arr->size + 1);
  memmove(data, arr->data, sizeof(ng_value_t) * index);
  data[index] = value;
  memmove(data + index + 1, arr->data + index, sizeof(ng_value_t) * (arr->size - index));
  arr->data = data;
  arr->size++;
}

uint32_t ng_arr_count(ng_array_t *arr) { return arr == 0 ? 0 : arr->size; }

ng_value_t ng_arr_v(ng_array_t *arr, uint32_t index) {
  NG_ASSERT(index < arr->size && "Array index out of bounds");
  return arr->data[index];
}

void ng_arr_set_v(ng_array_t *arr, uint32_t index, ng_value_t value) {
  NG_ASSERT(index < arr->size && "Array index out of bounds");
  arr->data[index].type = value.type;
  arr->data[index].value = value.value;
}

ng_dictionary_t *ng_arr_dict(ng_array_t *arr, uint32_t index) {
  ng_value_t value = arr->data[index];
  if (value.type == NGDictionary) {
    return ng_dict(value);
  }
  return 0;
}

ng_string_t ng_arr_str(ng_array_t *arr, uint32_t index) {
  ng_value_t value = arr->data[index];
  if (value.type == NGString) {
    return *value.value.string;
  }
  return (ng_string_t){0, 0};
}

int ng_arr_int(ng_array_t *arr, uint32_t index) {
  ng_value_t value = arr->data[index];
  if (value.type == NGInteger) {
    return value.value.integer;
  }
  return 0;
}

float ng_arr_float(ng_array_t *arr, uint32_t index) {
  ng_value_t value = arr->data[index];
  if (value.type == NGFloat) {
    return value.value.fvalue;
  }
  return 0.0f;
}

ng_value_t ng_dictionary(arena_t *arena) {
  ng_value_t new_value;
  memset(&new_value, 0, sizeof(ng_value_t));
  new_value.type = NGDictionary;
  new_value.value.dictionary = ARENA_ALLOC(arena, ng_dictionary_t);
  memset(new_value.value.dictionary, 0, sizeof(ng_dictionary_t));
  return new_value;
}

ng_value_t ng_point(int x, int y) {
  ng_value_t new_value;
  new_value.type = NGPoint;
  new_value.value.point.x = x;
  new_value.value.point.y = y;
  return new_value;
}

ng_string_t ng_str(ng_value_t value) {
  NG_ASSERT(value.type == NGNull || value.type == NGString);
  if(value.type != NGString) return (ng_string_t){0, 0};
  return *value.value.string;
}

int ng_int(ng_value_t value) {
  NG_ASSERT(value.type == NGNull || value.type == NGInteger);
  if(value.type != NGInteger) return 0;
  return value.value.integer;
}

float ng_flt(ng_value_t value) {
  NG_ASSERT(value.type == NGNull || value.type == NGFloat);
  if(value.type != NGFloat) return 0;
  return value.value.fvalue;
}

ng_point_t ng_pt(ng_value_t value) {
  NG_ASSERT(value.type == NGNull || value.type == NGPoint);
  if(value.type != NGPoint) return (ng_point_t){0, 0};
  return value.value.point;
}

ng_dictionary_t *ng_dict(ng_value_t value) {
  NG_ASSERT(value.type == NGNull || value.type == NGDictionary);
  if(value.type != NGDictionary) return 0;
  return value.value.dictionary;
}

dink_func_closure_t* ng_func(ng_value_t value) {
  if(value.type != NGClosure) return 0;
  return value.value.function;
}

int ng_nat_func(ng_value_t value) {
  if(value.type != NGNatFunction) return -1;
  return value.value.integer;
}

void *ng_ptr(ng_value_t value) {
  NG_ASSERT(value.type == NGNull || value.type == NGNatPtr);
  if(value.type != NGNatPtr) return 0;
  return value.value.nat_ptr;
}

ng_value_t* ng_ref(ng_value_t value) {
  NG_ASSERT(value.type == NGNull || value.type == NGReference);
  if(value.type != NGReference) return 0;
  return value.value.ref_value.value;
}

void ng_dict_set(arena_t *arena, ng_dictionary_t *dict, char *key, ng_value_t value) {
  (void)arena;
  NG_ASSERT(key);
  NG_ASSERT(dict);
  ng_value_t* v = ng_dict_get_ref(dict, key);
  if(v) {
    v->type = value.type;
    v->value = value.value;
  } else {
    stbds_shput(dict->map, key, value);
  }
}

void ng_dict_rm(arena_t *arena, ng_dictionary_t *dict, char *key) {
  (void)arena;
  NG_ASSERT(key);
  NG_ASSERT(dict);
  stbds_shdel(dict->map, key);
}

ng_value_t ng_dict_get(ng_dictionary_t *dict, char *key) {
  if(!dict) return (ng_value_t){0};
  ng_map_t* t = stbds_shgetp_null(dict->map, key);
  if(t == 0) return (ng_value_t){0};
  return t->value;
}

ng_value_t* ng_dict_get_ref(ng_dictionary_t *dict, char *key) {
  if(!dict) return 0;
  ng_map_t* t = stbds_shgetp_null(dict->map, key);
  if(t == 0) return 0;
  return &t->value;
}

ng_value_t ng_dict_get_i(ng_dictionary_t *dict, uint32_t index) {
  if(index >= stbds_shlen(dict->map)) return (ng_value_t){0};
  return dict->map[index].value;
}

char* ng_dict_get_key(ng_dictionary_t *dict, uint32_t index) {
  if(index >= stbds_shlen(dict->map)) return 0;
  return dict->map[index].key;
}

ng_string_t ng_dict_str(ng_dictionary_t *dict, char *key) {
  ng_value_t value = ng_dict_get(dict, key);
  if (value.type == NGString) {
    return *value.value.string;
  }
  return (ng_string_t){0};
}

ng_array_t *ng_dict_arr(ng_dictionary_t *dict, char *key) {
  ng_value_t value = ng_dict_get(dict, key);
  if (value.type == NGArray) {
    return ng_arr(value);
  }
  return 0;
}

ng_array_t *ng_arr_arr(ng_array_t *arr, uint32_t index) {
  ng_value_t value = arr->data[index];
  if (value.type == NGArray) {
    return ng_arr(value);
  }
  return 0;
}

ng_value_t ng_arr_resize(arena_t *arena, ng_value_t v_arr, uint32_t size, ng_value_t v) {
  NG_ASSERT(v_arr.type == NGArray);
  ng_array_t *old_arr = v_arr.value.array;
  
  ng_array_t* array = ARENA_ALLOC(arena, ng_array_t);
  array->size = size;
  array->data = ARENA_ALLOC_ARRAY(arena, ng_value_t, size);
  for (uint32_t i = 0; i < old_arr->size && i < size; i++) {
    array->data[i] = old_arr->data[i];
  }
  for (uint32_t i = old_arr->size; i < size; i++) {
    array->data[i] = v;
  }
  ng_value_t new_arr = {0};
  new_arr.type = NGArray;
  new_arr.value.array = array;
  return new_arr;
}

int ng_dict_int(ng_dictionary_t *dict, char *key) {
  ng_value_t value = ng_dict_get(dict, key);
  if (value.type == NGInteger) {
    return value.value.integer;
  }
  return 0;
}

ng_array_t *ng_dict_get_arr(ng_dictionary_t *dict, char *key) {
  ng_value_t value = ng_dict_get(dict, key);
  if (value.type == NGArray) {
    return ng_arr(value);
  }
  return 0;
}

float ng_dict_float(ng_dictionary_t *dict, char *key) {
  ng_value_t value = ng_dict_get(dict, key);
  if (value.type == NGFloat) {
    return value.value.fvalue;
  }
  return 0.0f;
}

ng_dictionary_t *ng_dict_dict(ng_dictionary_t *dict, char *key) {
  ng_value_t value = ng_dict_get(dict, key);
  if (value.type == NGDictionary) {
    return ng_dict(value);
  }
  return 0;
}

ng_dict_iter_t ng_dict_iter(ng_dictionary_t *dict) {
    return (ng_dict_iter_t){dict, 0};
}

char *ng_dict_next(ng_dict_iter_t* iter) {
    if(!iter->dictionary) return 0;
    size_t len = stbds_shlenu(iter->dictionary->map);
    if(!len) {
        return 0;
    }
    if(iter->index >= len) {
        return 0;
    }
    char* key = iter->dictionary->map[iter->index].key;
    iter->index++;
    return key;
}

uint32_t ng_dict_count(ng_dictionary_t *dict) {
  if(!dict) return 0;
  return stbds_shlenu(dict->map);
}

int ng_equals(ng_value_t a, ng_value_t b) {
  if (a.type != b.type) {
    if(a.type == NGString && b.type == NGInteger) {
      if((a.value.string->size == 1) && (ng_int(b) == a.value.string->data[0])) {
        return 1;
      }
    } else if(a.type == NGInteger && b.type == NGString) {
      if((b.value.string->size == 1) && (ng_int(a) == b.value.string->data[0])) {
        return 1;
      }
    } else if(a.type == NGInteger && b.type == NGFloat) {
      if((float)ng_int(a) == ng_flt(b)) {
        return 1;
      }
    } else if(a.type == NGFloat && b.type == NGInteger) {
      if(ng_flt(a) == (float)ng_int(b)) {
        return 1;
      }
    }
    return 0;
  }
  switch (a.type) {
    case NGNull:
      return 1;
    case NGInteger:
      return a.value.integer == b.value.integer;
    case NGFloat:
      return a.value.fvalue == b.value.fvalue;
    case NGString:
      return a.value.string->size == b.value.string->size &&
             memcmp(a.value.string->data, b.value.string->data, a.value.string->size) == 0;
    case NGDictionary:
      // check this code
      return a.value.dictionary == b.value.dictionary;
    case NGPoint:
      return (int)a.value.point.x == (int)b.value.point.x && (int)a.value.point.y == (int)b.value.point.y;
    case NGClosure:
      return a.value.function == b.value.function;
    case NGNatFunction:
      return a.value.integer == b.value.integer;
    case NGNatPtr:
      return a.value.nat_ptr == b.value.nat_ptr;
    default:
      NG_ASSERT(0 && "Equality not implemented for this type");
      return 0;
  }
}

static int ng_compare(ng_value_t a, ng_value_t b) {
  int result = b.type - a.type;
  if (result != 0) {
    if(a.type == NGInteger && b.type == NGFloat) {
      if(to_float(a) == ng_flt(b) ) { return 0; }
      else if( to_float(a) < ng_flt(b) ) { return -1; }
      else { return 1; }
    } else if(a.type == NGFloat && b.type == NGInteger) {
      if( ng_flt(a) == to_float(b) ) { return 0; }
      else if( ng_flt(a) < to_float(b) ) { return -1; }
      else { return 1; }
    } else if(a.type == NGNull) { 
      return -1; 
    } else if(b.type == NGNull) { 
      return 1; 
    } else { 
      NG_ASSERT(0 && "Invalid types for comparison"); 
      return false; 
    }
  }
  switch (a.type) {
    case NGNull:
      return 0;
    case NGInteger:
      if(a.value.integer == b.value.integer) return 0;
      return a.value.integer < b.value.integer ? -1 : 1;
    case NGFloat:
    if(a.value.fvalue == b.value.fvalue) return 0;
      return b.value.fvalue < a.value.fvalue ? -1 : 1;
    case NGString:
      if (b.value.string->size == a.value.string->size) {
        return memcmp(a.value.string->data, b.value.string->data, a.value.string->size);
      }
      return a.value.string->size < b.value.string->size ? -1 : 1;
    case NGDictionary:
      if (a.value.dictionary == b.value.dictionary) return 0;
      return a.value.dictionary < b.value.dictionary ? -1 : 1;
    case NGArray:
      if (a.value.array == b.value.array) return 0;
      return a.value.array < b.value.array ? -1 : 1;
    default:
      NG_ASSERT(0 && "Compare not implemented for this type");
      return 0;
  }
}

ng_value_t ng_function(dink_func_closure_t* func) {
  NG_ASSERT(func && "Function must not be NULL");
  ng_value_t new_value;
  new_value.type = NGClosure;
  new_value.value.function = func;
  return new_value; 
}

ng_value_t ng_nat_function(int nat_func) {
  NG_ASSERT(nat_func >= 0 && "Native function must not be NULL");
  ng_value_t new_value;
  new_value.type = NGNatFunction;
  new_value.value.integer = nat_func;
  return new_value; 
}

ng_value_t ng_pointer(void *ptr) {
  NG_ASSERT(ptr && "Pointer must not be NULL");
  ng_value_t new_value;
  new_value.type = NGNatPtr;
  new_value.value.nat_ptr = ptr;
  return new_value; 
}

ng_value_t ng_reference(ng_value_t* value, ng_string_t name) {
  ng_value_t new_value;
  new_value.type = NGReference;
  new_value.value.ref_value.value = value;
  new_value.value.ref_value.name = name;
  return new_value;
}
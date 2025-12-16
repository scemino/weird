#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "arena.h"
#include "map.c"
#include "map.h"
#include "ngobject.h"
#include "ngobject.c"

static void dump(ng_value_t *value) {
  switch (value->type) {
  case NGNull:
    printf("null");
    break;
  case NGInteger:
    printf("%d", value->value.integer);
    break;
  case NGString:
    printf("%.*s", value->value.string.size, value->value.string.data);
    break;
  case NGFloat:
    printf("%f", value->value.fvalue);
    break;
  case NGArray: {
    ng_array_t *arr = ng_arr(value);
    printf("[");
    for (uint32_t i = 0; i < arr->size; i++) {
      ng_value_t *elem = &arr->data[i];
      dump(elem);
      if (elem->type == NGDictionary || elem->type == NGArray) {
        printf("\n");
      }
      if (i < arr->size - 1) {
        printf(", ");
      }
    }
    printf("]");
    break;
  }
  case NGDictionary: {
    ng_dictionary_t *dict = ng_dict(value);
    printf("{\n");
    map_iter_t iter = map_iter(*dict);
    const char *key;
    while ((key = map_next(dict, &iter))) {
      ng_value_t *val = *map_get(dict, key);
      printf("  \"%s\": ", key);
      dump(val);
      printf(",\n");
    }
    printf("}");
    break;
  }
  default:
    printf("(unknown type)");
    break;
  }
}

int main(int argc, char **argv) {
  arena_t *arena = arena_init(6 * 1024);
  ng_value_t *ng_null_value = ng_null(arena);
  ng_value_t *ng_int_value = ng_int(arena, 42);
  ng_value_t *ng_string_value = NG_STR(arena, "Hello, World!");
  ng_value_t *ng_float_value = ng_float(arena, 3.14f);
  ng_value_t *ng_array_value = ng_array(arena);
  ng_array_t *array = ng_arr(ng_array_value);
  array->size = 3;
  array->data = ARENA_ALLOC_ARRAY(arena, ng_value_t, array->size);
  array->data[0] = *ng_int_value;
  array->data[1] = *ng_string_value;
  array->data[2] = *ng_float_value;

  ng_value_t *dict = ng_dictionary(arena);
  map_init(&dict->value.dictionary);
  map_set(&dict->value.dictionary, "null_value", ng_null_value);
  map_set(&dict->value.dictionary, "int_value", ng_int_value);
  map_set(&dict->value.dictionary, "string_value", ng_string_value);
  map_set(&dict->value.dictionary, "float_value", ng_float_value);
  map_set(&dict->value.dictionary, "array_value", ng_array_value);
  
  printf("Dictionary contents:\n");
  dump(dict);

  return 0;
}

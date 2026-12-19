#define ALIGN_LEFT 0x10000000
#define ALIGN_CENTER 0x20000000
#define ALIGN_RIGHT 0x40000000
#define ALIGN_TOP 0x80000000
#define ALIGN_BOTTOM 0x01000000
#define ALIGN_VCENTER 0x02000000
#define LESS_SPACING 0x00200000

static ng_value_t *ng_dict_get_ref(ng_dictionary_t *dict, ng_string_t key);
static int to_int(ng_value_t value);
static float to_float(ng_value_t value);

static ng_point_t ng_add(ng_point_t a, ng_point_t b) {
	return (ng_point_t){a.x + b.x, a.y + b.y};
}

static ng_value_t ng_null(void);
static ng_value_t ng_integer(int value);
static ng_value_t ng_string(arena_t *arena, const uint8_t *str, uint32_t size);
static ng_value_t ng_float(float value);
static ng_value_t ng_array(arena_t *arena);
static ng_value_t ng_array_with_size(arena_t *arena, uint32_t size, ng_value_t v);
static ng_value_t ng_dictionary(arena_t *arena);
static ng_value_t ng_point(float x, float y);
static ng_value_t ng_function(dink_func_closure_t *func);
static ng_value_t ng_nat_function(int nat_func);
static ng_value_t ng_pointer(void *ptr);
static ng_value_t ng_reference(ng_value_t *value);

static ng_string_t ng_str(ng_value_t value);
static int ng_int(ng_value_t value);
static float ng_flt(ng_value_t value);
static ng_point_t ng_pt(ng_value_t value);
static dink_func_closure_t *ng_func(ng_value_t value);
static void *ng_ptr(ng_value_t value);

static ng_array_t *ng_arr(ng_value_t value);
static void ng_arr_append(arena_t *arena, ng_array_t *arr, ng_value_t value);
static uint32_t ng_arr_count(ng_array_t *arr);
static ng_value_t ng_arr_v(ng_array_t *arr, uint32_t index);
static void ng_arr_set_v(arena_t *arena, ng_array_t *arr, uint32_t index, ng_value_t value);
static ng_dictionary_t *ng_arr_dict(ng_array_t *arr, uint32_t index);
static ng_string_t ng_arr_str(ng_array_t *arr, uint32_t index);
static ng_value_t ng_arr_resize(arena_t *arena, ng_value_t v_arr, uint32_t size, ng_value_t v);

static ng_dictionary_t *ng_dict(ng_value_t value);
static void ng_dict_set(arena_t *arena, ng_dictionary_t *dict, ng_string_t key, ng_value_t value);
static void ng_dict_rm(ng_dictionary_t *dict, ng_string_t key);
static void ng_dict_clear(ng_dictionary_t *dict);
static ng_value_t ng_dict_get(ng_dictionary_t *dict, ng_string_t key);
static ng_value_t ng_dict_get_i(ng_dictionary_t *dict, uint32_t index);
static ng_string_t ng_dict_get_key(ng_dictionary_t *dict, uint32_t index);
static ng_string_t ng_dict_str(ng_dictionary_t *dict, ng_string_t key);
static int ng_dict_int(ng_dictionary_t *dict, ng_string_t key);
static float ng_dict_float(ng_dictionary_t *dict, ng_string_t key);
static ng_array_t *ng_dict_arr(ng_dictionary_t *dict, ng_string_t key);
static ng_dictionary_t *ng_dict_dict(ng_dictionary_t *dict, ng_string_t key);
static ng_dict_iter_t ng_dict_iter(ng_dictionary_t *dict);
static uint8_t ng_dict_next(ng_dict_iter_t *iter, ng_string_t *key);
uint32_t ng_dict_count(ng_dictionary_t *dict);
static uint32_t ng_dict_slots(ng_dictionary_t *dict);
static uint8_t ng_dict_slot_live(ng_dictionary_t *dict, uint32_t index);

static ng_value_t ng_null(void) {
	ng_value_t value;
	value.type = NGNull;
	return value;
}

static ng_value_t ng_float(float value) {
	ng_value_t new_value;
	new_value.type = NGFloat;
	new_value.value.fvalue = value;
	return new_value;
}

static ng_value_t ng_integer(int value) {
	ng_value_t new_value;
	new_value.type = NGInteger;
	new_value.value.integer = value;
	return new_value;
}

static ng_value_t *ng_values_alloc(uint32_t count) { return (ng_value_t *)gc_alloc(GC_SCAN, sizeof(ng_value_t) * count); }

// Allocates a string value whose data is left for the caller to fill.
static ng_value_t ng_string_alloc(arena_t *arena, uint32_t size) {
	(void)arena; // value objects live in the garbage collected heap
	ng_value_t new_value;
	new_value.type = NGString;
	new_value.value.string = (ng_string_t *)gc_alloc(GC_ATOMIC, sizeof(ng_string_t) + size);
	new_value.value.string->data = (uint8_t *)(new_value.value.string + 1);
	new_value.value.string->size = size;
	return new_value;
}

static ng_value_t ng_string(arena_t *arena, const uint8_t *str, uint32_t size) {
	ng_value_t new_value = ng_string_alloc(arena, size);
	memcpy(new_value.value.string->data, str, size);
	return new_value;
}

static ng_value_t ng_array(arena_t *arena) {
	ng_value_t new_value;
	new_value.type = NGArray;
	new_value.value.array = (ng_array_t *)gc_alloc(GC_SCAN, sizeof(ng_array_t));
	new_value.value.array->size = 0;
	new_value.value.array->capacity = 0;
	new_value.value.array->data = 0;
	return new_value;
}

static ng_value_t ng_array_with_size(arena_t *arena, uint32_t size, ng_value_t v) {
	ng_value_t new_value;
	new_value.type = NGArray;
	new_value.value.array = (ng_array_t *)gc_alloc(GC_SCAN, sizeof(ng_array_t));
	new_value.value.array->size = size;
	new_value.value.array->capacity = size;
	new_value.value.array->data = ng_values_alloc(size);
	for (uint32_t i = 0; i < size; i++) {
		new_value.value.array->data[i] = v;
	}
	return new_value;
}

static ng_array_t *ng_arr(ng_value_t value) {
	if (value.type == NGNull)
		return 0;
	NG_ASSERT(value.type == NGArray);
	return value.value.array;
}

static void ng_arr_prepend(arena_t *arena, ng_array_t *arr, ng_value_t value) {
	ng_value_t *data = ng_values_alloc(arr->size + 1);
	memmove(data + 1, arr->data, sizeof(ng_value_t) * arr->size);
	arr->data = data;
	arr->capacity = arr->size + 1;
	arr->data[0] = value;
	arr->size++;
}

static void ng_arr_append(arena_t *arena, ng_array_t *arr, ng_value_t value) {
	if (arr->size >= arr->capacity) {
		uint32_t new_capacity = arr->capacity < 4 ? 4 : arr->capacity * 2;
		ng_value_t *data = ng_values_alloc(new_capacity);
		if (arr->size)
			memcpy(data, arr->data, sizeof(ng_value_t) * arr->size);
		arr->data = data;
		arr->capacity = new_capacity;
	}
	arr->data[arr->size] = value;
	arr->size++;
}

static void ng_arr_insert(arena_t *arena, ng_array_t *arr, uint32_t index, ng_value_t value) {
	NG_ASSERT(index <= arr->size && "Array index out of bounds");
	ng_value_t *data = ng_values_alloc(arr->size + 1);
	memmove(data, arr->data, sizeof(ng_value_t) * index);
	data[index] = value;
	memmove(data + index + 1, arr->data + index, sizeof(ng_value_t) * (arr->size - index));
	arr->data = data;
	arr->capacity = arr->size + 1;
	arr->size++;
}

static uint32_t ng_arr_count(ng_array_t *arr) { return arr == 0 ? 0 : arr->size; }

static ng_value_t ng_arr_v(ng_array_t *arr, uint32_t index) {
	NG_ASSERT(index < arr->size && "Array index out of bounds");
	return arr->data[index];
}

static ng_value_t *ng_arr_v_ref(ng_array_t *arr, uint32_t index) {
	NG_ASSERT(index < arr->size && "Array index out of bounds");
	return &arr->data[index];
}

static void ng_arr_set_v(arena_t *arena, ng_array_t *arr, uint32_t index, ng_value_t value) {
	if(index == arr->size) {
		ng_arr_append(arena, arr, value);
	} else {
		NG_ASSERT(index < arr->size && "Array index out of bounds");
		arr->data[index].type = value.type;
		arr->data[index].value = value.value;
	}
}

static ng_dictionary_t *ng_arr_dict(ng_array_t *arr, uint32_t index) {
	ng_value_t value = arr->data[index];
	if (value.type == NGDictionary) {
		return ng_dict(value);
	}
	return 0;
}

static ng_string_t ng_arr_str(ng_array_t *arr, uint32_t index) {
	ng_value_t value = arr->data[index];
	if (value.type == NGString) {
		return *value.value.string;
	}
	return (ng_string_t){0, 0};
}

// static int ng_arr_int(ng_array_t *arr, uint32_t index) {
//   ng_value_t value = arr->data[index];
//   if (value.type == NGInteger) {
//     return value.value.integer;
//   }
//   return 0;
// }

// static float ng_arr_float(ng_array_t *arr, uint32_t index) {
//   ng_value_t value = arr->data[index];
//   if (value.type == NGFloat) {
//     return value.value.fvalue;
//   }
//   return 0.0f;
// }

static ng_value_t ng_dictionary(arena_t *arena) {
	ng_value_t new_value;
	memset(&new_value, 0, sizeof(ng_value_t));
	new_value.type = NGDictionary;
	new_value.value.dictionary = (ng_dictionary_t *)gc_alloc(GC_DICT, sizeof(ng_dictionary_t));
	return new_value;
}

static ng_value_t ng_point(float x, float y) {
	ng_value_t new_value;
	new_value.type = NGPoint;
	new_value.value.point.x = x;
	new_value.value.point.y = y;
	return new_value;
}

static ng_value_t ng_rect(arena_t *arena, ng_rect_t rect) {
	ng_value_t new_value = {0};
	new_value.type = NGRect;
	new_value.value.rect = (ng_rect_t *)gc_alloc(GC_ATOMIC, sizeof(ng_rect_t));
	*new_value.value.rect = rect;
	return new_value;
}

static ng_value_t ng_quad(arena_t *arena, ng_quad_t quad) {
	ng_value_t new_value = {0};
	new_value.type = NGQuad;
	new_value.value.quad = (ng_quad_t *)gc_alloc(GC_ATOMIC, sizeof(ng_quad_t));
	*new_value.value.quad = quad;
	return new_value;
}

static ng_string_t ng_str(ng_value_t value) {
	NG_ASSERT(value.type == NGNull || value.type == NGString);
	if (value.type != NGString)
		return (ng_string_t){0, 0};
	return *value.value.string;
}

static int ng_int(ng_value_t value) {
	NG_ASSERT(value.type == NGNull || value.type == NGInteger);
	if (value.type != NGInteger)
		return 0;
	return value.value.integer;
}

static float ng_flt(ng_value_t value) {
	NG_ASSERT(value.type == NGNull || value.type == NGFloat);
	if (value.type != NGFloat)
		return 0;
	return value.value.fvalue;
}

static ng_point_t ng_pt(ng_value_t value) {
	NG_ASSERT(value.type == NGNull || value.type == NGPoint);
	if (value.type != NGPoint)
		return (ng_point_t){0, 0};
	return value.value.point;
}

static ng_rect_t ng_rt(ng_value_t value) {
	NG_ASSERT(value.type == NGNull || value.type == NGRect);
	if (value.type != NGRect)
		return (ng_rect_t){0, 0, 0, 0};
	return *value.value.rect;
}

static ng_quad_t ng_quad_or(ng_value_t value, ng_quad_t default_value) {
	NG_ASSERT(value.type == NGNull || value.type == NGQuad);
	if (value.type != NGQuad)
		return default_value;
	return *value.value.quad;
}

static ng_dictionary_t *ng_dict(ng_value_t value) {
	NG_ASSERT(value.type == NGNull || value.type == NGDictionary);
	if (value.type != NGDictionary)
		return 0;
	return value.value.dictionary;
}

static dink_func_closure_t *ng_func(ng_value_t value) {
	if (value.type != NGClosure)
		return 0;
	return value.value.function;
}

// static int ng_nat_func(ng_value_t value) {
//   if(value.type != NGNatFunction) return -1;
//   return value.value.integer;
// }

static void *ng_ptr(ng_value_t value) {
	NG_ASSERT(value.type == NGNull || value.type == NGNatPtr);
	if (value.type != NGNatPtr)
		return 0;
	return value.value.nat_ptr;
}

// static ng_value_t* ng_ref(ng_value_t value) {
//   NG_ASSERT(value.type == NGNull || value.type == NGReference);
//   if(value.type != NGReference) return 0;
//   return value.value.ref_value.value;
// }

// Slots are stable, like Dinky::Table: ng_dict_rm leaves a dead slot (tombstone) instead of
// swap-removing, so a key can be deleted while the dictionary is being iterated.
static uint32_t ng_dict_slots(ng_dictionary_t *dict) {
	return dict ? (uint32_t)ng_shlenu(dict->map) : 0;
}

static uint8_t ng_dict_slot_live(ng_dictionary_t *dict, uint32_t index) {
	return index < ng_dict_slots(dict) && !dict->map[index].dead;
}

static void ng_dict_set(arena_t *arena, ng_dictionary_t *dict, ng_string_t key, ng_value_t value) {
	(void)arena;
	NG_ASSERT(dict);
	ng_map_t *t = ng_shgetp_null(dict->map, key);
	if (t) {
		t->value = value;
		if (t->dead) {
			t->dead = 0;
			dict->dead_count--;
		}
		return;
	}
	// the map stores the key by reference: a new key gets its own GC-owned copy (kept alive by the map entry)
	if (key.size) {
		uint8_t *copy = (uint8_t *)gc_alloc(GC_ATOMIC, key.size);
		memcpy(copy, key.data, key.size);
		key.data = copy;
	}
	ng_shput(dict->map, key, value);
	dict->map[ng_shlen(dict->map) - 1].dead = 0; // new entries are appended
}

static void ng_dict_rm(ng_dictionary_t *dict, ng_string_t key) {
	NG_ASSERT(dict);
	ng_map_t *t = ng_shgetp_null(dict->map, key);
	if (t && !t->dead) {
		t->dead = 1;
		t->value = (ng_value_t){0};
		dict->dead_count++;
	}
}

static void ng_dict_clear(ng_dictionary_t *dict) {
	NG_ASSERT(dict);
	ng_shfree(dict->map);
	dict->map = NULL;
	dict->dead_count = 0;
}

static ng_value_t ng_dict_get(ng_dictionary_t *dict, ng_string_t key) {
	if (!dict)
		return (ng_value_t){0};
	ng_map_t *t = ng_shgetp_null(dict->map, key);
	if (t == 0 || t->dead)
		return (ng_value_t){0};
	return t->value;
}

static ng_value_t *ng_dict_get_ref(ng_dictionary_t *dict, ng_string_t key) {
	if (!dict)
		return 0;
	ng_map_t *t = ng_shgetp_null(dict->map, key);
	if (t == 0 || t->dead)
		return 0;
	return &t->value;
}

static ng_value_t ng_dict_get_i(ng_dictionary_t *dict, uint32_t index) {
	if (!ng_dict_slot_live(dict, index))
		return (ng_value_t){0};
	return dict->map[index].value;
}

static ng_string_t ng_dict_get_key(ng_dictionary_t *dict, uint32_t index) {
	if (!ng_dict_slot_live(dict, index))
		return (ng_string_t){0, 0};
	return dict->map[index].key;
}

static ng_string_t ng_dict_str(ng_dictionary_t *dict, ng_string_t key) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGString) {
		return *value.value.string;
	}
	return (ng_string_t){0};
}

static ng_string_t ng_dict_str_or(ng_dictionary_t *dict, ng_string_t key, ng_string_t default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGString) {
		return *value.value.string;
	}
	return default_value;
}

static ng_array_t *ng_dict_arr(ng_dictionary_t *dict, ng_string_t key) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGArray) {
		return ng_arr(value);
	}
	return 0;
}

#if 0
static ng_array_t *ng_arr_arr(ng_array_t *arr, uint32_t index) {
  ng_value_t value = arr->data[index];
  if (value.type == NGArray) {
    return ng_arr(value);
  }
  return 0;
}
#endif

static ng_value_t ng_arr_resize(arena_t *arena, ng_value_t v_arr, uint32_t size, ng_value_t v) {
	NG_ASSERT(v_arr.type == NGArray);
	ng_array_t *old_arr = v_arr.value.array;

	ng_array_t *array = (ng_array_t *)gc_alloc(GC_SCAN, sizeof(ng_array_t));
	array->size = size;
	array->capacity = size;
	array->data = ng_values_alloc(size);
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

static int ng_dict_int(ng_dictionary_t *dict, ng_string_t key) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGInteger) {
		return value.value.integer;
	}
	return 0;
}

#if 0
static ng_array_t *ng_dict_get_arr(ng_dictionary_t *dict, ng_string_t key) {
  ng_value_t value = ng_dict_get(dict, key);
  if (value.type == NGArray) {
    return ng_arr(value);
  }
  return 0;
}
#endif

static float ng_dict_float(ng_dictionary_t *dict, ng_string_t key) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGFloat) {
		return value.value.fvalue;
	}
	return 0.0f;
}

static ng_dictionary_t *ng_dict_dict(ng_dictionary_t *dict, ng_string_t key) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGDictionary) {
		return ng_dict(value);
	}
	return 0;
}

static ng_point_t ng_dict_point_or(ng_dictionary_t *dict, ng_string_t key, ng_point_t default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGPoint) {
		return ng_pt(value);
	}
	return default_value;
}

static int ng_dict_dir_or(ng_dictionary_t *dict, ng_string_t key, int default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGString) {
		if (str_cequals(*value.value.string, "DIR_RIGHT")) {
			return 1;
		} else if (str_cequals(*value.value.string, "DIR_BACK")) {
			return 8;
		} else if (str_cequals(*value.value.string, "DIR_LEFT")) {
			return 2;
		} else if (str_cequals(*value.value.string, "DIR_FRONT")) {
			return 4;
		}
		return 1;
	}
	return default_value;
}

static ng_rect_t ng_dict_rect_or(ng_dictionary_t *dict, ng_string_t key, ng_rect_t default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGRect) {
		return ng_rt(value);
	}
	return default_value;
}

static ng_quad_t ng_dict_quad_or(ng_dictionary_t *dict, ng_string_t key, ng_quad_t default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	return ng_quad_or(value, default_value);
}

static int ng_dict_int_or(ng_dictionary_t *dict, ng_string_t key, int default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGNull) {
		return default_value;
	}
	return to_int(value);
}

static float ng_dict_float_or(ng_dictionary_t *dict, ng_string_t key, float default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type == NGNull) {
		return default_value;
	}
	return to_float(value);
}

static color_t ng_dict_color_or(ng_dictionary_t *dict, ng_string_t key, color_t default_value) {
	ng_value_t value = ng_dict_get(dict, key);
	if (value.type != NGString) {
		return default_value;
	}
	return str_parse_color(*value.value.string);
}

static uint8_t ng_dict_has_key(ng_dictionary_t *dict, ng_string_t key) {
	if (!dict)
		return 0;
	ng_map_t *t = ng_shgetp_null(dict->map, key);
	return t != 0 && !t->dead;
}

static ng_dict_iter_t ng_dict_iter(ng_dictionary_t *dict) {
	return (ng_dict_iter_t){dict, 0};
}

static uint8_t ng_dict_next(ng_dict_iter_t *iter, ng_string_t *key) {
	if (!iter->dictionary)
		return 0;
	uint32_t slots = ng_dict_slots(iter->dictionary);
	while (iter->index < slots && iter->dictionary->map[iter->index].dead)
		iter->index++;
	if (iter->index >= slots) {
		return 0;
	}
	*key = iter->dictionary->map[iter->index].key;
	iter->index++;
	return 1;
}

uint32_t ng_dict_count(ng_dictionary_t *dict) {
	if (!dict)
		return 0;
	return ng_dict_slots(dict) - dict->dead_count;
}

static int ng_equals(ng_value_t a, ng_value_t b) {
	if (a.type != b.type) {
		if (a.type == NGString && b.type == NGInteger) {
			if ((a.value.string->size == 1) && (ng_int(b) == a.value.string->data[0])) {
				return 1;
			}
		} else if (a.type == NGInteger && b.type == NGString) {
			if ((b.value.string->size == 1) && (ng_int(a) == b.value.string->data[0])) {
				return 1;
			}
		} else if (a.type == NGInteger && b.type == NGFloat) {
			if ((float)ng_int(a) == ng_flt(b)) {
				return 1;
			}
		} else if (a.type == NGFloat && b.type == NGInteger) {
			if (ng_flt(a) == (float)ng_int(b)) {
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
		if (a.type == NGInteger && b.type == NGFloat) {
			return to_float(a) == ng_flt(b) ? 1 : 0;
		} else if (a.type == NGFloat && b.type == NGInteger) {
			return ng_flt(a) == to_float(b) ? 1 : 0;
		} else {
			return 0;
		}
	}
	switch (a.type) {
	case NGNull:
		return 1;
	case NGInteger:
		return (a.value.integer == b.value.integer) ? 1 : 0;
	case NGFloat:
		if (a.value.fvalue == b.value.fvalue)
			return 1;
		double diff = fabs(a.value.fvalue - b.value.fvalue);
		return (diff < 0.0001) ? 1 : 0;
	case NGString:
		if (b.value.string->size != a.value.string->size)
			return 0;
		return memcmp(a.value.string->data, b.value.string->data, a.value.string->size) == 0 ? 1 : 0;
	case NGPoint:
		if (a.value.point.x != b.value.point.x)
			return 0;
		if (a.value.point.y != b.value.point.y)
			return 0;
		return 1;
	case NGDictionary:
		return a.value.dictionary == b.value.dictionary ? 1 : 0;
	case NGArray:
		return a.value.array == b.value.array ? 1 : 0;
	case NGClosure:
		return a.value.function == b.value.function ? 1 : 0;
	case NGNatFunction:
		return a.value.integer == b.value.integer ? 1 : 0;
	case NGNatPtr:
		return a.value.nat_ptr == b.value.nat_ptr ? 1 : 0;
	default:
		return 0;
	}
}

static int ng_lower(ng_value_t a, ng_value_t b) {
	if (a.type != b.type) {
		if (a.type == NGInteger && b.type == NGFloat) {
			return to_float(a) < ng_flt(b) ? 1 : 0;
		} else if (a.type == NGFloat && b.type == NGInteger) {
			return ng_flt(a) < to_float(b) ? 1 : 0;
		} else {
			return 0;
		}
	}
	switch (a.type) {
	case NGInteger:
		return (a.value.integer < b.value.integer) ? 1 : 0;
	case NGFloat:
		return a.value.fvalue < b.value.fvalue ? 1 : 0;
	case NGString: {
		int32_t diff = (int32_t)a.value.string->size - (int32_t)b.value.string->size;
		if (diff != 0) {
			return diff;
		}
		return memcmp(a.value.string->data, b.value.string->data, a.value.string->size);
	}
	default:
		return 0;
	}
}

static int ng_lower_or_equals(ng_value_t a, ng_value_t b) {
	if (a.type != b.type) {
		if (a.type == NGInteger && b.type == NGFloat) {
			return to_float(a) <= ng_flt(b) ? 1 : 0;
		} else if (a.type == NGFloat && b.type == NGInteger) {
			return ng_flt(a) <= to_float(b) ? 1 : 0;
		} else {
			return 0;
		}
	}
	switch (a.type) {
	case NGInteger:
		return (a.value.integer <= b.value.integer) ? 1 : 0;
	case NGFloat:
		return a.value.fvalue <= b.value.fvalue ? 1 : 0;
	default:
		return 0;
	}
}

static int ng_greater_or_equals(ng_value_t a, ng_value_t b) {
	if (a.type != b.type) {
		if (a.type == NGInteger && b.type == NGFloat) {
			return to_float(a) >= ng_flt(b) ? 1 : 0;
		} else if (a.type == NGFloat && b.type == NGInteger) {
			return ng_flt(a) >= to_float(b) ? 1 : 0;
		} else {
			return 0;
		}
	}
	switch (a.type) {
	case NGInteger:
		return (a.value.integer >= b.value.integer) ? 1 : 0;
	case NGFloat:
		return a.value.fvalue >= b.value.fvalue ? 1 : 0;
	default:
		return 0;
	}
}

static int ng_greater(ng_value_t a, ng_value_t b) {
	if (a.type != b.type) {
		if (a.type == NGInteger && b.type == NGFloat) {
			return to_float(a) > ng_flt(b) ? 1 : 0;
		} else if (a.type == NGFloat && b.type == NGInteger) {
			return ng_flt(a) > to_float(b) ? 1 : 0;
		} else {
			return 0;
		}
	}
	switch (a.type) {
	case NGInteger:
		return (a.value.integer > b.value.integer) ? 1 : 0;
	case NGFloat:
		return a.value.fvalue > b.value.fvalue ? 1 : 0;
	default:
		return 0;
	}
}

// TODO: rename it ng_closure()
static ng_value_t ng_function(dink_func_closure_t *func) {
	NG_ASSERT(func && "Function must not be NULL");
	ng_value_t new_value;
	new_value.type = NGClosure;
	new_value.value.function = func;
	return new_value;
}

static ng_value_t ng_nat_function(int nat_func) {
	NG_ASSERT(nat_func >= 0 && "Native function must not be NULL");
	ng_value_t new_value;
	new_value.type = NGNatFunction;
	new_value.value.integer = nat_func;
	return new_value;
}

static ng_value_t ng_pointer(void *ptr) {
	ng_value_t new_value;
	new_value.type = NGNatPtr;
	new_value.value.nat_ptr = ptr;
	return new_value;
}

static ng_value_t ng_reference(ng_value_t *value) {
	ng_value_t new_value;
	new_value.type = NGReference;
	new_value.value.ref_value = value;
	return new_value;
}

static uint8_t is_numeric(ng_value_type_t type) {
	return type == NGFloat || type == NGInteger;
}

static int arr_find_value_index(ng_value_t array, ng_value_t value) {
	if (array.type != NGArray)
		return -1;
	ng_array_t *arr = ng_arr(array);
	for (int i = 0; i < arr->size; i++) {
		if (ng_equals(arr->data[i], value)) {
			return i;
		}
	}
	return -1;
}

static uint64_t ng_hash(ng_value_t value, uint8_t depth) {
	static const uint64_t HASH_NULL_SEED = 0xF0DC82D3CCD3A1B6ULL;
	static const uint64_t HASH_INT_MULT = 0xC67ADCE19642327BULL;
	static const uint64_t HASH_EMPTY_TABLE = 0xDE9E5FF32E3E379FULL;
	static const uint64_t HASH_SIZE_MULT = 0x85659CADDD22FA0CULL;
	static const uint64_t HASH_TYPE_MULT = 0xA409DD68B50AE052ULL;

	switch (value.type) {
	case NGNull:
		return HASH_NULL_SEED;
	case NGInteger: {
		int32_t val = value.value.integer;
		return (uint64_t)(val)*HASH_INT_MULT;
	}
	case NGFloat: {
		float f = value.value.fvalue * 1.42176639e+19f;
		int64_t offset = 0;

		if (f >= 9.22337204e+18f) {
			f -= 9.22337204e+18f;
			if (f < 9.22337204e+18f) {
				offset = INT64_MIN;
			}
		}
		return (int64_t)(f) + offset;
	}

	case NGPoint: {
		float f = (value.value.point.x * 8.33716896e+18f) +
				  (value.value.point.y * 1.06856829e+19f);
		int64_t offset = 0;

		if (f >= 9.22337204e+18f) {
			f -= 9.22337204e+18f;
			if (f < 9.22337204e+18f) {
				offset = INT64_MIN;
			}
		}
		return (int64_t)(f) + offset;
	}

	case NGString:
		return str_hash(ng_str(value));

	case NGArray: {
		ng_array_t *array = value.value.array;
		if (!array) {
			return HASH_SIZE_MULT;
		}

		uint64_t result = (uint64_t)(array->size) * HASH_SIZE_MULT;

		if (depth <= 10) {
			ng_value_t elem_val = {0};
			int32_t current_depth = depth;
			for (uint32_t i = 0; i < array->size; i++) {
				current_depth++;
				elem_val = array->data[i];
				result += ng_hash(elem_val, current_depth);
			}
		}
		return result;
	}

	case NGDictionary: {
		ng_dictionary_t *table = value.value.dictionary;
		if (!table) {
			return HASH_EMPTY_TABLE;
		}

		uint64_t result = (uint64_t)ng_dict_count(table) * HASH_SIZE_MULT;

		if (depth <= 10) {
			int32_t current_depth = depth;
			for (uint32_t i = 0; i < ng_dict_slots(table); i++) {
				if (table->map[i].dead)
					continue;
				current_depth++;
				ng_map_t *elem_val = &table->map[i];
				uint64_t key_hash = str_hash(elem_val->key);
				result = (result + key_hash) * ng_hash(elem_val->value, current_depth);
			}
		}
		return result;
	}

	default:
		return (uint64_t)(value.type) * HASH_TYPE_MULT;
	}
}

static float to_float(ng_value_t value) {
	switch (value.type) {
	case NGNull:
		return 0.f;
	case NGFloat:
		return ng_flt(value);
	case NGInteger:
		return (float)ng_int(value);
	default:
		NG_ASSERT(0 && "Invalid type for to_float");
		return 0.0f;
	}
}

static int to_int(ng_value_t value) {
	switch (value.type) {
	case NGNull:
		return 0;
	case NGFloat:
		return (int)ng_flt(value);
	case NGInteger:
		return ng_int(value);
	case NGNatPtr:
		return (int)(intptr_t)ng_ptr(value);
	default:
		fprintf(stderr, "Invalid type for to_int: %d\n", value.type);
		NG_ASSERT(0 && "Invalid type for to_int");
		return 0;
	}
}

static ng_point_t to_point(ng_value_t value) {
	switch (value.type) {
	case NGNull:
		return (ng_point_t){0.f, 0.f};
	case NGFloat:
		return (ng_point_t){to_float(value), to_float(value)};
	case NGInteger:
		return (ng_point_t){to_float(value), to_float(value)};
	case NGPoint:
		return ng_pt(value);
	default:
		NG_ASSERT(0 && "Invalid type for to_point");
		return (ng_point_t){0.f, 0.f};
	}
}

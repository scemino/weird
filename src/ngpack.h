enum {
	NG_MAX_STRINGS = 65535,
};

typedef struct _ng_pack {
	arena_t *arena;
	uint8_t *data;
	size_t length;
	uint8_t *current;
	ng_string_t* string_list;
} _ng_pack;

enum _ng_pack_value {
	NG_PACK_NONE = 1,
	NG_PACK_DICTIONARY = 2,
	NG_PACK_ARRAY = 3,
	NG_PACK_STRING = 4,
	NG_PACK_INTEGER = 5,
	NG_PACK_FLOAT = 6,
	NG_PACK_OFFSETS = 7,
	NG_PACK_DATA_MARKER = 8,
	NG_PACK_POINT = 9,
	NG_PACK_RECT = 10,
	NG_PACK_QUAD = 11,
};

typedef struct ng_pack_iter {
	int pack_index;
	int file_index;
} ng_pack_iter;

// initialize packs from a given directory.
static void ng_packs_init(arena_t *arena, ng_string_t pack_dir);
static ng_pack_file_info ng_packs_entry(ng_string_t entry);
// read data from the given entry of a set of packs.
static ng_pack_data ng_packs_read(arena_t *arena, ng_string_t entry);
static ng_pack_data ng_packs_read_buf(ng_string_t entry, ng_pack_data buffer);
static ng_pack_data ng_packs_read_yack(arena_t *arena, ng_string_t entry);
static ng_pack_data ng_packs_read_yack_buf(ng_string_t entry, ng_pack_data buffer);
// read data as a json value from the given entry from a set of packs.
static ng_value_t ng_packs_read_dict(ng_string_t entry);
static ng_value_t ng_packs_read_dict_buf(ng_string_t entry, ng_pack_data buffer);

static ng_pack_data ng_packs_read_raw_buf(ng_string_t entry, ng_pack_data buffer);
#if 0
static ng_pack_data ng_packs_read_raw(arena_t *arena, ng_string_t entry);
static void ng_packs_uninit(void);
static ng_pack_iter ng_packs_iter(void);
static char* ng_packs_next(ng_pack_iter* iter);
#endif

#ifdef _WIN32
#define PACK_FILE_LOCK(f) _lock_file(f)
#define PACK_FILE_UNLOCK(f) _unlock_file(f)
#else
#define PACK_FILE_LOCK(f) flockfile(f)
#define PACK_FILE_UNLOCK(f) funlockfile(f)
#endif

static _ng_pack ng_pack_intern_init(arena_t *arena, uint8_t *data, size_t length) {
	uint32_t signature;
	memcpy(&signature, data, sizeof signature);
	NG_ASSERT(signature == 0x04030201);
	_ng_pack pack = (_ng_pack){
		.data = (uint8_t *)data,
		.length = length,
		.arena = arena,
		.current = (uint8_t *)data + 12};

	uint8_t *beg = (uint8_t *)pack.data;
	data += sizeof(uint32_t); // skip signature
	uint32_t strings_marker;  // read stringlist marker
	memcpy(&strings_marker, data, sizeof strings_marker);
	NG_ASSERT(strings_marker == 1);
	data += sizeof(uint32_t);
	uint32_t string_list_offset;
	memcpy(&string_list_offset, data, sizeof string_list_offset);
	data = beg + string_list_offset;
	uint32_t str_addr;

	// read string list
	NG_ASSERT(data[0] == NG_PACK_OFFSETS);
	data++;
	memcpy(&str_addr, data, sizeof str_addr);
	while (str_addr != 0xFFFFFFFF) {
		NG_ASSERT(ng_arrlen(pack.string_list) < NG_MAX_STRINGS);
		ng_arrput(pack.string_list, NG_STRING((char *)(beg + str_addr)));
		data += 4;
		memcpy(&str_addr, data, sizeof str_addr);
	}
	return pack;
}

static ng_string_t _ng_pack_read_str(_ng_pack *pack) {
	uint16_t index;
	memcpy(&index, pack->current, sizeof index);
	pack->current += 2;
	NG_ASSERT(index < ng_arrlen(pack->string_list));
	return pack->string_list[index];
}

static ng_value_t _ng_read_dict(_ng_pack *pack);
static ng_value_t _ng_read_array(_ng_pack *pack);

static ng_value_t ng_pack_read_value(_ng_pack *pack) {
	uint8_t type = *pack->current;
	switch (type) {
	case NG_PACK_NONE:
		pack->current++;
		return ng_null();
	case NG_PACK_DICTIONARY:
		return _ng_read_dict(pack);
	case NG_PACK_ARRAY:
		return _ng_read_array(pack);
	case NG_PACK_POINT: {
		pack->current++;
		ng_string_t str = _ng_pack_read_str(pack);
		ng_point_t p = str_parse_point(str);
		return ng_point(p.x, p.y);
	}
	case NG_PACK_RECT: {
		pack->current++;
		ng_string_t str = _ng_pack_read_str(pack);
		ng_rect_t r = str_parse_rect(str);
		return ng_rect(pack->arena, r);
	}
	case NG_PACK_QUAD: {
		pack->current++;
		ng_string_t str = _ng_pack_read_str(pack);
		ng_quad_t q = str_parse_quad(str);
		return ng_quad(pack->arena, q);
	}
	case NG_PACK_STRING:
		pack->current++;
		ng_string_t str = _ng_pack_read_str(pack);
		return ng_string(pack->arena, str.data, str.size);
	case NG_PACK_INTEGER:
		pack->current++;
		return ng_integer((int)atol((char *)_ng_pack_read_str(pack).data));
	case NG_PACK_FLOAT:
		pack->current++;
		return ng_float(atof((char *)_ng_pack_read_str(pack).data));
	default:
		NG_ASSERT(0 && "unknown pack value type");
	}
}

static ng_value_t _ng_read_dict(_ng_pack *pack) {
	ng_value_t value = ng_dictionary(pack->arena);
	ng_dictionary_t *dict = ng_dict(value);
	uint8_t type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_DICTIONARY);
	uint32_t numItems;
	memcpy(&numItems, pack->current, sizeof numItems);
	pack->current += 4;
	for (uint32_t i = 0; i < numItems; i++) {
		ng_string_t key = _ng_pack_read_str(pack);
		ng_value_t v = ng_pack_read_value(pack);
		ng_dict_set(pack->arena, dict, key, v);
	}
	type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_DICTIONARY);
	return value;
}

static ng_value_t _ng_read_array(_ng_pack *pack) {
	ng_value_t value = ng_array(pack->arena);
	ng_array_t *arr = ng_arr(value);
	uint8_t type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_ARRAY);
	uint32_t numItems;
	memcpy(&numItems, pack->current, sizeof numItems);
	pack->current += 4;
	for (uint32_t i = 0; i < numItems; i++) {
		ng_value_t v = ng_pack_read_value(pack);
		ng_arr_append(pack->arena, arr, v);
	}
	type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_ARRAY);
	return value;
}

// static void ng_pack_list(ng_pack* pack) {
// 	uint32_t count = ng_shlenu(pack->files);
// 	for (uint32_t i = 0; i < count; i++) {
// 		ng_string_t key = pack->files[i].key;
// 		ng_pack_file_info info = pack->files[i].value;
// 		fprintf(stdout, "'%.*s' -> (%u, %u)\n", (int)key.size, key.data, info.offset, info.len);
// 	}
// }

// initialize a pack from the path of the pack to read.
static void _ng_pack_init(arena_t *arena, ng_string_t path, ng_pack *pack) {
	uint32_t offset = 0;
	uint32_t len = 0;

	char p[256];
	memcpy(p, path.data, path.size);
	p[path.size] = '\0';

	printf("Opening pack file: %s\n", p);
	pack->file = fopen(p, "rb");

	fread(&offset, sizeof(uint32_t), 1, pack->file);
	fread(&len, sizeof(uint32_t), 1, pack->file);
	fseek(pack->file, offset, SEEK_SET);

	uint8_t *data;
	PHASE(p, {
		pack->arena = state->temp_arena;
		data = ARENA_ALLOC_ARRAY(state->temp_arena, uint8_t, len);
		fread(data, 1, len, pack->file);
	});

	ng_pack_xor((void *)data, len);
	_ng_pack pack_intern = ng_pack_intern_init(state->temp_arena, data, len);
	ng_value_t j_pack = ng_pack_read_value(&pack_intern);
	ng_arrfree(pack_intern.string_list);
	ng_dictionary_t *j_pack_obj = ng_dict(j_pack);
	ng_array_t *j_files = ng_dict_arr(j_pack_obj, NG_STRING("files"));

	pack->files = 0;

	for (uint32_t i = 0; i < ng_arr_count(j_files); i++) {
		ng_dictionary_t *j_file = ng_arr_dict(j_files, i);
		NG_ASSERT(j_file);
		ng_string_t filename = str_copy(arena, ng_dict_str(j_file, NG_STRING("filename")));
		uint32_t offset = (uint32_t)ng_dict_int(j_file, NG_STRING("offset"));
		uint32_t size = (uint32_t)ng_dict_int(j_file, NG_STRING("size"));
		ng_pack_file_info info = {.offset = offset, .len = size};
		ng_string_t filename_lower = str_to_lower(arena, filename);
		ng_shput(pack->files, filename_lower, info);
	}

	arena_reset(state->temp_arena);
}

#if 0
static void _ng_pack_uninit(ng_pack *pack) {
  ng_shfree(pack->files);
  fclose(pack->file);
}
#endif

static void _ng_packs_add(arena_t *arena, ng_string_t path) {
	NG_ASSERT(ng_packs.num_packs < NG_MAX_PACKS);
	ng_pack pack;
	_ng_pack_init(arena, path, &pack);
	ng_packs.packs[ng_packs.num_packs] = pack;
	ng_packs.packs[ng_packs.num_packs++].arena = arena;
}

// Lowercases an entry name into a caller buffer, so lookups don't allocate from an arena
// (and can run on any thread). A name that doesn't fit yields an empty (never found) key.
static ng_string_t ng_pack_lower(uint8_t *buf, uint32_t cap, ng_string_t entry) {
	if (entry.size > cap)
		return (ng_string_t){0, 0};
	for (uint32_t i = 0; i < entry.size; i++) {
		uint8_t c = entry.data[i];
		buf[i] = (c >= 'A' && c <= 'Z') ? (uint8_t)(c + 32) : c;
	}
	return (ng_string_t){buf, entry.size};
}

// PUBLIC implementations
static ng_pack_data ng_pack_read(ng_pack *pack, ng_string_t entry, ng_pack_data buf) {
	uint8_t lower_buf[1024];
	ng_string_t lower_entry = ng_pack_lower(lower_buf, sizeof(lower_buf), entry);
	ptrdiff_t index = ng_shgeti(pack->files, lower_entry);
	if (index == -1)
		return (ng_pack_data){0, 0};
	ng_pack_file_info info = pack->files[index].value;
	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	ng_pack_xor((void *)buf.data, info.len);
	return (ng_pack_data){buf.data, info.len};
}

static ng_pack_data ng_pack_read_raw(ng_pack *pack, ng_string_t entry, ng_pack_data buf) {
	// Called from the FMOD thread: must not allocate from the (non thread-safe) arenas.
	uint8_t lower_buf[1024];
	if (entry.size > sizeof(lower_buf))
		return (ng_pack_data){NULL, 0};
	for (uint32_t i = 0; i < entry.size; i++) {
		uint8_t c = entry.data[i];
		lower_buf[i] = (c >= 'A' && c <= 'Z') ? (uint8_t)(c + 32) : c;
	}
	ng_string_t lower_entry = {.data = lower_buf, .size = entry.size};
	ng_pack_file_info info = ng_shget(pack->files, lower_entry);
	if (info.offset == 0 && info.len == 0)
		return (ng_pack_data){NULL, 0};

	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	return (ng_pack_data){buf.data, info.len};
}

static ng_pack_data ng_pack_read_yack(ng_pack *pack, ng_string_t entry, ng_pack_data buf) {
	uint8_t lower_buf[1024];
	ng_string_t lower_entry = ng_pack_lower(lower_buf, sizeof(lower_buf), entry);
	ng_pack_file_info info = ng_shget(pack->files, lower_entry);
	if (info.offset == 0 && info.len == 0)
		return (ng_pack_data){0, 0};

	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	ng_pack_xor_yack((void *)buf.data, info.len, entry);
	return (ng_pack_data){buf.data, info.len};
}

static ng_value_t ng_pack_read_dict(ng_pack *pack, ng_string_t entry, ng_pack_data buf) {
	uint8_t lower_buf[1024];
	ng_string_t lower_entry = ng_pack_lower(lower_buf, sizeof(lower_buf), entry);
	ng_pack_file_info info = ng_shget(pack->files, lower_entry);
	if (info.offset == 0 && info.len == 0)
		return ng_null();

	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	ng_pack_xor((void *)buf.data, info.len);

	_ng_pack pack_intern = ng_pack_intern_init(pack->arena, (void *)buf.data, info.len);
	ng_value_t jPack = ng_pack_read_value(&pack_intern);
	ng_arrfree(pack_intern.string_list);

	return jPack;
}

static ng_value_t ng_pack_read_dict_from_data(ng_pack_data data) {
	_ng_pack pack_intern = ng_pack_intern_init(state->arena, (void *)data.data, data.size);
	ng_value_t jPack = ng_pack_read_value(&pack_intern);
	ng_arrfree(pack_intern.string_list);

	return jPack;
}

static void ng_packs_init(arena_t *arena, ng_string_t pack_path) {
	ng_packs.num_packs = 0;
	ng_packs.arena = arena;
	// uint64_t pos = arena_pos(arena);
	char path[256];
	uint32_t len = NG_MIN(255, pack_path.size);
	memcpy(path, (char *)pack_path.data, len);
	path[len] = '\0';
	dir_t *dir = dir_open(path);
	dir_entry_t *entry;
	while ((entry = dir_read(dir))) {
		if (dir_is_file(entry)) {
			ng_string_t dir_n = NG_STRING(dir_name(entry));
			ng_string_t ext = get_filename_ext(dir_n);
			if (str_cequals((ng_string_t){ext.data, NG_MIN(7, ext.size)}, ".ggpack")) {
				ng_string_t str = str_format(arena, "%s/%.*s", path, (int)dir_n.size, dir_n.data);
				PHASE(dir_n.data, _ng_packs_add(arena, str));
			}
		}
	}
	dir_close(dir);
	// arena_restore(arena, pos);
}

#if 0
static void ng_packs_uninit(void) {
  for (int i = 0; i < ng_packs.num_packs; i++) {
    ng_pack *pack = &ng_packs.packs[i];
    _ng_pack_uninit(pack);
  }
}
#endif

static ng_pack_file_info ng_packs_entry(ng_string_t entry) {
	// Can be called from the FMOD thread: must not allocate from the (non thread-safe) arenas.
	uint8_t lower_buf[1024];
	if (entry.size > sizeof(lower_buf))
		return (ng_pack_file_info){0};
	for (uint32_t i = 0; i < entry.size; i++) {
		uint8_t c = entry.data[i];
		lower_buf[i] = (c >= 'A' && c <= 'Z') ? (uint8_t)(c + 32) : c;
	}
	ng_string_t lower_entry = {.data = lower_buf, .size = entry.size};
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack *pack = &ng_packs.packs[i];
		ptrdiff_t index = ng_shgeti(pack->files, lower_entry);
		if (index != -1) {
			ng_pack_file_info info = pack->files[index].value;
			return info;
		}
	}
	return (ng_pack_file_info){0};
}

static uint8_t ng_packs_has_entry(ng_string_t entry) {
	return ng_packs_entry(entry).len != 0;
}

#if 0
static ng_pack_iter ng_packs_iter(void) {
  return (ng_pack_iter){0};
}

static uint8_t ng_packs_next(ng_pack_iter* iter, ng_string_t* key) {
  if(iter->pack_index >= ng_packs.num_packs)
    return 0;

  ng_pack *pack = &ng_packs.packs[iter->pack_index];
  if(iter->file_index == ng_shlenu(pack->files)) {
    iter->pack_index++;
    iter->file_index = 0;
    return ng_packs_next(iter, key);
  }

  *key = pack->files[iter->file_index++].key;
  return 1;
}
#endif

static ng_pack_data ng_packs_read(arena_t *arena, ng_string_t entry) {
	ng_pack_file_info info = ng_packs_entry(entry);
	ng_pack_data data = (ng_pack_data){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
	return ng_packs_read_buf(entry, data);
}

static ng_pack_data ng_packs_read_buf(ng_string_t entry, ng_pack_data buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack *pack = &ng_packs.packs[i];
		ng_pack_data data = ng_pack_read(pack, entry, buf);
		if (data.data)
			return data;
	}
	return (ng_pack_data){.data = 0, .size = 0};
}

#if 0
static ng_pack_data ng_packs_read_raw(arena_t *arena, ng_string_t entry) {
	ng_pack_file_info info = ng_packs_entry(entry);
	ng_pack_data data = (ng_pack_data){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
	return ng_packs_read_raw_buf(entry, data);
}
#endif

static ng_pack_data ng_packs_read_raw_buf(ng_string_t entry, ng_pack_data buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack *pack = &ng_packs.packs[i];
		ng_pack_data data = ng_pack_read_raw(pack, entry, buf);
		if (data.data)
			return data;
	}
	return (ng_pack_data){.data = 0, .size = 0};
}

static ng_pack_data ng_packs_read_yack(arena_t *arena, ng_string_t entry) {
	ng_pack_file_info info = ng_packs_entry(entry);
	ng_pack_data data = (ng_pack_data){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
	return ng_packs_read_yack_buf(entry, data);
}

static ng_pack_data ng_packs_read_yack_buf(ng_string_t entry, ng_pack_data buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack *pack = &ng_packs.packs[i];
		ng_pack_data data = ng_pack_read_yack(pack, entry, buf);
		if (data.data)
			return data;
	}
	return (ng_pack_data){.data = 0, .size = 0};
}

static ng_value_t ng_packs_read_dict(ng_string_t entry) {
	ng_pack_file_info info = ng_packs_entry(entry);
	uint64_t temp_pos = arena_pos(state->temp_arena);
	ng_pack_data data = (ng_pack_data){.data = ARENA_ALLOC_ARRAY(state->temp_arena, uint8_t, info.len), .size = info.len};
	ng_value_t value = ng_packs_read_dict_buf(entry, data);
	arena_restore(state->temp_arena, temp_pos);
	return value;
}

static ng_value_t ng_packs_read_dict_buf(ng_string_t entry, ng_pack_data buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack *pack = &ng_packs.packs[i];
		ng_value_t value = ng_pack_read_dict(pack, entry, buf);
		if (value.type != NGNull)
			return value;
	}
	return ng_null();
}

#if 0
static ng_value_t ng_read_savedata(arena_t* arena, ng_pack_data data) {
  ng_decrypt_savefile_data(data.data, data.size);
  _ng_pack pack_intern = ng_pack_intern_init(arena, (void *)data.data, data.size);
  ng_value_t jPack = ng_pack_read_value(&pack_intern);
  return jPack;
}
#endif

enum {
	NG_MAX_STRINGS = 65535,
};

typedef struct ng_pack_reader_t {
	arena_t *arena;
	uint8_t *data;
	size_t length;
	uint8_t *current;
	ng_string_t* string_list;
} ng_pack_reader_t;

enum ng_pack_value_t {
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

typedef struct ng_pack_iter_t {
	int pack_index;
	int file_index;
} ng_pack_iter_t;

// initialize packs from a given directory.
static void ng_packs_init(arena_t *arena, ng_string_t pack_dir);
static ng_pack_file_info_t ng_packs_entry(ng_string_t entry);
// read data from the given entry of a set of packs.
static ng_pack_data_t ng_packs_read(arena_t *arena, ng_string_t entry);
static ng_pack_data_t ng_packs_read_buf(ng_string_t entry, ng_pack_data_t buffer);
static ng_pack_data_t ng_packs_read_yack(arena_t *arena, ng_string_t entry);
static ng_pack_data_t ng_packs_read_yack_buf(ng_string_t entry, ng_pack_data_t buffer);
// read data as a json value from the given entry from a set of packs.
static ng_value_t ng_packs_read_dict(ng_string_t entry);
static ng_value_t ng_packs_read_dict_buf(ng_string_t entry, ng_pack_data_t buffer);

static ng_pack_data_t ng_packs_read_raw_buf(ng_string_t entry, ng_pack_data_t buffer);
#if 0
static ng_pack_data_t ng_packs_read_raw(arena_t *arena, ng_string_t entry);
static void ng_packs_uninit(void);
static ng_pack_iter_t ng_packs_iter(void);
static char* ng_packs_next(ng_pack_iter_t* iter);
#endif

#ifdef _WIN32
#define PACK_FILE_LOCK(f) _lock_file(f)
#define PACK_FILE_UNLOCK(f) _unlock_file(f)
#else
#define PACK_FILE_LOCK(f) flockfile(f)
#define PACK_FILE_UNLOCK(f) funlockfile(f)
#endif

static ng_pack_reader_t ng_pack_intern_init(arena_t *arena, uint8_t *data, size_t length) {
	ng_pack_reader_t pack = (ng_pack_reader_t){
		.data = (uint8_t *)data,
		.length = length,
		.arena = arena,
		.current = (uint8_t *)data + NG_MIN((size_t)12, length)};

	if (length < 12) {
		return pack;
	}

	uint32_t signature;
	memcpy(&signature, data, sizeof signature);
	NG_ASSERT(signature == 0x04030201);
	if (signature != 0x04030201) {
		return pack;
	}

	uint8_t *beg = (uint8_t *)pack.data;
	uint8_t *end = beg + length;
	uint32_t strings_marker; // read stringlist marker
	memcpy(&strings_marker, data + 4, sizeof strings_marker);
	NG_ASSERT(strings_marker == 1);
	uint32_t string_list_offset;
	memcpy(&string_list_offset, data + 8, sizeof string_list_offset);

	if (strings_marker != 1 || string_list_offset >= length) {
		return pack;
	}

	uint8_t *p = beg + string_list_offset;
	if (p >= end || *p != NG_PACK_OFFSETS) {
		return pack;
	}
	p++;

	// read string list
	while (p + 4 <= end) {
		uint32_t str_addr;
		memcpy(&str_addr, p, sizeof str_addr);
		if (str_addr == 0xFFFFFFFF || str_addr >= length) {
			break;
		}
		if (ng_arrlen(pack.string_list) >= NG_MAX_STRINGS) {
			break;
		}
		// bounded strlen: the string must end inside the pack data
		uint32_t max_len = (uint32_t)(length - str_addr);
		uint32_t str_len = 0;
		while (str_len < max_len && beg[str_addr + str_len]) {
			str_len++;
		}
		ng_string_t entry_str = {beg + str_addr, str_len};
		ng_arrput(pack.string_list, entry_str);
		p += 4;
	}
	return pack;
}

static size_t _ng_pack_remaining(ng_pack_reader_t *pack) {
	size_t pos = (size_t)(pack->current - pack->data);
	return pos < pack->length ? pack->length - pos : 0;
}

static ng_string_t _ng_pack_read_str(ng_pack_reader_t *pack) {
	if (_ng_pack_remaining(pack) < sizeof(uint16_t)) {
		return NG_STR_EMPTY();
	}
	uint16_t index;
	memcpy(&index, pack->current, sizeof index);
	pack->current += 2;
	NG_ASSERT(index < ng_arrlen(pack->string_list));
	if (index >= ng_arrlen(pack->string_list)) {
		return NG_STR_EMPTY();
	}
	return pack->string_list[index];
}

static ng_value_t _ng_read_dict(ng_pack_reader_t *pack);
static ng_value_t _ng_read_array(ng_pack_reader_t *pack);

static ng_value_t ng_pack_read_value(ng_pack_reader_t *pack) {
	if (_ng_pack_remaining(pack) < 1) {
		return ng_null();
	}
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

static ng_value_t _ng_read_dict(ng_pack_reader_t *pack) {
	ng_value_t value = ng_dictionary(pack->arena);
	ng_dictionary_t *dict = ng_dict(value);
	if (_ng_pack_remaining(pack) < 1 + sizeof(uint32_t)) {
		return value;
	}
	uint8_t type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_DICTIONARY);
	uint32_t numItems;
	memcpy(&numItems, pack->current, sizeof numItems);
	pack->current += 4;
	for (uint32_t i = 0; i < numItems; i++) {
		if (_ng_pack_remaining(pack) < sizeof(uint16_t) + 1) {
			break;
		}
		ng_string_t key = _ng_pack_read_str(pack);
		ng_value_t v = ng_pack_read_value(pack);
		ng_dict_set(pack->arena, dict, key, v);
	}
	if (_ng_pack_remaining(pack) < 1) {
		return value;
	}
	type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_DICTIONARY);
	return value;
}

static ng_value_t _ng_read_array(ng_pack_reader_t *pack) {
	ng_value_t value = ng_array(pack->arena);
	ng_array_t *arr = ng_arr(value);
	if (_ng_pack_remaining(pack) < 1 + sizeof(uint32_t)) {
		return value;
	}
	uint8_t type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_ARRAY);
	uint32_t numItems;
	memcpy(&numItems, pack->current, sizeof numItems);
	pack->current += 4;
	for (uint32_t i = 0; i < numItems; i++) {
		if (_ng_pack_remaining(pack) < 1) {
			break;
		}
		ng_value_t v = ng_pack_read_value(pack);
		ng_arr_append(pack->arena, arr, v);
	}
	if (_ng_pack_remaining(pack) < 1) {
		return value;
	}
	type = *pack->current;
	pack->current++;
	NG_ASSERT(type == NG_PACK_ARRAY);
	return value;
}

// static void ng_pack_list(ng_pack_t* pack) {
// 	uint32_t count = ng_shlenu(pack->files);
// 	for (uint32_t i = 0; i < count; i++) {
// 		ng_string_t key = pack->files[i].key;
// 		ng_pack_file_info_t info = pack->files[i].value;
// 		fprintf(stdout, "'%.*s' -> (%u, %u)\n", (int)key.size, key.data, info.offset, info.len);
// 	}
// }

// initialize a pack from the path of the pack to read.
static uint8_t _ng_pack_init(arena_t *arena, ng_string_t path, ng_pack_t *pack) {
	uint32_t offset = 0;
	uint32_t len = 0;

	char p[256];
	uint32_t path_len = NG_MIN((uint32_t)sizeof(p) - 1, path.size);
	memcpy(p, path.data, path_len);
	p[path_len] = '\0';

	printf("Opening pack file: %s\n", p);
	pack->file = fopen(p, "rb");
	if (!pack->file) {
		fprintf(stderr, "Can't open pack file: %s\n", p);
		return 0;
	}

	if (fread(&offset, sizeof(uint32_t), 1, pack->file) != 1 ||
		fread(&len, sizeof(uint32_t), 1, pack->file) != 1 ||
		fseek(pack->file, offset, SEEK_SET) != 0) {
		fprintf(stderr, "Malformed pack file: %s\n", p);
		fclose(pack->file);
		pack->file = NULL;
		return 0;
	}

	uint8_t *data;
	PHASE(p, {
		pack->arena = state->temp_arena;
		data = ARENA_ALLOC_ARRAY(state->temp_arena, uint8_t, len);
		if (fread(data, 1, len, pack->file) != len) {
			fprintf(stderr, "Truncated pack file: %s\n", p);
			memset(data, 0, len);
		}
	});

	ng_pack_xor((void *)data, len);
	ng_pack_reader_t pack_intern = ng_pack_intern_init(state->temp_arena, data, len);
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
		ng_pack_file_info_t info = {.offset = offset, .len = size};
		ng_string_t filename_lower = str_to_lower(arena, filename);
		ng_shput(pack->files, filename_lower, info);
	}

	arena_reset(state->temp_arena);
	return 1;
}

#if 0
static void _ng_pack_uninit(ng_pack_t *pack) {
  ng_shfree(pack->files);
  fclose(pack->file);
}
#endif

static void _ng_packs_add(arena_t *arena, ng_string_t path) {
	NG_ASSERT(ng_packs.num_packs < NG_MAX_PACKS);
	ng_pack_t pack;
	if (!_ng_pack_init(arena, path, &pack)) {
		return;
	}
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
static ng_pack_data_t ng_pack_read(ng_pack_t *pack, ng_string_t entry, ng_pack_data_t buf) {
	uint8_t lower_buf[1024];
	ng_string_t lower_entry = ng_pack_lower(lower_buf, sizeof(lower_buf), entry);
	ptrdiff_t index = ng_shgeti(pack->files, lower_entry);
	if (index == -1)
		return (ng_pack_data_t){0, 0};
	ng_pack_file_info_t info = pack->files[index].value;
	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	ng_pack_xor((void *)buf.data, info.len);
	return (ng_pack_data_t){buf.data, info.len};
}

static ng_pack_data_t ng_pack_read_raw(ng_pack_t *pack, ng_string_t entry, ng_pack_data_t buf) {
	// Called from the FMOD thread: must not allocate from the (non thread-safe) arenas.
	uint8_t lower_buf[1024];
	if (entry.size > sizeof(lower_buf))
		return (ng_pack_data_t){NULL, 0};
	for (uint32_t i = 0; i < entry.size; i++) {
		uint8_t c = entry.data[i];
		lower_buf[i] = (c >= 'A' && c <= 'Z') ? (uint8_t)(c + 32) : c;
	}
	ng_string_t lower_entry = {.data = lower_buf, .size = entry.size};
	ng_pack_file_info_t info = ng_shget(pack->files, lower_entry);
	if (info.offset == 0 && info.len == 0)
		return (ng_pack_data_t){NULL, 0};

	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	return (ng_pack_data_t){buf.data, info.len};
}

static ng_pack_data_t ng_pack_read_yack(ng_pack_t *pack, ng_string_t entry, ng_pack_data_t buf) {
	uint8_t lower_buf[1024];
	ng_string_t lower_entry = ng_pack_lower(lower_buf, sizeof(lower_buf), entry);
	ng_pack_file_info_t info = ng_shget(pack->files, lower_entry);
	if (info.offset == 0 && info.len == 0)
		return (ng_pack_data_t){0, 0};

	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	ng_pack_xor_yack((void *)buf.data, info.len, entry);
	return (ng_pack_data_t){buf.data, info.len};
}

static ng_value_t ng_pack_read_dict(ng_pack_t *pack, ng_string_t entry, ng_pack_data_t buf) {
	uint8_t lower_buf[1024];
	ng_string_t lower_entry = ng_pack_lower(lower_buf, sizeof(lower_buf), entry);
	ng_pack_file_info_t info = ng_shget(pack->files, lower_entry);
	if (info.offset == 0 && info.len == 0)
		return ng_null();

	PACK_FILE_LOCK(pack->file);
	fseek(pack->file, info.offset, SEEK_SET);
	NG_ASSERT(info.len <= buf.size);
	fread((void *)buf.data, 1, info.len, pack->file);
	PACK_FILE_UNLOCK(pack->file);
	ng_pack_xor((void *)buf.data, info.len);

	ng_pack_reader_t pack_intern = ng_pack_intern_init(pack->arena, (void *)buf.data, info.len);
	ng_value_t jPack = ng_pack_read_value(&pack_intern);
	ng_arrfree(pack_intern.string_list);

	return jPack;
}

static ng_value_t ng_pack_read_dict_from_data(ng_pack_data_t data) {
	ng_pack_reader_t pack_intern = ng_pack_intern_init(state->arena, (void *)data.data, data.size);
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
			ng_string_t ext = ng_path_ext(dir_n);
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
    ng_pack_t *pack = &ng_packs.packs[i];
    _ng_pack_uninit(pack);
  }
}
#endif

static ng_pack_file_info_t ng_packs_entry(ng_string_t entry) {
	// Can be called from the FMOD thread: must not allocate from the (non thread-safe) arenas.
	uint8_t lower_buf[1024];
	if (entry.size > sizeof(lower_buf))
		return (ng_pack_file_info_t){0};
	for (uint32_t i = 0; i < entry.size; i++) {
		uint8_t c = entry.data[i];
		lower_buf[i] = (c >= 'A' && c <= 'Z') ? (uint8_t)(c + 32) : c;
	}
	ng_string_t lower_entry = {.data = lower_buf, .size = entry.size};
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack_t *pack = &ng_packs.packs[i];
		ptrdiff_t index = ng_shgeti(pack->files, lower_entry);
		if (index != -1) {
			ng_pack_file_info_t info = pack->files[index].value;
			return info;
		}
	}
	return (ng_pack_file_info_t){0};
}

static uint8_t ng_packs_has_entry(ng_string_t entry) {
	return ng_packs_entry(entry).len != 0;
}

#if 0
static ng_pack_iter_t ng_packs_iter(void) {
  return (ng_pack_iter_t){0};
}

static uint8_t ng_packs_next(ng_pack_iter_t* iter, ng_string_t* key) {
  if(iter->pack_index >= ng_packs.num_packs)
    return 0;

  ng_pack_t *pack = &ng_packs.packs[iter->pack_index];
  if(iter->file_index == ng_shlenu(pack->files)) {
    iter->pack_index++;
    iter->file_index = 0;
    return ng_packs_next(iter, key);
  }

  *key = pack->files[iter->file_index++].key;
  return 1;
}
#endif

static ng_pack_data_t ng_packs_read(arena_t *arena, ng_string_t entry) {
	ng_pack_file_info_t info = ng_packs_entry(entry);
	ng_pack_data_t data = (ng_pack_data_t){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
	return ng_packs_read_buf(entry, data);
}

static ng_pack_data_t ng_packs_read_buf(ng_string_t entry, ng_pack_data_t buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack_t *pack = &ng_packs.packs[i];
		ng_pack_data_t data = ng_pack_read(pack, entry, buf);
		if (data.data)
			return data;
	}
	return (ng_pack_data_t){.data = 0, .size = 0};
}

#if 0
static ng_pack_data_t ng_packs_read_raw(arena_t *arena, ng_string_t entry) {
	ng_pack_file_info_t info = ng_packs_entry(entry);
	ng_pack_data_t data = (ng_pack_data_t){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
	return ng_packs_read_raw_buf(entry, data);
}
#endif

static ng_pack_data_t ng_packs_read_raw_buf(ng_string_t entry, ng_pack_data_t buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack_t *pack = &ng_packs.packs[i];
		ng_pack_data_t data = ng_pack_read_raw(pack, entry, buf);
		if (data.data)
			return data;
	}
	return (ng_pack_data_t){.data = 0, .size = 0};
}

static ng_pack_data_t ng_packs_read_yack(arena_t *arena, ng_string_t entry) {
	ng_pack_file_info_t info = ng_packs_entry(entry);
	ng_pack_data_t data = (ng_pack_data_t){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
	return ng_packs_read_yack_buf(entry, data);
}

static ng_pack_data_t ng_packs_read_yack_buf(ng_string_t entry, ng_pack_data_t buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack_t *pack = &ng_packs.packs[i];
		ng_pack_data_t data = ng_pack_read_yack(pack, entry, buf);
		if (data.data)
			return data;
	}
	return (ng_pack_data_t){.data = 0, .size = 0};
}

static ng_value_t ng_packs_read_dict(ng_string_t entry) {
	ng_pack_file_info_t info = ng_packs_entry(entry);
	uint64_t temp_pos = arena_pos(state->temp_arena);
	ng_pack_data_t data = (ng_pack_data_t){.data = ARENA_ALLOC_ARRAY(state->temp_arena, uint8_t, info.len), .size = info.len};
	ng_value_t value = ng_packs_read_dict_buf(entry, data);
	arena_restore(state->temp_arena, temp_pos);
	return value;
}

static ng_value_t ng_packs_read_dict_buf(ng_string_t entry, ng_pack_data_t buf) {
	for (int i = 0; i < ng_packs.num_packs; i++) {
		ng_pack_t *pack = &ng_packs.packs[i];
		ng_value_t value = ng_pack_read_dict(pack, entry, buf);
		if (value.type != NGNull)
			return value;
	}
	return ng_null();
}

#if 0
static ng_value_t ng_read_savedata(arena_t* arena, ng_pack_data_t data) {
  ng_decrypt_savefile_data(data.data, data.size);
  ng_pack_reader_t pack_intern = ng_pack_intern_init(arena, (void *)data.data, data.size);
  ng_value_t jPack = ng_pack_read_value(&pack_intern);
  return jPack;
}
#endif

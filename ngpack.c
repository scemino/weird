enum {
  NG_MAX_STRINGS = 20000,
};

typedef struct _ng_pack {
  arena_t *arena;
  uint8_t *data;
  size_t length;
  uint8_t *current;
  const char *string_list[NG_MAX_STRINGS];
  int num_strings;
} _ng_pack;

enum _ng_pack_value {
  NG_PACK_NONE = 1,
  NG_PACK_DICTIONARY = 2,
  NG_PACK_ARRAY = 3,
  NG_PACK_STRING = 4,
  NG_PACK_INTEGER = 5,
  NG_PACK_FLOAT = 6,
  NG_PACK_OFFSETS = 7,
  NG_PACK_VECTOR2D = 9,
  NG_PACK_VECTOR2DPAIR = 10,
  NG_PACK_VECTOR2DTRIPLET = 11,
};

static _ng_pack ng_pack_intern_init(arena_t *arena, void *data, size_t length) {
  ng_pack_xor((uint8_t *)data, length);
  uint32_t signature = *(uint32_t *)data;
  _ng_pack pack = (_ng_pack){.data = (uint8_t *)data,
                             .length = length,
                             .arena = arena,
                             .current = (uint8_t *)data + 12};
  NG_ASSERT(signature == 0x04030201);

  char *beg = (char *)pack.data;
  data = beg + sizeof(uint32_t) + sizeof(uint32_t); // skip stringlist marker
  uint32_t strListOff = *(uint32_t *)data;
  data = beg + strListOff + 1;
  uint32_t strAddr;

  // read string list
  while ((strAddr = *(uint32_t *)data) != 0xFFFFFFFF) {
    void *old = (char *)data + sizeof(uint32_t);
    data = beg + strAddr;
    NG_ASSERT(pack.num_strings < NG_MAX_STRINGS);
    pack.string_list[pack.num_strings++] = (const char *)data;
    data = old;
  }
  return pack;
}

static const char *_ng_pack_read_str(_ng_pack *pack) {
  uint16_t index = *(uint16_t *)pack->current;
  pack->current += 2;
  NG_ASSERT(index < pack->num_strings);
  return pack->string_list[index];
}

static ng_value_t *_ng_read_dict(_ng_pack *pack);
static ng_value_t *_ng_read_array(_ng_pack *pack);

static ng_value_t *ng_pack_read_value(_ng_pack *pack) {
  uint8_t type = *pack->current;
  switch (type) {
  case NG_PACK_NONE:
    pack->current++;
    return ng_null(pack->arena);
  case NG_PACK_DICTIONARY:
    return _ng_read_dict(pack);
  case NG_PACK_ARRAY:
    return _ng_read_array(pack);
  case NG_PACK_VECTOR2D:
  case NG_PACK_VECTOR2DPAIR:
  case NG_PACK_VECTOR2DTRIPLET:
  case NG_PACK_STRING:
    pack->current++;
    const char* str = _ng_pack_read_str(pack);
    // TODO: chnage this code to return ng_string with size
    return ng_string(pack->arena, (const uint8_t *)str, strlen(str)+1);
  case NG_PACK_INTEGER:
    pack->current++;
    return ng_integer(pack->arena, atol(_ng_pack_read_str(pack)));
  case NG_PACK_FLOAT:
    pack->current++;
    return ng_float(pack->arena, atof(_ng_pack_read_str(pack)));
  default:
    NG_ASSERT(0 && "unknown pack value type");
  }
}

static ng_value_t *_ng_read_dict(_ng_pack *pack) {
  ng_value_t *value = ng_dictionary(pack->arena);
  ng_dictionary_t *dict = ng_dict(value);
  uint8_t type = *pack->current;
  pack->current++;
  NG_ASSERT(type == NG_PACK_DICTIONARY);
  uint32_t numItems = *(uint32_t *)pack->current;
  pack->current += 4;
  for (uint32_t i = 0; i < numItems; i++) {
    const char *key = _ng_pack_read_str(pack);
    ng_value_t *value = ng_pack_read_value(pack);
    ng_dict_set(pack->arena, dict, key, value);
  }
  type = *pack->current;
  pack->current++;
  NG_ASSERT(type == NG_PACK_DICTIONARY);
  return value;
}

static ng_value_t *_ng_read_array(_ng_pack *pack) {
  ng_value_t *value = ng_array(pack->arena);
  ng_array_t *arr = ng_arr(value);
  uint8_t type = *pack->current;
  pack->current++;
  NG_ASSERT(type == NG_PACK_ARRAY);
  uint32_t numItems = *(uint32_t *)pack->current;
  pack->current += 4;
  for (uint32_t i = 0; i < numItems; i++) {
    ng_arr_append(pack->arena, arr, ng_pack_read_value(pack));
  }
  type = *pack->current;
  pack->current++;
  NG_ASSERT(type == NG_PACK_ARRAY);
  return value;
}

// static void ng_pack_list(ng_pack* pack) {
//     map_iter_t iter = map_iter(pack->files);
//     const char *key;
//     while ((key = map_next(&pack->files, &iter))) {
//         ng_pack_file_info* info = (ng_pack_file_info*)map_get(&pack->files,
//         key); printf("%s -> (%u, %u)\n", key, info->offset, info->len);
//     }
// }

// initialize a pack from the path of the pack to read.
static void _ng_pack_init(arena_t *arena, const char *path, ng_pack *pack) {
  uint32_t offset = 0;
  uint32_t len = 0;

  pack->file = fopen(path, "rb");
  fread(&offset, sizeof(uint32_t), 1, pack->file);
  fread(&len, sizeof(uint32_t), 1, pack->file);
  fseek(pack->file, offset, SEEK_SET);

  pack->arena = arena;
  uint8_t *data = ARENA_ALLOC_ARRAY(arena, uint8_t, len);
  fread(data, 1, len, pack->file);

  _ng_pack pack_intern = ng_pack_intern_init(arena, data, len);

  ng_value_t *jPack = ng_pack_read_value(&pack_intern);
  ng_dictionary_t *jPackObj = ng_dict(jPack);
  ng_array_t *jFiles = ng_dict_arr(jPackObj, "files");

  map_init(&pack->files);

  for (uint32_t i = 0; i < ng_arr_count(jFiles); i++) {
    ng_dictionary_t *jFile = ng_arr_dict(jFiles, i);
    ng_string_t filename = ng_dict_str(jFile, "filename");
    uint32_t offset = (uint32_t)ng_dict_int(jFile, "offset");
    uint32_t size = (uint32_t)ng_dict_int(jFile, "size");
    ng_pack_file_info info = {.offset = offset, .len = size};
    map_set(&pack->files, (char*)filename.data, info);
  }

  //ng_free_tracked(data);
}

static void _ng_pack_uninit(ng_pack *pack) {
  map_deinit(&pack->files);
  fclose(pack->file);
}

static void _ng_packs_add(arena_t *arena, const char *path, ng_packs *packs) {
  NG_ASSERT(packs->num_packs < NG_MAX_PACKS);
  ng_pack pack;
  _ng_pack_init(arena, path, &pack);
  packs->packs[packs->num_packs] = pack;
  packs->packs[packs->num_packs++].arena = arena;
}

// PUBLIC implementations
ng_pack_data ng_pack_read(ng_pack *pack, const char *entry, ng_pack_data buf) {
  ng_pack_file_info *info = (ng_pack_file_info *)map_get(&pack->files, entry);
  if (!info)
    return (ng_pack_data){NULL, 0};

  fseek(pack->file, info->offset, SEEK_SET);
  NG_ASSERT(info->len <= buf.size);
  fread((void *)buf.data, 1, info->len, pack->file);
  ng_pack_xor((void *)buf.data, info->len);
  return (ng_pack_data){buf.data, info->len};
}

ng_pack_data ng_pack_read_raw(ng_pack *pack, const char *entry,
                              ng_pack_data buf) {
  ng_pack_file_info *info = (ng_pack_file_info *)map_get(&pack->files, entry);
  if (!info)
    return (ng_pack_data){NULL, 0};

  fseek(pack->file, info->offset, SEEK_SET);
  NG_ASSERT(info->len <= buf.size);
  fread((void *)buf.data, 1, info->len, pack->file);
  return (ng_pack_data){buf.data, info->len};
}

ng_pack_data ng_pack_read_yack(ng_pack *pack, const char *entry,
                               ng_pack_data buf) {
  ng_pack_file_info *info = (ng_pack_file_info *)map_get(&pack->files, entry);
  if (!info)
    return (ng_pack_data){NULL, 0};

  fseek(pack->file, info->offset, SEEK_SET);
  NG_ASSERT(info->len <= buf.size);
  fread((void *)buf.data, 1, info->len, pack->file);
  ng_pack_xor_yack((void *)buf.data, info->len, entry);
  return (ng_pack_data){buf.data, info->len};
}

ng_value_t *ng_pack_read_dict(ng_pack *pack, const char *entry,
                              ng_pack_data buf) {
  ng_pack_file_info *info = (ng_pack_file_info *)map_get(&pack->files, entry);
  if (!info)
    return NULL;

  fseek(pack->file, info->offset, SEEK_SET);
  NG_ASSERT(info->len <= buf.size);
  fread((void *)buf.data, 1, info->len, pack->file);
  ng_pack_xor((void *)buf.data, info->len);
  ng_pack_xor((void *)buf.data, info->len);

  _ng_pack pack_intern = ng_pack_intern_init(pack->arena, (void *)buf.data, info->len);
  ng_value_t *jPack = ng_pack_read_value(&pack_intern);

  return jPack;
}

ng_packs *ng_packs_init(arena_t *arena, const char *pack_path) {
  ng_packs *packs = ARENA_ALLOC(arena, ng_packs);
  packs->num_packs = 0;
  dir_t *dir = dir_open(pack_path);
  dir_entry_t *entry;
  while ((entry = dir_read(dir))) {
    if (dir_is_file(entry)) {
      const char *dir_n = dir_name(entry);
      const char *ext = get_filename_ext(dir_n);
      if (strncmp(ext, ".ggpack", 7) == 0) {
        _ng_packs_add(arena, cstr_format("%s/%s", pack_path, dir_n), packs);
      }
    }
  }
  dir_close(dir);
  return packs;
}

void ng_packs_uninit(ng_packs *packs) {
  for (int i = 0; i < packs->num_packs; i++) {
    ng_pack *pack = &packs->packs[i];
    _ng_pack_uninit(pack);
  }
}

ng_pack_file_info ng_packs_entry(ng_packs *packs, const char *entry) {
  for (int i = 0; i < packs->num_packs; i++) {
    ng_pack *pack = &packs->packs[i];
    ng_pack_file_info *info = (ng_pack_file_info *)map_get(&pack->files, entry);
    if (info)
      return *info;
  }
  return (ng_pack_file_info){0};
}

ng_pack_data ng_packs_read(arena_t *arena, ng_packs* packs, const char* entry) {
  ng_pack_file_info info = ng_packs_entry(packs, entry);
  ng_pack_data data = (ng_pack_data){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
  return ng_packs_read_buf(packs, entry, data);
}

ng_pack_data ng_packs_read_buf(ng_packs *packs, const char *entry,
                           ng_pack_data buf) {
  for (int i = 0; i < packs->num_packs; i++) {
    ng_pack *pack = &packs->packs[i];
    ng_pack_data data = ng_pack_read(pack, entry, buf);
    if (data.data != NULL)
      return data;
  }
  return (ng_pack_data){.data = NULL, .size = 0};
}

ng_pack_data ng_packs_read_raw(ng_packs *packs, const char *entry,
                               ng_pack_data buf) {
  for (int i = 0; i < packs->num_packs; i++) {
    ng_pack *pack = &packs->packs[i];
    ng_pack_data data = ng_pack_read_raw(pack, entry, buf);
    if (data.data != NULL)
      return data;
  }
  return (ng_pack_data){.data = NULL, .size = 0};
}

ng_pack_data ng_packs_read_yack(arena_t *arena, ng_packs* packs, const char* entry) {
    ng_pack_file_info info = ng_packs_entry(packs, entry);
    ng_pack_data data = (ng_pack_data){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
    return ng_packs_read_yack_buf(packs, entry, data);
}

ng_pack_data ng_packs_read_yack_buf(ng_packs *packs, const char *entry,
                                ng_pack_data buf) {
  for (int i = 0; i < packs->num_packs; i++) {
    ng_pack *pack = &packs->packs[i];
    ng_pack_data data = ng_pack_read_yack(pack, entry, buf);
    if (data.data != NULL)
      return data;
  }
  return (ng_pack_data){.data = NULL, .size = 0};
}

ng_value_t *ng_packs_read_dict(arena_t *arena, ng_packs *packs, const char *entry) {
  ng_pack_file_info info = ng_packs_entry(packs, entry);
  ng_pack_data data = (ng_pack_data){.data = ARENA_ALLOC_ARRAY(arena, uint8_t, info.len), .size = info.len};
  return ng_packs_read_dict_buf(packs, entry, data);
}

ng_value_t *ng_packs_read_dict_buf(ng_packs *packs, const char *entry, ng_pack_data buf) {
  for (int i = 0; i < packs->num_packs; i++) {
    ng_pack *pack = &packs->packs[i];
    ng_value_t *value = ng_pack_read_dict(pack, entry, buf);
    if (value != NULL)
      return value;
  }
  return NULL;
}

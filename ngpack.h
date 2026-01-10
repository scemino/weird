enum {
    NG_MAX_PACKS = 12,
};

typedef struct ng_range {
    const void* ptr;
    size_t size;
} ng_range;

typedef struct ng_pack_data {
    uint8_t* data;
    uint32_t size;
} ng_pack_data;

typedef struct ng_pack_file_info {
    uint32_t offset;
    uint32_t len;
} ng_pack_file_info;

typedef struct map_ng_pack_file_info_t {
    char* key;
    ng_pack_file_info value;
} map_ng_pack_file_info_t;

typedef struct ng_pack {
    arena_t* arena;
    FILE* file;
    map_ng_pack_file_info_t* files;
} ng_pack;

// initialize packs from a given directory.
void ng_packs_init(arena_t *arena, const char* pack_dir);
void ng_packs_uninit(void);
ng_pack_file_info ng_packs_entry(const char* entry);
// read data from the given entry of a set of packs.
ng_pack_data ng_packs_read(arena_t *arena, const char* entry);
ng_pack_data ng_packs_read_buf(const char* entry, ng_pack_data buffer);
ng_pack_data ng_packs_read_raw(const char* entry, ng_pack_data buffer);
ng_pack_data ng_packs_read_yack(arena_t *arena, const char* entry);
ng_pack_data ng_packs_read_yack_buf(const char* entry, ng_pack_data buffer);
// read data as a json value from the given entry from a set of packs.
ng_value_t* ng_packs_read_dict(arena_t *arena, const char* entry);
ng_value_t* ng_packs_read_dict_buf(const char* entry, ng_pack_data buffer);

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

typedef map_t(ng_pack_file_info) map_ng_pack_file_info_t;

typedef struct ng_pack {
    arena_t* arena;
    FILE* file;
    map_ng_pack_file_info_t files;
} ng_pack;

typedef struct ng_packs {
    ng_pack packs[NG_MAX_PACKS];
    int num_packs;
} ng_packs;

// initialize packs from a given directory.
ng_packs *ng_packs_init(arena_t *arena, const char* pack_dir);
void ng_packs_uninit(ng_packs* packs);
ng_pack_file_info ng_packs_entry(ng_packs* packs, const char* entry);
// read data from the given entry of a set of packs.
ng_pack_data ng_packs_read(arena_t *arena, ng_packs* packs, const char* entry);
ng_pack_data ng_packs_read_buf(ng_packs* packs, const char* entry, ng_pack_data buffer);
ng_pack_data ng_packs_read_raw(ng_packs* packs, const char* entry, ng_pack_data buffer);
ng_pack_data ng_packs_read_yack(arena_t *arena, ng_packs* packs, const char* entry);
ng_pack_data ng_packs_read_yack_buf(ng_packs* packs, const char* entry, ng_pack_data buffer);
// read data as a json value from the given entry from a set of packs.
ng_value_t* ng_packs_read_dict(arena_t *arena, ng_packs* packs, const char* entry);
ng_value_t* ng_packs_read_dict_buf(ng_packs* packs, const char* entry, ng_pack_data buffer);

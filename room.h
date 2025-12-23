#define MAX_SPRITESHEETS        (8)
#define MAX_SPRITESHEET_IMAGES  (254)

typedef struct ng_ivec2 {
    int x;
    int y;
} ng_ivec2;

typedef struct ng_rect {
    struct ng_ivec2 pos;
    struct ng_ivec2 size;
} ng_rect;

typedef struct ng_spritesheet_image {
    ng_string_t name;
    struct ng_rect frame;
    struct ng_rect spriteSourceSize;
    struct ng_ivec2 sourceSize;
    // sg_image image;
    // sg_sampler smp;
} ng_spritesheet_image;

typedef struct ng_spritesheet_images {
    ng_spritesheet_image data[MAX_SPRITESHEET_IMAGES];
    uint8_t count;
} ng_spritesheet_images;

typedef struct ng_spritesheet {
    ng_spritesheet_images images;
    // sg_image image;
    // sg_sampler smp;
} ng_spritesheet;

typedef struct ng_spritesheets {
    ng_spritesheet data[MAX_SPRITESHEETS];
    uint8_t count;
} ng_spritesheets;

typedef struct ng_room {
    ng_string_t name;
    ng_spritesheets spritesheets;
    ng_ivec2 room_size;
    ng_ivec2 room_source_size;
} ng_room;

ng_room* ng_room_read(arena_t *arena, ng_packs *packs, ng_string_t room_name);

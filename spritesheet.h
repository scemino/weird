#define MAX_SPRITESHEET_IMAGES  (254)

typedef struct ng_ivec2 {
    int x;
    int y;
} ng_ivec2;

typedef struct ng_fvec2 {
    float x;
    float y;
} ng_fvec2;

typedef struct ng_rect {
    struct ng_ivec2 pos;
    struct ng_ivec2 size;
} ng_rect;

typedef struct ng_spritesheet_image {
    ng_string_t name;
    struct ng_rect frame;
    struct ng_rect spriteSourceSize;
    struct ng_ivec2 sourceSize;
} ng_spritesheet_image;

typedef struct ng_spritesheet_images {
    ng_spritesheet_image data[MAX_SPRITESHEET_IMAGES];
    uint8_t count;
} ng_spritesheet_images;

typedef struct ng_spritesheet {
    ng_spritesheet_images images;
    const char* name;
    sg_image image;
} ng_spritesheet;

ng_spritesheet * ng_read_spritesheet(ng_dictionary_t *j_spritesheet);
ng_spritesheet_image *ng_ss_get(ng_spritesheet* spritesheet, const char* name);
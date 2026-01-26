#define MAX_SPRITESHEETS        (120)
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
} ng_spritesheet_image;

typedef struct ng_spritesheet_images {
    ng_spritesheet_image data[MAX_SPRITESHEET_IMAGES];
    uint8_t count;
} ng_spritesheet_images;

typedef struct ng_spritesheet {
    ng_spritesheet_images images;
    const char* name;
    sg_view view;
} ng_spritesheet;

static struct ng_spritesheets {
    ng_spritesheet data[MAX_SPRITESHEETS];
    uint8_t count;
} ng_spritesheets;

static void _ng_read_spritesheet_size(ng_dictionary_t *j_frame, ng_ivec2 *vec) {
  vec->x = ng_dict_int(j_frame, "w");
  vec->y = ng_dict_int(j_frame, "h");
}

static void _ng_read_spritesheet_rect(ng_dictionary_t *j_frame, ng_rect *rect) {
  rect->size.x = ng_dict_int(j_frame, "w");
  rect->size.y = ng_dict_int(j_frame, "h");
  rect->pos.x = ng_dict_int(j_frame, "x");
  rect->pos.y = ng_dict_int(j_frame, "y");
}

static void _ng_spritesheet_read_image(ng_spritesheet_image *spritesheet, ng_dictionary_t *j_spritesheet) {
  ng_dictionary_t *j_frame = ng_dict_dict(j_spritesheet, "frame");
  _ng_read_spritesheet_rect(j_frame, &spritesheet->frame);
  ng_dictionary_t *j_spriteSourceSize = ng_dict_dict(j_spritesheet, "spriteSourceSize");
  _ng_read_spritesheet_rect(j_spriteSourceSize, &spritesheet->spriteSourceSize);
  ng_dictionary_t *j_sourceSize = ng_dict_dict(j_spritesheet, "sourceSize");
  _ng_read_spritesheet_size(j_sourceSize, &spritesheet->sourceSize);
}

ng_spritesheet * ng_read_spritesheet(ng_dictionary_t *j_spritesheet) {
    NG_ASSERT(ng_spritesheets.count<MAX_SPRITESHEETS);
    ng_spritesheet *spritesheet = &ng_spritesheets.data[ng_spritesheets.count++];
    // spritesheet->name = NG_STRING(state_vm.vm->arena, sheet);
    spritesheet->view = sg_alloc_view();
    spritesheet->images.count = 0;
    ng_dictionary_t *j_frames = ng_dict_dict(j_spritesheet, "frames");
    ng_dict_iter_t iter = ng_dict_iter(j_frames);
    char *key;
    while((key = ng_dict_next(&iter))) {
        ng_dictionary_t *j_frame = ng_dict_dict(j_frames, key);
        NG_ASSERT(spritesheet->images.count<MAX_SPRITESHEET_IMAGES);
        ng_spritesheet_image* image = &spritesheet->images.data[spritesheet->images.count++];
        image->name.data = (uint8_t*)key;
        image->name.size = strlen(key);
        _ng_spritesheet_read_image(image, j_frame);
    }
    return spritesheet;
}

ng_spritesheet_image *ng_ss_get(ng_spritesheet* spritesheet, const char* name) {
  for (size_t i = 0; i < spritesheet->images.count; i++) {
    if(!strcmp((char*)spritesheet->images.data[i].name.data, name)) return &spritesheet->images.data[i];
  }
  return 0;
} 
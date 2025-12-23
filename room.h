#define MAX_LAYERS              (11)
#define MAX_OBJECTS             (200)
#define MAX_OBJECTS_BY_LAYER    (200)
#define MAX_ANIMS               (254)
#define MAX_ANIMS_BY_OBJ        (32)
#define MAX_SPRITESHEETS        (8)
#define MAX_SPRITESHEET_IMAGES  (254)

typedef struct ng_id {
    uint32_t start;
    uint32_t end;
    uint32_t next_id;
} ng_id;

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

typedef vec_t(ng_spritesheet_image*) vec_image_ptr_t;

typedef struct ng_spritesheet_images {
    ng_spritesheet_image data[MAX_SPRITESHEET_IMAGES];
    uint8_t count;
} ng_spritesheet_images;

typedef struct ng_spritesheet {
    ng_spritesheet_images images;
    sg_image image;
} ng_spritesheet;

typedef struct ng_spritesheets {
    ng_spritesheet data[MAX_SPRITESHEETS];
    uint8_t count;
} ng_spritesheets;

typedef enum ng_object_type {
    OT_OBJECT,
    OT_SPOT,
    OT_PROP,
    OT_TRIGGER,
    OT_EMITTER
} ng_object_type;

typedef enum ng_use_dir {
    DIR_NONE,
    DIR_LEFT,
    DIR_RIGHT,
    DIR_BACK,
    DIR_FRONT
} ng_use_dir;

typedef struct ng_object_spine {
    ng_string_t spine_file;
    // sspine_atlas atlas;
    // sspine_skeleton skeleton;
    // sspine_instance instance;
    sg_pass_action pass_action;
    // sspine_layer_transform layer_transform;
    // sspine_vec2 iktarget_pos;
} ng_object_spine;

typedef struct ng_anim {
    vec_image_ptr_t frames;
    ng_string_t name;
    bool loop;
} ng_anim;

typedef struct ng_anims {
    ng_anim data[MAX_ANIMS];
    uint8_t count;
} ng_anims;

typedef struct ng_anim_id {
    uint8_t index;
} ng_anim_id;

typedef struct ng_anim_ids {
    ng_anim_id data[MAX_ANIMS_BY_OBJ];
    uint8_t count;
} ng_anim_ids;

typedef struct ng_object_prop {
    ng_anim_ids anims;
    ng_object_spine spine;
    int render_group;
} ng_object_prop;

typedef struct ng_hotspot {
    struct ng_ivec2 top_left, bottom_left, top_right, bottom_right;
} ng_hotspot;

typedef struct ng_object_obj {
    ng_anim_ids anims;
    ng_hotspot hotspot;
    ng_use_dir use_dir;
    ng_ivec2 use_pos;
    ng_ivec2 target_pos;
    ng_object_spine spine;
} ng_object_obj;

typedef struct ng_object_trigger {
    ng_hotspot hotspot;
    ng_use_dir use_dir;
    ng_ivec2 use_pos;
} ng_object_trigger;

typedef struct ng_object_spot {
    ng_use_dir use_dir;
} ng_object_spot;

typedef struct ng_object_emitter {
    bool auto_start;
    float count_factor;
    float lifetime_factor;
    const char* emitter_name;
    int prime;
    int prime_type;
    ng_rect hotspot;
} ng_object_emitter;

typedef struct ng_object {
    ng_string_t name;
    bool visible;
    ng_ivec2 pos;
    ng_fvec2 scale;
    ng_ivec2 origin;
    int zsort;
    int layer;
    int index;
    int anim_index;
    ng_string_t shader;
    ng_object_type type;
    union {
        ng_object_prop prop;
        ng_object_obj obj;
        ng_object_spot spot;
        ng_object_trigger trigger;
        ng_object_emitter emitter;
    };
} ng_object;

typedef struct ng_object_id {
    uint8_t index;
} ng_object_id;

typedef struct ng_object_ids {
    ng_object_id data[MAX_OBJECTS_BY_LAYER];
    uint8_t count;
} ng_object_ids;

typedef struct ng_layer {
	bool valid;
    ng_object_ids obj_ids;
    vec_image_ptr_t images;
    ng_fvec2 parallax;
	ng_fvec2 offset;
    int zsort;
	ng_string_t fit;
    bool visible;
} ng_layer;

typedef struct ng_objects {
    ng_object data[MAX_OBJECTS];
    uint8_t count;
} ng_objects;

typedef struct ng_room {
    ng_string_t name;
    vec_image_ptr_t background;
    ng_spritesheets spritesheets;
    ng_ivec2 room_size;
    ng_ivec2 room_source_size;
    ng_layer layers[MAX_LAYERS];
    ng_objects objects;
    ng_anims anims;
    ng_value_t *table;
} ng_room;

ng_room* ng_room_read(arena_t *arena, ng_packs *packs, ng_string_t room_name);
ng_id* ng_room_next_id();
ng_room* ng_room_from_id(uint32_t id);

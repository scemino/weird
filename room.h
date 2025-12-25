#define MAX_LAYERS              (11)
#define MAX_OBJECTS             (200)
#define MAX_OBJECTS_BY_LAYER    (200)
#define MAX_ANIMS               (254)
#define MAX_ANIMS_BY_OBJ        (32)

typedef struct ng_id {
    uint32_t start;
    uint32_t end;
    uint32_t next_id;
} ng_id;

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

// typedef struct ng_anim {
//     vec_image_ptr_t frames;
//     ng_string_t name;
//     bool loop;
// } ng_anim;

// typedef struct ng_anims {
//     ng_anim data[MAX_ANIMS];
//     uint8_t count;
// } ng_anims;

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

typedef struct ng_objects {
    ng_object data[MAX_OBJECTS];
    uint8_t count;
} ng_objects;

typedef struct ng_image {
    sg_image img;
    ng_spritesheet_image* ss_img;
    struct ng_image* next;
} ng_image;

typedef struct ng_room {
    uint32_t id;
    ng_string_t key;
    ng_string_t name;
    ng_string_t sheet;
    ng_string_t background1;
    ng_string_t background2;
    ng_ivec2 room_size;
    ng_ivec2 room_source_size;
    ng_object_ids layer_objs[MAX_LAYERS];
    bool layer_visible[MAX_LAYERS];
    ng_fvec2 layer_parallax[MAX_LAYERS];
    ng_fvec2 layer_offset[MAX_LAYERS];
    ng_image* layer_images[MAX_LAYERS];
    ng_objects objects;
    ng_value_t *table;
} ng_room;

ng_room* ng_room_read(arena_t *arena, ng_string_t room_name);
void ng_room_create_objects(ng_room *room);
ng_id* ng_room_next_id();
ng_room* ng_room_from_id(uint32_t id);
void ng_room_enter(arena_t *arena, ng_room* room);
void ng_room_exit(ng_room* room);

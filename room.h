#define MAX_LAYERS              (11)
#define MAX_OBJECTS_BY_LAYER    (200)
#define MAX_ANIMS               (254)
#define MAX_ANIMS_BY_OBJ        (32)

typedef struct ng_id {
    uint32_t start;
    uint32_t end;
    uint32_t next_id;
} ng_id;

typedef struct ng_image {
    sg_image img;
    ng_spritesheet_image* ss_img;
    struct ng_image* next;
} ng_image;

typedef struct ng_entities_t {
    entity_t* data[MAX_OBJECTS_BY_LAYER];
    uint32_t count;
} ng_entities_t;

typedef struct ng_room {
    uint32_t id;
    ng_string_t key;
    ng_string_t name;
    ng_string_t sheet;
    ng_string_t background1;
    ng_string_t background2;
    ng_point_t room_size;
    ng_point_t room_source_size;
    ng_rect room_bounds;
    bool layer_hidden[MAX_LAYERS];
    ng_point_t layer_parallax[MAX_LAYERS];
    ng_point_t layer_offset[MAX_LAYERS];
    ng_image* layer_images[MAX_LAYERS];
    ng_entities_t layer_entities[MAX_LAYERS];
    ng_value_t *table;
    ng_value_t* j_room;
    ng_image *render_list;
} ng_room;

ng_room* ng_room_read(arena_t *arena, ng_string_t room_name);
void ng_room_create_objects(arena_t *arena, ng_room *room);
ng_id* ng_room_next_id(void);
ng_room* ng_room_by_id(uint32_t id);
ng_room* ng_room_by_name(ng_string_t name);
ng_room* ng_room_by_table(ng_value_t* table);
void ng_room_enter(arena_t *arena, ng_room* room);
void ng_room_exit(ng_room* room);
ng_image *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name);
void ng_room_render(ng_room* room, ng_point_t camera_pos);
void ng_room_update(ng_room* room, float elapsed_s);
ng_point_t ng_parse_fvec(ng_string_t str);

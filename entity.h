typedef struct ng_room ng_room;

typedef struct ng_image ng_image;

typedef struct entity_t {
    ng_value_t* table;
    ng_value_t* j_dict;
    uint32_t id;
    ng_string_t key;
    ng_string_t sheet;
    uint32_t room_id;
    ng_room *room;
    ng_motor alpha_motor;
    int32_t layer;
    color_t color;
    ng_image* sprite;
    uint8_t spine;
    sspine_atlas atlas;
    sspine_skeleton skeleton;
    sspine_instance instance;
    ng_point_t pos;
    ng_point_t origin;
    uint8_t use_walkbox_set;
    uint8_t hidden;
    uint8_t touchable;
} entity_t;

entity_t *ntt_new_from_table(ng_string_t key, ng_value_t* j_obj, ng_string_t sheet);
entity_t *ntt_new_with_anim(ng_string_t key, ng_string_t filename);
entity_t* ntt_from_id(uint32_t id);
void ntt_set_room(entity_t* entity, ng_room* room);
void ntt_create_images(arena_t* arena, entity_t* entity);
#define MAX_ENTITIES (1024*10)
static struct {
    entity_t data[MAX_ENTITIES];
    uint32_t count;
} entities = {0, 0};

entity_t *ntt_new_from_table(ng_string_t key, ng_value_t* table, ng_string_t sheet) {
    NG_ASSERT(entities.count < MAX_ENTITIES);
    entity_t *entity = &entities.data[entities.count++];
    entity->id = entities.count-1; // TODO: change this simple id assignment
    entity->table = table;
    entity->key = key;
    entity->layer = ng_dict_int(ng_dict(table), "layer");
    entity->sheet = sheet;
    return entity;
}

entity_t *ntt_new_with_anim(ng_string_t key, ng_string_t filename) {
    NG_ASSERT(entities.count < MAX_ENTITIES);
    entity_t *entity = &entities.data[entities.count++];
    entity->id = entities.count-1; // TODO: change this simple id assignment
    entity->key = key;
    return entity;
}

void ntt_set_room(entity_t* entity, ng_room* room) {
    if(entity->room == room) 
        return;
    if(room) {
        entity->room = room;
        entity->room_id = room->id;
    } else {
        entity->room = 0;
        entity->room_id = 0;
    }
}

entity_t* ntt_from_id(uint32_t id) {
  for (uint32_t i = 0; i < entities.count; i++) {
    if(entities.data[i].id == id) {
        return &entities.data[i];
    }
  }
  return 0;
}

void ntt_create_images(arena_t* arena, entity_t* entity) {
    ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->table), "animations");
    if(!ng_arr_count(j_animations))
        return;
    ng_dictionary_t *j_animation = ng_dict(ng_arr_v(j_animations, 0));
    ng_array_t *j_frames = ng_dict_arr(j_animation, "frames");
    ng_fvec2 pos = ng_parse_fvec(ng_dict_str(ng_dict(entity->table), "pos"));
    // TODO: WIP, improve this
    if(ng_arr_count(j_frames)) {
        ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
        entity->sprite = room_get_image(arena, entity->sheet, j_frame);
    }
    entity->pos = pos;
}
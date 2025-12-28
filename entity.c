static struct {
    entity_t data[1024];
    uint32_t count;
} entities;

entity_t *ntt_new_from_table(ng_string_t key, ng_dictionary_t* j_obj, ng_string_t sheet) {
    entity_t *entity = &entities.data[entities.count++];
    entity->id = entities.count-1; // TODO: change this simple id assignment
    entity->j_obj = j_obj;
    entity->key = key;
    entity->layer = ng_dict_int(j_obj, "layer");
    entity->sheet = sheet;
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
    ng_array_t *j_animations = ng_dict_arr(entity->j_obj, "animations");
    if(!ng_arr_count(j_animations))
        return;
    ng_dictionary_t *j_animation = ng_dict(ng_arr_v(j_animations, 0));
    ng_array_t *j_frames = ng_dict_arr(j_animation, "frames");
    ng_fvec2 pos = ng_parse_fvec(ng_dict_str(entity->j_obj, "pos"));
    // TODO: WIP, improve this
    if(ng_arr_count(j_frames)) {
        ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
        entity->sprite = room_get_image(arena, entity->sheet, j_frame);
    }
    entity->pos = pos;
}
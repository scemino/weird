#define MAX_ENTITIES (1024*10)
static struct {
    entity_t data[MAX_ENTITIES];
    uint32_t count;
    ng_id object_id;
    ng_id actor_id;
} entities = {{0}, 0, (ng_id){0x5b8d80, 0x7fffffff, 0x5b8d80}, (ng_id){0x4c4b40, 0x7fffffff, 0x4c4b40}};

entity_t *ntt_new_from_table(ng_string_t key, ng_value_t* table, ng_string_t sheet) {
    NG_ASSERT(entities.count < MAX_ENTITIES);
    entity_t *entity = &entities.data[entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(entities.object_id.next_id < entities.object_id.end);
    entity->id = entities.object_id.next_id;
    entity->table = table;
    entity->key = key;
    entity->layer = ng_dict_int(ng_dict(table), "layer");
    entity->sheet = sheet;
    entity->color = (color_t){1.f, 1.f, 1.f, 1.f};
    entities.object_id.next_id++;
    return entity;
}

entity_t *ntt_new_with_anim(ng_string_t key, ng_string_t filename) {
    NG_ASSERT(entities.count < MAX_ENTITIES);
    entity_t *entity = &entities.data[entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(entities.actor_id.next_id < entities.actor_id.end);
    entity->id = entities.actor_id.next_id;
    entity->key = key;
    entities.actor_id.next_id++;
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
    if((id >= entities.object_id.start && id < entities.object_id.next_id) || (id >= entities.actor_id.start && id < entities.actor_id.next_id)) {
        for (uint32_t i = 0; i < entities.count; i++) {
            if(entities.data[i].id == id) {
                return &entities.data[i];
            }
        }
    }
    NG_ASSERT(0 && "Invalid entity id");
    return 0;
}

void ntt_create_images(arena_t* arena, entity_t* entity) {
    ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), "animations");
    if(!ng_arr_count(j_animations)) {
        ng_log("Create images: no animations for entity %.*s\n", (int)entity->key.size, entity->key.data);
        dump(entity->j_dict, 1);
        ng_log("\n");
        return;
    }
    ng_dictionary_t *j_animation = ng_arr_dict(j_animations, 0);
    ng_array_t *j_frames = ng_dict_arr(j_animation, "frames");
    ng_point_t pos = ng_parse_fvec(ng_dict_str(ng_dict(entity->j_dict), "pos"));
    // TODO: WIP, improve this
    if(ng_arr_count(j_frames)) {
        ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
        entity->sprite = room_get_image(arena, entity->sheet, j_frame);
    }
    entity->pos = pos;
    entity->origin = pos;
}
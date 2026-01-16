typedef struct ng_game_images {
    ng_game_image* data;
    uint32_t count;
} ng_game_images;

static struct {
    ng_room* room;
    ng_game_images images;
} scene_state = {0};

void scene_set_room(ng_room* room) {
    scene_state.room = room;
}

ng_room* scene_get_room(void) {
    return scene_state.room;
}

// static void _scene_room_draw_layer(ng_ivec2 camera, size_t layer_index) {
//   if(layer_index != 5) {
//     ng_layer *layer = &scene_state.room->layers[layer_index];
//     _ng_push_layer(&layer->images, layer->parallax, layer->offset, camera);
//     _ng_push_objects(layer_index, camera);
//   } else {
//     _ng_push_layer(&scene_state.room->background, (ng_fvec2){1.f, 1.f}, (ng_fvec2){0.f, 0.f}, camera);
//     _ng_push_objects(5, camera);
//   }
// }

void scene_enter_room(arena_t *arena, uint32_t room_id) {
    ng_room* room = ng_room_by_id(room_id);
    NG_ASSERT(room && "Invalid room id in scene_enter_room");
    if(scene_state.room) {
        ng_room_exit(scene_state.room);
    }

    ng_room_enter(arena, scene_state.room);
}
typedef struct ng_game_images {
    ng_game_image* data;
    uint32_t count;
} ng_game_images;

static struct {
    ng_room* room;
    ng_game_images images;
    ng_point_t camera_pos;
} scene_state = {0};

void scene_set_room(ng_room* room) {
    scene_state.room = room;
    // scene_state.camera_pos = (ng_point_t){room->room_size.x/2.0f, 0};
}

ng_room* scene_get_room(void) {
    return scene_state.room;
}
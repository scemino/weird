typedef struct ng_button ng_button;

typedef struct ng_game_images {
    ng_game_image* data[1024];
    uint32_t count;
} ng_game_images;

typedef struct ng_game_buttons {
    ng_button* data[1024];
    uint32_t count;
} ng_game_buttons;

typedef struct ng_pos_stack {
    ng_point_t data[10];
    uint32_t count;
} ng_pos_stack;

static struct {
    ng_room* room;
    ng_game_images images;
    ng_game_buttons buttons;
    ng_point_t camera_pos;
    ng_pos_stack pos_stack;
} scene_state = {0};

void scene_set_room(ng_room* room) {
    scene_state.room = room;
    // scene_state.camera_pos = (ng_point_t){room->room_size.x/2.0f, 0};
}

ng_room* scene_get_room(void) {
    return scene_state.room;
}

void scene_add(ng_game_image* image) {
    NG_ASSERT(scene_state.images.count < 1024);
    scene_state.images.data[scene_state.images.count++] = image;
}

uint8_t scene_is_image_valid(ng_game_image* image) {
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        if(scene_state.images.data[i] == image && scene_state.images.data[i]->deleted == 0) {
            return 1;
        }
    }
    return 0;
}

void scene_delete_image(ng_game_image* image) {
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        if(scene_state.images.data[i] == image) {
            scene_state.images.data[i]->deleted = 1;
        }
    }
}

void scene_add_button(ng_button* button) {
    NG_ASSERT(scene_state.buttons.count < 1024);
    scene_state.buttons.data[scene_state.buttons.count++] = button;
}

void _scene_render_image(ng_game_image* img, ng_point_t parent_pos) {
    if(img->type == IMG_TEXT) {
        font_render(img->font, parent_pos.x + img->pos.x - scene_state.camera_pos.x, 960.f - (parent_pos.y + img->pos.y - scene_state.camera_pos.y), img->text, img->color, img->flags);
    }
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        ng_game_image* child = scene_state.images.data[i];
        if(child->parent == img) {
            _scene_render_image(child, ng_add(img->pos, parent_pos));
        }
    }
}

void scene_render(void) {
    sgl_matrix_mode_projection();
    sgl_load_identity();
    sgl_ortho(0.0f, 1280.f, 960.f, 0.0f, -1.0f, +1.0f);

    // render images
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        ng_game_image* img = scene_state.images.data[i];
        if(!img->parent) {
            _scene_render_image(img, (ng_point_t){0, 0});
        }
    }
}

void scene_img_push_pop_frozen(int32_t delta) {
  for(uint32_t i = 0; i < scene_state.images.count; i++) {
      ng_game_image* child = scene_state.images.data[i];
      child->frozen += delta;
  }
}
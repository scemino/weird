typedef struct ng_button ng_button;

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
    ng_game_buttons buttons;
    ng_pos_stack pos_stack;
    entity_t* actor;
    float screen_left;
    float screen_right;
    float screen_top;
    float screen_bottom;
    float screen_width;
    float screen_height;
} scene_state = {0};

void scene_set_room(ng_room* room) {
    scene_state.room = room;
}

ng_room* scene_get_room(void) {
    return scene_state.room;
}

uint32_t _scene_find_empty_img_slot(void) {
    if(gfx_state.images.count < 1024)
        return gfx_state.images.count++;
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(gfx_state.images.data[i]->deleted) {
            return i;
        }
    }
    return gfx_state.images.count;
}

void scene_add(ng_game_image* image) {
    uint32_t i = _scene_find_empty_img_slot();
    NG_ASSERT(i < 1024);
    gfx_state.images.data[i] = image;
}

uint8_t scene_is_image_valid(ng_game_image* image) {
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(gfx_state.images.data[i] == image && gfx_state.images.data[i]->deleted == 0) {
            return 1;
        }
    }
    return 0;
}

ng_string_t scene_image_name(ng_game_image* image) {
    ng_string_t s = {0,0};
    if(image->type == IMG_IMAGE && image->image.image && image->image.image->ss_img) {
     s = image->image.image->ss_img->name;
    } else if(image->type == IMG_TEXT) {
      s = image->text.text;
    }
    return s;
}

void scene_delete_image(ng_game_image* image) {
    if(image->deleted) return;
    // mark buttons associated with this image as deleted first
    for(uint32_t i = 0; i < scene_state.buttons.count; i++) {
        if(scene_state.buttons.data[i]->img == image) {
            scene_state.buttons.data[i]->deleted = 1;
            ng_string_t s = scene_image_name(scene_state.buttons.data[i]->img);
            printf("Deleted button %p for image %.*s\n", scene_state.buttons.data[i], (int)s.size, s.data);
        }
        if(scene_state.buttons.data[i]->img == image) {
            scene_state.buttons.data[i]->deleted = 1;
            ng_string_t s = scene_image_name(scene_state.buttons.data[i]->img);
            printf("Deleted button %p for image %.*s\n", scene_state.buttons.data[i], (int)s.size, s.data);
        }
    }
    // then mark image as deleted as well as its children
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(gfx_state.images.data[i] == image) {
            gfx_state.images.data[i]->deleted = 1;
            ng_string_t s = scene_image_name(gfx_state.images.data[i]);
            printf("Deleted image %p (%.*s)\n", gfx_state.images.data[i], (int)s.size, s.data);
        }
    }
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(gfx_state.images.data[i]->parent == image) {
            scene_delete_image(gfx_state.images.data[i]);
        }
    }
}

uint32_t _scene_find_empty_btn_slot(void) {
    if(scene_state.buttons.count < 1024)
        return scene_state.buttons.count++;
    for(uint32_t i = 0; i < scene_state.buttons.count; i++) {
        if(scene_state.buttons.data[i]->deleted) {
            return i;
        }
    }
    return scene_state.buttons.count;
}

void scene_add_button(ng_button* button) {
    uint32_t i = _scene_find_empty_btn_slot();
    NG_ASSERT(i < 1024);
    scene_state.buttons.data[i] = button;
}

void scene_update_screen(void) {
    sgl_matrix_mode_projection();
    sgl_load_identity();
    sgl_ortho(0.0f, SCREEN_WIDTH * sapp_dpi_scale(), 0.0f, SCREEN_HEIGHT * sapp_dpi_scale(), -1.0f, +1.0f);

    scene_state.screen_left = 0;
    scene_state.screen_right = SCREEN_WIDTH * sapp_dpi_scale();
    scene_state.screen_top = 0;
    scene_state.screen_bottom = SCREEN_HEIGHT * sapp_dpi_scale();
    scene_state.screen_width = SCREEN_WIDTH * sapp_dpi_scale();
    scene_state.screen_height = SCREEN_HEIGHT * sapp_dpi_scale();

    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_LEFT", ng_integer(scene_state.screen_left));
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_TOP", ng_integer(scene_state.screen_top));
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_BOTTOM", ng_integer(scene_state.screen_bottom));
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_RIGHT", ng_integer(scene_state.screen_right));
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_WIDTH", ng_integer(scene_state.screen_width));
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_HEIGHT", ng_integer(scene_state.screen_height));
    
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_CENTER_X", ng_integer(scene_state.screen_width * 0.5f));
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_CENTER_Y", ng_integer(scene_state.screen_height * 0.5f));
    ng_dict_set(state.arena, ng_dict(state_vm.vm->root_table), "SCREEN_CENTER", ng_point(scene_state.screen_width * 0.5f, scene_state.screen_height * 0.5f));
}

void scene_render(void) {
    scene_update_screen();

    sgl_matrix_mode_modelview();
    sgl_load_identity();

    sfons_set_flags(font_state.fons, SFONS_ZERO_BOTTOMLEFT);

    // render images
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        ng_game_image* img = gfx_state.images.data[i];
        if(!img->parent && !img->deleted && !img->hidden) {
            sgl_push_matrix();
            gfx_draw_image(img, -1);
            sgl_pop_matrix();
        }
    }
}

void scene_img_push_pop_frozen(int32_t delta) {
  for(uint32_t i = 0; i < gfx_state.images.count; i++) {
      ng_game_image* child = gfx_state.images.data[i];
      child->frozen += delta;
  }
}

void scene_update(float elapsed_s) {
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(!gfx_state.images.data[i]->deleted && !gfx_state.images.data[i]->frozen) {
            ng_game_image* img = gfx_state.images.data[i];
            img_update(img, elapsed_s);
        }
    }
}

static ng_point_t scene_screen_size(void) {
    return (ng_point_t){scene_state.screen_width, scene_state.screen_height};
}

static ng_point_t window_to_screen(ng_point_t pos) {
    float dpi = sapp_dpi_scale();
    return (ng_point_t){SCREEN_WIDTH * pos.x * dpi / sapp_widthf(), SCREEN_HEIGHT * pos.y * dpi / sapp_heightf()};
}

static ng_point_t screen_to_room(ng_point_t pos) {
    ng_room* room = scene_get_room();
    if(!room) return (ng_point_t){0, 0};

    float aw = room->room_source_size.x;
    float ah = room->room_source_size.y;
    float dh = room->room_size.y > 0.f ? room->room_size.y : 1.f;
    float hd_scale = ah / dh;

    float screen_w = scene_state.screen_width;
    float screen_h = scene_state.screen_height;

    float cam_tl_x = gfx_state.camera_pos.x * hd_scale - aw * 0.5f;
    float cam_tl_y = (ah - gfx_state.camera_pos.y * hd_scale) - ah * 0.5f;

    float zoom = gfx_state.zoom_motor.float_value <= 0.f ? 1.0f : gfx_state.zoom_motor.float_value;
    float flipped_y = screen_h - pos.y;

    float art_x = (pos.x    / screen_w) * (aw / zoom) + cam_tl_x;
    float art_y = (flipped_y / screen_h) * (ah / zoom) + cam_tl_y;

    float design_x = art_x / hd_scale;
    float design_y = art_y / hd_scale;

    return (ng_point_t){design_x, design_y};
}

static ng_point_t room_to_screen(ng_point_t pos) {
    ng_room* room = scene_get_room();
    if(!room) return (ng_point_t){0, 0};

    float aw = room->room_source_size.x;
    float ah = room->room_source_size.y;
    float dh = room->room_size.y > 0.f ? room->room_size.y : 1.f;
    float hd_scale = ah / dh;

    float screen_w = scene_state.screen_width;
    float screen_h = scene_state.screen_height;

    float cam_tl_x = gfx_state.camera_pos.x * hd_scale - aw * 0.5f;
    float cam_tl_y = (ah - gfx_state.camera_pos.y * hd_scale) - ah * 0.5f;

    float zoom = gfx_state.zoom_motor.float_value <= 0.f ? 1.0f : gfx_state.zoom_motor.float_value;

    // Design (Y-up) → art (Y-down).
    float art_x = pos.x * hd_scale;
    float art_y = ah - pos.y * hd_scale;

    // Art → screen (Y-UP), then flip back to match the ortho.
    float flipped_y = (art_y - cam_tl_y) * zoom * screen_h / ah;
    float screen_x  = (art_x - cam_tl_x) * zoom * screen_w / aw;
    float screen_y  = screen_h - flipped_y;

    return (ng_point_t){screen_x, screen_y};
}

static entity_t* find_object_at(ng_point_t room_pos) {
    ng_room* room = scene_get_room();
    int zsort = INT_MIN;
    entity_t* result = 0;
    if(!room) return 0;
    for (int layer = MAX_LAYERS; layer >= 0; layer--) {
        for (uint32_t i = 0; i < room->layer_entities.count; i++) {
            entity_t* e = room->layer_entities.data[i];
            if(e->layer != layer || e->deleted || e->hidden || e->untouchable) continue;
            float bounds[4] = {0.f};
            _img_bounds(e->sprite, bounds);
            float w = bounds[2] - bounds[0];
            float h = bounds[3] - bounds[1];
            uint8_t is_hover = is_hover_image(e->sprite, (ng_point_t){room_pos.x - (e->pos.x - w * 0.5f), SCREEN_HEIGHT - (room_pos.y - (e->pos.y - h * 0.5f))});
            if(is_hover) {
                if(e->zsort > zsort) {
                    result = e;
                    zsort = e->zsort;
                }
            }
        }
    }
    return result;
}

static entity_t* scene_get_actor(void) {
    return scene_state.actor;
}

static void scene_set_actor(entity_t* e) {
    if(scene_state.actor == e)
        return;
    scene_state.actor = e;
    vm_run_with_args2("_selectedActorChanged", state_vm.vm->root_table, e ? e->table : ng_null(), 0);
}

ng_button* scene_find_button_at(ng_point_t pos) {
    int zsort = INT_MIN;
    ng_button* hover_button = 0;
    for (uint32_t i = 0; i < scene_state.buttons.count; i++) {
        ng_button* btn = scene_state.buttons.data[i];
        if(btn->deleted) continue;
        uint8_t is_hover = is_in_button(btn, pos);
        if(is_hover && btn->zsort >= zsort) {
            hover_button = btn;
            zsort = btn->zsort;
        }
    }
    return hover_button;
}

ng_game_image* scene_find_image_at(ng_point_t pos) {
    int zsort = INT_MIN;
    ng_game_image* hover_image = 0;
    for (uint32_t i = 0; i < gfx_state.images.count; i++) {
        ng_game_image* img = gfx_state.images.data[i];
        if(img->deleted) continue;
        uint8_t is_hover = is_hover_image(img, pos);
        if(is_hover && img->sort >= zsort) {
            hover_image = img;
            zsort = img->sort;
        }
    }
    return hover_image;
}
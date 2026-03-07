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
} scene_state = {0};

void scene_set_room(ng_room* room) {
    scene_state.room = room;
}

ng_room* scene_get_room(void) {
    return scene_state.room;
}

void scene_add(ng_game_image* image) {
    NG_ASSERT(gfx_state.images.count < 1024);
    gfx_state.images.data[gfx_state.images.count++] = image;
}

uint8_t scene_is_image_valid(ng_game_image* image) {
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(gfx_state.images.data[i] == image && gfx_state.images.data[i]->deleted == 0) {
            return 1;
        }
    }
    return 0;
}

void scene_delete_image(ng_game_image* image) {
    // mark buttons associated with this image as deleted first
    for(uint32_t i = 0; i < scene_state.buttons.count; i++) {
        if(scene_state.buttons.data[i]->img == image) {
            scene_state.buttons.data[i]->deleted = 1;
        }
        if(scene_state.buttons.data[i]->parent == image) {
            scene_state.buttons.data[i]->deleted = 1;
        }
    }
    // then mark image as deleted as well as its children
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(gfx_state.images.data[i] == image) {
            gfx_state.images.data[i]->deleted = 1;
        }
    }
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        if(gfx_state.images.data[i]->parent == image) {
            scene_delete_image(gfx_state.images.data[i]);
        }
    }
}

void scene_add_button(ng_button* button) {
    NG_ASSERT(scene_state.buttons.count < 1024);
    scene_state.buttons.data[scene_state.buttons.count++] = button;
}

void scene_render(void) {
    sgl_matrix_mode_projection();
    sgl_load_identity();
    gfx_screensize(SCREEN_WIDTH, SCREEN_HEIGHT);
    gfx_state.width = SCREEN_WIDTH;
    gfx_state.height = SCREEN_HEIGHT;

    // render images
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        ng_game_image* img = gfx_state.images.data[i];
        if(!img->parent && !img->deleted && !img->hidden) {
            gfx_draw_image(img, (ng_point_t){0, 0}, (color_t){1.f, 1.f, 1.f, 1.f});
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

static ng_point_t scene_screen_size() {
    ng_room* room = scene_get_room();
    if(!room) return (ng_point_t){SCREEN_WIDTH, SCREEN_HEIGHT};
    const float aspect_ratio = 4.f / 3.f;
    float w = room->room_source_size.y * aspect_ratio;
    return (ng_point_t){w, room->room_source_size.y};
}

static ng_point_t screen_to_room(ng_point_t pos) {
    ng_room* room = scene_get_room();
    if(!room) return (ng_point_t){0, 0};

    ng_point_t screen_size = scene_screen_size();
	float x = pos.x * screen_size.x / SCREEN_WIDTH + gfx_state.camera_pos.x;
	float y = (SCREEN_HEIGHT - pos.y) * screen_size.y / SCREEN_HEIGHT + gfx_state.camera_pos.y;
    return (ng_point_t){x, y};
}

static ng_point_t room_to_screen(ng_point_t pos) {
    ng_room* room = scene_get_room();
    if(!room) return (ng_point_t){0, 0};

    ng_point_t screen_size = scene_screen_size();
	float x = (pos.x - gfx_state.camera_pos.x) * SCREEN_WIDTH / screen_size.x;
	float y = SCREEN_HEIGHT - ((pos.y - gfx_state.camera_pos.y) * SCREEN_HEIGHT / screen_size.y);
    return (ng_point_t){x, y};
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
            uint8_t is_hover = is_hover_image(e->sprite, (ng_point_t){room_pos.x - e->pos.x, room_pos.y - e->pos.y});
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

static entity_t* scene_get_actor() {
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
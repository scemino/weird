static ng_rect_t scene_game_viewport(float dw, float dh, float min_aspect, float max_aspect) {
    float win_aspect = dw / dh;
    if (win_aspect > max_aspect) {
        float vw = dh * max_aspect;
        return (ng_rect_t){.x1 = (dw - vw) * 0.5f, .y1 = 0.f, .x2 = (dw - vw) * 0.5f + vw, .y2 = dh};
    } else if (win_aspect < min_aspect) {
        float vh = dw / min_aspect;
        return (ng_rect_t){.x1 = 0.f, .y1 = (dh - vh) * 0.5f, .x2 = dw, .y2 = (dh - vh) * 0.5f + vh};
    } else {
        return (ng_rect_t){.x1 = 0.f, .y1 = 0.f, .x2 = dw, .y2 = dh};
    }
}

static ng_point_t scene_aspect_size(float dw, float dh, float ref_w, float ref_h, float min_aspect, float max_aspect) {
    float win_aspect = dw / dh;
    float clamped = NG_CLAMP(win_aspect, min_aspect, max_aspect);
    float ref_aspect = ref_w / ref_h;
    if (ref_aspect < clamped) { 
        return (ng_point_t){.x = ceilf(ref_h * clamped), .y = ref_h};
    }
    return (ng_point_t){.x = ref_w, .y = ceilf(ref_w / clamped)};
}

static uint32_t _scene_find_empty_img_slot(void) {
    if(state->gfx.images.count < 1024)
        return state->gfx.images.count++;
    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        if(state->gfx.images.data[i]->deleted) {
            return i;
        }
    }
    return state->gfx.images.count;
}

static void scene_add(ng_game_image* image) {
    image->is_scene_root = 1;
    uint32_t i = _scene_find_empty_img_slot();
    NG_ASSERT(i < 1024);
    state->gfx.images.data[i] = image;
}

static void scene_detach_image(ng_game_image* image) {
    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        if(state->gfx.images.data[i] == image) {
            state->gfx.images.data[i]->parent = 0;
            return;
        }
    }
}

static uint8_t scene_is_image_valid(ng_game_image* image) {
    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        if(state->gfx.images.data[i] == image && state->gfx.images.data[i]->deleted == 0) {
            return 1;
        }
    }
    return 0;
}

static ng_string_t scene_image_name(ng_game_image* image) {
    ng_string_t s = {0,0};
    if(image->type == IMG_IMAGE && image->image.image && image->image.image->ss_img) {
     s = image->image.image->ss_img->name;
    } else if(image->type == IMG_TEXT) {
      s = image->text->text;
    }
    return s;
}

static void scene_delete_image(ng_game_image* image) {
    if(image->deleted) return;
    // mark buttons associated with this image as deleted first
    for(uint32_t i = 0; i < state->scene.buttons.count; i++) {
        if(state->scene.buttons.data[i]->img == image) {
            state->scene.buttons.data[i]->deleted = 1;
            ng_string_t s = scene_image_name(state->scene.buttons.data[i]->img);
            printf("Deleted button %p for image %.*s\n", state->scene.buttons.data[i], (int)s.size, s.data);
        }
        if(state->scene.buttons.data[i]->img == image) {
            state->scene.buttons.data[i]->deleted = 1;
            ng_string_t s = scene_image_name(state->scene.buttons.data[i]->img);
            printf("Deleted button %p for image %.*s\n", state->scene.buttons.data[i], (int)s.size, s.data);
        }
    }
    // then mark image as deleted as well as its children
    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        if(state->gfx.images.data[i] == image) {
            state->gfx.images.data[i]->deleted = 1;
            // ng_string_t s = scene_image_name(state->gfx.images.data[i]);
            // printf("Deleted image %p (%.*s)\n", state->gfx.images.data[i], (int)s.size, s.data);
        }
    }
    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        if(state->gfx.images.data[i]->parent == image) {
            scene_delete_image(state->gfx.images.data[i]);
        }
    }
    image->deleted = 1;
}

static uint32_t _scene_find_empty_btn_slot(void) {
    if(state->scene.buttons.count < 1024)
        return state->scene.buttons.count++;
    for(uint32_t i = 0; i < state->scene.buttons.count; i++) {
        if(state->scene.buttons.data[i]->deleted) {
            return i;
        }
    }
    return state->scene.buttons.count;
}

static void scene_add_button(ng_button* button) {
    uint32_t i = _scene_find_empty_btn_slot();
    NG_ASSERT(i < 1024);
    state->scene.buttons.data[i] = button;
}

static void scene_update_screen(void) {
    float dpi = sapp_dpi_scale();
    ng_point_t screen = scene_aspect_size(sapp_widthf(), sapp_heightf(), SCREEN_WIDTH, SCREEN_HEIGHT,
                                 MIN_ASPECT_RATIO, state->scene.effective_max_aspect);
    float vw = screen.x * dpi;
    float vh = screen.y * dpi;

    sgl_matrix_mode_projection();
    sgl_load_identity();
    sgl_ortho(0.0f, vw, vh, 0.0f, -1.0f, +1.0f);

    state->scene.screen_left = 0;
    state->scene.screen_right = vw;
    state->scene.screen_top = vh;
    state->scene.screen_bottom = 0;
    state->scene.screen_width = vw;
    state->scene.screen_height = vh;

    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_LEFT"), ng_integer(state->scene.screen_left));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_TOP"), ng_integer(state->scene.screen_top));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_BOTTOM"), ng_integer(state->scene.screen_bottom));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_RIGHT"), ng_integer(state->scene.screen_right));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_WIDTH"), ng_integer(state->scene.screen_width));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_HEIGHT"), ng_integer(state->scene.screen_height));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_CENTER_X"), ng_integer(state->scene.screen_width * 0.5f));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_CENTER_Y"), ng_integer(state->scene.screen_height * 0.5f));
    ng_dict_set(state->arena, ng_dict(state->vm.vm->root_table), NG_STRING("SCREEN_CENTER"), ng_point(state->scene.screen_width * 0.5f, state->scene.screen_height * 0.5f));
}

static void scene_render_saylines(void) {
    if (!state->scene.room)
        return;

    sgl_push_matrix();
    const color_t default_color = { 1.0f, 1.0f, 1.0f, 1.0f };
    for(uint32_t i = 0; i < state->entities.count; i++) {
        entity_t* e = &state->entities.data[i];
        if(e->type != ENTITY_TYPE_ACTOR) continue;
        obj_render_attachments(e, 0x800, default_color);
    }
    sgl_pop_matrix();
}

static void scene_render_screen_entities(void) {
    if (state->scene.screen_entities_count == 0)
        return;

    color_t default_color = { 1.0f, 1.0f, 1.0f, 1.0f };

    for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
        entity_t* entity = state->scene.screen_entities[i];
        if (!entity)
            continue;

        obj_render_attachments(entity, 0x8000, default_color);
        obj_render(entity, SCREEN_HEIGHT, 1.0f);
        obj_render_attachments(entity, 0x1000, default_color);
    }
}

static void scene_render(void) {
    scene_update_screen();

    sgl_matrix_mode_modelview();
    sgl_load_identity();

    scene_render_screen_entities();

    sfons_set_flags(state->font.fons, SFONS_ZERO_TOPLEFT);

    // render images
    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        ng_game_image* img = state->gfx.images.data[i];
        if(!img->parent && !img->deleted && !img->hidden) {
            sgl_push_matrix();
            gfx_draw_image(img, 1, state->scene.screen_height, 0);
            sgl_pop_matrix();
        }
    }

    scene_render_saylines();
}

static void scene_img_push_pop_frozen(int32_t delta) {
  for(uint32_t i = 0; i < state->gfx.images.count; i++) {
      ng_game_image* child = state->gfx.images.data[i];
      child->frozen += delta;
  }
}

static void scene_update(float elapsed_s) {
    ng_motor_update(&state->room_fade_color_motor, elapsed_s);

    if (state->scene.input_on_delay > 0) {
        state->scene.input_on_delay--;

        if (state->scene.input_on_delay <= 0) {
            state->scene.input_on_delay = 0;
            vm_run_with_args2(NG_STRING("_receiveInputStateChange"), state->vm.vm->root_table, ng_integer(state->game.input_state), 0);

            printf("Input Delayed: OFF");
        }
    }

    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        if(!state->gfx.images.data[i]->deleted && !state->gfx.images.data[i]->frozen) {
            ng_game_image* img = state->gfx.images.data[i];
            img_update(img, elapsed_s);
        }
    }
    for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
        entity_t* entity = state->scene.screen_entities[i];
        if (!entity)
            continue;

        obj_update(entity, elapsed_s);
    }
    
}

static ng_point_t window_to_screen(ng_point_t pos) {
    float dpi = sapp_dpi_scale();
    float dw = sapp_widthf();
    float dh = sapp_heightf();

    ng_rect_t  viewport = scene_game_viewport(dw, dh, MIN_ASPECT_RATIO, state->scene.effective_max_aspect);

    float screen_w, screen_h;
    ng_point_t screen = scene_aspect_size(dw, dh, SCREEN_WIDTH, SCREEN_HEIGHT,
                                 MIN_ASPECT_RATIO, state->scene.effective_max_aspect);
    screen_w = screen.x;
    screen_h = screen.y;

    return (ng_point_t){
        screen_w * dpi * (pos.x - viewport.x1) / rect_width(viewport),
        screen_h * dpi * (pos.y - viewport.y1) / rect_height(viewport)
    };
}

static ng_point_t screen_to_room(ng_point_t pos) {
    ng_room* room = state->scene.room;
    if(!room) return (ng_point_t){0, 0};

    float aw = room->room_source_size.x;
    float ah = room->room_source_size.y;
    float dh = room->room_size.y > 0.f ? room->room_size.y : 1.f;
    float hd_scale = ah / dh;

    float screen_w = state->scene.screen_width;
    float screen_h = state->scene.screen_height;

    float cam_tl_x = state->scene.camera_position.x * hd_scale - aw * 0.5f;
    float cam_tl_y = (ah - state->scene.camera_position.y * hd_scale) - ah * 0.5f;

    float zoom = state->scene.camera_zoom_motor.float_value <= 0.f ? 1.0f : state->scene.camera_zoom_motor.float_value;
    float flipped_y = screen_h - pos.y;

    float art_x = (pos.x    / screen_w) * (aw / zoom) + cam_tl_x;
    float art_y = (flipped_y / screen_h) * (ah / zoom) + cam_tl_y;

    float design_x = art_x / hd_scale;
    float design_y = art_y / hd_scale;

    return (ng_point_t){design_x, design_y};
}

static ng_point_t room_to_screen(ng_point_t pos) {
    ng_room* room = state->scene.room;
    if(!room) return (ng_point_t){0, 0};

    float aw = room->room_source_size.x;
    float ah = room->room_source_size.y;
    float dh = room->room_size.y > 0.f ? room->room_size.y : 1.f;
    float hd_scale = ah / dh;

    float screen_w = state->scene.screen_width;
    float screen_h = state->scene.screen_height;

    float cam_tl_x = state->scene.camera_position.x * hd_scale - aw * 0.5f;
    float cam_tl_y = (ah - state->scene.camera_position.y * hd_scale) - ah * 0.5f;

    float zoom = state->scene.camera_zoom_motor.float_value <= 0.f ? 1.0f : state->scene.camera_zoom_motor.float_value;

    // Design (Y-up) → art (Y-down).
    float art_x = pos.x * hd_scale;
    float art_y = pos.y * hd_scale;
    float screen_x = (art_x - cam_tl_x) * zoom * screen_w / aw;
    float screen_y = screen_h - (art_y - cam_tl_y) * zoom * screen_h / ah;

    return (ng_point_t){screen_x, screen_y};
}

ng_point_t room_to_screen_opts(ng_point_t pos, uint32_t options) {
    if (!state->scene.room) {
        return (ng_point_t){0, 0};
    }

    float camera_mat[16];
    camera_matrix(camera_mat, options);

    float screen_x = pos.x * camera_mat[0] + pos.y * camera_mat[4] + camera_mat[12];
    float screen_y = pos.x * camera_mat[1] + pos.y * camera_mat[5] + camera_mat[13];

    if (options & 1) { // OPTION_CLAMP_TO_SCREEN 
        ng_point_t screenSize;
        screen_size(&screenSize, LAYOUT_POINTS);

        screen_x = NG_CLAMP(screen_x, 0.0f, screenSize.x);
        screen_y = NG_CLAMP(screen_y, 0.0f, screenSize.y);
    }

    return (ng_point_t){screen_x, screen_y};
}

static uint8_t quad_contains_point(ng_quad_t* quad, ng_point_t point, float tolerance) {
    ng_point_t p1 = quad->p1;
    ng_point_t p2 = quad->p2;
    ng_point_t p3 = quad->p3;
    ng_point_t p4 = quad->p4;

    float min_x = NG_MIN(NG_MIN(p1.x, p2.x), NG_MIN(p3.x, p4.x)) - tolerance;
    float max_x = NG_MAX(NG_MAX(p1.x, p2.x), NG_MAX(p3.x, p4.x)) + tolerance;
    float min_y = NG_MIN(NG_MIN(p1.y, p2.y), NG_MIN(p3.y, p4.y)) - tolerance;
    float max_y = NG_MAX(NG_MAX(p1.y, p2.y), NG_MAX(p3.y, p4.y)) + tolerance;

    return (point.x >= min_x && point.x <= max_x && point.y >= min_y && point.y <= max_y);
}

static entity_t* find_object_at(ng_point_t room_pos) {
    ng_room* room = state->scene.room;
    int zsort = INT_MAX;
    entity_t* result = 0;
    if(!room) return 0;
    for (uint32_t i = 0; i < room->layer_entities.count; i++) {
        entity_t* e = room->layer_entities.data[i];
        if(e->deleted || e->hidden || e->untouchable || e->type != ENTITY_TYPE_OBJECT) continue;
        
        ng_quad_t hotspotQuad;
        obj_hotspot(e, &hotspotQuad);

        if (e->layer != 0) {
            ng_point_t centerOffset = (ng_point_t){
                state->scene.camera_position.x - (state->scene.room->room_source_size.x * 0.5f),
                state->scene.camera_position.y - (state->scene.room->room_source_size.y * 0.5f)
            };

            ng_point_t parallaxFactor = (ng_point_t){
                state->scene.room->layer_parallax[5 + e->layer].x - 1.0f,
                state->scene.room->layer_parallax[5 + e->layer].y - 1.0f
            };

            ng_point_t layerOffset = (ng_point_t){
                -centerOffset.x * parallaxFactor.x,
                -centerOffset.y * parallaxFactor.y
            };

            hotspotQuad.p1.x += layerOffset.x;  hotspotQuad.p1.y += layerOffset.y;
            hotspotQuad.p2.x += layerOffset.x;  hotspotQuad.p2.y += layerOffset.y;
            hotspotQuad.p3.x += layerOffset.x;  hotspotQuad.p3.y += layerOffset.y;
            hotspotQuad.p4.x += layerOffset.x;  hotspotQuad.p4.y += layerOffset.y;
        }

        if (quad_contains_point(&hotspotQuad, room_pos, 0)) {
            if(e->zsort < zsort) {
                result = e;
                zsort = e->zsort;
            }
        }
    }
    return result;
}

static entity_t* scene_get_actor(void) {
    return state->scene.actor;
}

static void scene_set_actor(entity_t* e) {
    if(state->scene.actor == e)
        return;
    state->scene.actor = e;
    vm_run_with_args2(NG_STRING("_selectedActorChanged"), state->vm.vm->root_table, e ? e->table : ng_null(), 0);
}

static ng_button* scene_find_button_at(ng_point_t pos) {
    int zsort = INT_MIN;
    ng_button* hover_button = 0;
    for (uint32_t i = 0; i < state->scene.buttons.count; i++) {
        ng_button* btn = state->scene.buttons.data[i];
        if(btn->deleted) continue;
        uint8_t is_hover = is_in_button(btn, pos);
        if(is_hover && btn->zsort >= zsort) {
            hover_button = btn;
            zsort = btn->zsort;
        }
    }
    return hover_button;
}

static ng_game_image* scene_find_image_at(ng_point_t pos) {
    int zsort = INT_MIN;
    ng_game_image* hover_image = 0;
    for (uint32_t i = 0; i < state->gfx.images.count; i++) {
        ng_game_image* img = state->gfx.images.data[i];
        if(img->deleted) continue;
        uint8_t is_hover = is_hover_image(img, pos);
        if(is_hover && img->sort >= zsort) {
            hover_image = img;
            zsort = img->sort;
        }
    }
    return hover_image;
}

static void scene_skip_cutscene(void) {
    NG_ASSERT(state->game.cutscene_id  && !state->game.doing_override && state->game.cutscene_override_code.type != NGNull);
    state->game.doing_override = 1;
    vm_run_with_args2(NG_STRING("_overrideCutscene"), state->vm.vm->root_table, ng_integer(1), 0);
    vm_get_thread(state->game.cutscene_id)->dying = 1;

    // TODO: share this code
    dink_thread_t *t = vm_new_thread();
    t->vm = state->vm.vm;
    t->global = 1;
    dink_func_closure_t* func = clone_closure(state->vm.vm->arena, ng_func(state->game.cutscene_override_code));
    func->locals.data[0] = t->vm->root_table;
    vm_run_function(state->vm.vm->arena, t, func);
    state->game.cutscene_id = t->id;
}

static void scene_fade_color_to(color_t color, float duration) {
    state->room_fade_color_motor.enabled = false;

    if (duration == 0.0f) {
        state->room_fade_color_motor.color_value = color;
        return;
    }

    ng_motor_from_to_color(&state->room_fade_color_motor, state->room_fade_color_motor.color_value, color, duration, NG_MOTOR_EASING_LINEAR);
}

static void scene_render_overlays(void) {
    sgl_viewportf(0, 0, sapp_width(), sapp_height(), 1);
    
    sgl_matrix_mode_projection();
    sgl_load_identity();
    sgl_ortho(0.0f, SCREEN_WIDTH, 0.0f, SCREEN_HEIGHT, -1.0f, +1.0f);

    sgl_matrix_mode_modelview();
    sgl_load_identity();
    
    ng_rect_t fullscreen = { 0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT };
    // if (state->room_overlay_color.a != 0.0f) {
    //     gfx_draw_fill_rect(fullscreen.x1, fullscreen.y1, rect_width(fullscreen), rect_height(fullscreen), state->room_overlay_color);
    // }

    // if (state->overlay_flash_color.a != 0.0f) {
    //     gfx_draw_fill_rect(fullscreen.x1, fullscreen.y1, rect_width(fullscreen), rect_height(fullscreen), state->overlay_flash_color);
    // }

    if (state->room_fade_color_motor.color_value.a != 0.0f) {
        gfx_draw_fill_rect(fullscreen.x1, fullscreen.y1, rect_width(fullscreen), rect_height(fullscreen), state->room_fade_color_motor.color_value);
    }
}

static void scene_event_triggered(entity_t* actor, ng_string_t event_name) {
    if (event_name.size == 0) {
        return;
    }

    // printf("Event triggered: %.*s\n", (int)event_name.size, event_name.data);

    static const char* const prefixes[] = { "front/", "back/", "right/", "left/" };
    for (uint32_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i) {
        const char* prefix = prefixes[i];
        size_t len = strlen(prefix);
        if (str_starts_with(event_name, NG_STRING(prefix))) {
            event_name = (ng_string_t){event_name.data + len, event_name.size - len};
            break;
        }
    }

    for (uint32_t i = 0; i < state->vm.vm->threads.count; i++) {
        dink_thread_t* thread = &state->vm.vm->threads.data[i];
        if(thread->state != PAUSED || thread->break_kind != BK_UNTIL_EVENT) continue;
        if(thread->break_object2.type != NGNull && vm_entity_from_value(thread->break_object2) != actor) continue;

        ng_string_t break_event_name = ng_str(thread->break_object);
        if (str_equals(event_name, break_event_name)) {
            thread->break_time = 0.0f;
        }
    }
    
}

static void scene_check_events(void) {
    for(uint32_t i = 0; i < state->entities.count; i++) {
        entity_t* e = &state->entities.data[i];
        if(e->type != ENTITY_TYPE_ACTOR || !e->spine || !e->sprite) continue;
        for (size_t j = 0; j < e->sprite->spine.cur_triggered_event_index; j++) {
            ng_spine_triggered_event_info_t* event = &e->sprite->spine.triggered_events[j];
            scene_event_triggered(e, (ng_string_t){(uint8_t*)event->name.cstr, event->name.len});
        }
    }
}

static uint8_t scene_is_camera_moving(void) {
    if (state->scene.camera_base_zoom_dest != state->scene.camera_base_zoom) {
        return 1;
    }

    float diff_x = fabsf(state->scene.camera_position.x - state->scene.camera_pos_dest.x);
    if (diff_x > 5.0f) {
        return 1;
    }

    float diff_y = fabsf(state->scene.camera_position.y - state->scene.camera_pos_dest.y);
    if (diff_y > 5.0f) {
        return 1;
    }

    if (state->scene.camera_move_motor.enabled || state->scene.camera_zoom_motor.enabled) {
        return 1;
    }

    return 0;
}

static void _scene_remove_entity(entity_t* e) {
    for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
        entity_t* se = state->scene.screen_entities[i];
        if (se == e) {
            ng_swap(entity_t*, state->scene.screen_entities[i], state->scene.screen_entities[state->scene.screen_entities_count - 1]);
            state->scene.screen_entities_count--;
            return;
        }
    }
}

static void scene_add_entity(entity_t* e) {
    if (!e)
        return;

    obj_create_sprite(e);
    _scene_remove_entity(e);
    state->scene.screen_entities[state->scene.screen_entities_count++] = e;
    e->screen_space = 1;
}

static void scene_remove(entity_t* e) {
    _scene_remove_entity(e);
    e->screen_space = 0;
}

static void scene_camera_follow_actor(entity_t* actor, bool instant) {
    if (!actor)
        return;

    if (!state->scene.room) {
        return;
    }

    state->scene.camera_move_motor.enabled = 0;
    state->scene.camera_following_actor = actor;

    if (instant) {
        ng_point_t actor_pos;
        obj_room_position(actor, &actor_pos);
        ng_point_t clamped_pos;
        clamp_camera(&clamped_pos, actor_pos);

        state->scene.camera_pos_dest = clamped_pos;
        state->scene.camera_position = clamped_pos;

        state->scene.snap_camera = 1;
    }

    camera_update(0);
}

static void scene_camera_user_zoom(float zoom) {
    state->scene.camera_zoom_motor.float_value = zoom;
    state->scene.camera_zoom_motor.enabled = 0;
    state->scene.snap_camera = 1;
}

static void scene_master_fade_color_to(color_t color, float duration) {
    ng_motor_from_to_color(&state->scene.master_fade_color_motor, state->scene.master_fade_color_motor.color_value, color, duration, NG_MOTOR_EASING_LINEAR);
}

static void scene_enter_room(uint32_t room_id, uint32_t object_id) {
    // if (state->scene.autofade) {
    //     color_t opaque_white = (color_t){ 1.0f, 1.0f, 1.0f, 1.0f };
    //     GGBaseApp_setFadeColor(&opaque_white);
    // }

    // NGRelease(state->hover_entity);
    state->hover_entity = NULL;
    state->ignore_next_click_time = 0.5f;

    ng_room* target_room = ng_room_by_id(room_id);
    if (!target_room) {
        NG_ASSERT(0 && "Can't find room");
        return;
    }

    if (state->scene.room) {
        ng_room_exit(state->arena, state->scene.room);
    }

    if (state->scene.actor) {
        obj_reset_animation(state->scene.actor);
    }
    state->scene.distortion_enabled = false;

    state->scene.camera_zoom_speed = state->scene.camera_default_zoom_speed;
    state->scene.camera_base_zoom = 1.0f;
    state->scene.camera_base_zoom_dest = 1.0f;
    state->scene.camera_follow_offset.x = 0.0f;
    state->scene.camera_follow_offset.y = 0.0f;
    scene_camera_user_zoom(1.0f);

    // GGRelease(state->scene.camera_move_motor);
    state->scene.camera_move_motor.enabled = false;

    // GGRelease(state->scene.camera_rotate_motor);
    state->scene.camera_rotate_motor.enabled = false;

    // GGRelease(state->scene.camera_zoom_motor);
    state->scene.camera_zoom_motor.enabled = false;

    // GGRelease(state->scene.camera_offset_motor);
    state->scene.camera_offset_motor.enabled = false;

    state->scene.camera_rotate_offset_value.x = 0.0f;
    state->scene.camera_rotate_offset_value.y = 0.0f;
    state->scene.camera_offset_value.x = 0.0f;
    state->scene.camera_offset_value.y = 0.0f;

    // TODO: Dinky_Stdlib_stopMotor(0xFFFFFFFF); // Stop all global motors

    // state->scene.room = target_room;
    ng_rect_t bounds = target_room->camera_bounds;
    ng_point_t initial_cam_pos = {
        .x = (bounds.x1 + bounds.x2) * 0.5f,
        .y = (bounds.y1 + bounds.y2) * 0.5f
    };
    camera_at(initial_cam_pos);

    int32_t initial_set_camera_id = state->scene.set_camera;
    ng_room_enter(state->arena, target_room);

    entity_t* focus_object = vm_get_entity_by_id(object_id);
    state->scene.snap_camera = true;

    if (focus_object) {
        if (state->scene.set_camera == initial_set_camera_id) {
            color_t dummy_color;
            ng_quad_t* hotspot_quad = obj_hotspot(focus_object, &dummy_color);

            ng_point_t target_pos = {
                .x = (hotspot_quad->p1.x + hotspot_quad->p2.x + hotspot_quad->p3.x + hotspot_quad->p4.x) * 0.25f,
                .y = (hotspot_quad->p1.y + hotspot_quad->p2.y + hotspot_quad->p3.y + hotspot_quad->p4.y) * 0.25f
            };

            ng_point_t clamped_pos;
            clamp_camera(&clamped_pos, target_pos);

            state->scene.camera_pos_dest = clamped_pos;
            state->scene.camera_position = clamped_pos;
        }

        camera_update(0);
    }

    // TODO: int32_t expired_actor_count = obj_expire_actors();
    static int CACHE_KEEP_GENERATIONS = 3;
    int32_t keep_generations = state->settings.CACHE_KEEP_GENERATIONS;
    float keep_time = state->settings.CACHE_KEEP_TIME;

    // TODO:
    // if (keep_generations > 0 || (keep_time > (float)expired_actor_count)) {
    //     GGCache_expire(cache, keep_generations, (double)keep_time * 60.0);
    // }

    state->scene.skip_render = true;
    state->scene.entered_room = true;

    if (!state->scene.master_fade_color_motor.enabled && state->scene.autofade) {
        color_t solid_overlay = { 1.0f, 1.0f, 1.0f, 1.0f };
        scene_master_fade_color_to(solid_overlay, 0.0f);

        color_t transparent_overlay = { 0.0f, 0.0f, 0.0f, 0.0f };
        scene_master_fade_color_to(transparent_overlay, 1.0f);
    }
}

static void scene_preload(void) {
    // TODO: scene_preload
    fprintf(stderr, "scene_preload not implemented\n");
}
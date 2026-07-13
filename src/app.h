#define MAC         1
#define WIN         2
#define LINUX       3
#define XBOX        4
#define IOS         5
#define ANDROID     6
#define SWITCH      7
#define PS4         8
#define PS5         9

#define BUTTON_EVENT_ENTER          1
#define BUTTON_EVENT_LOITER         2
#define BUTTON_EVENT_LEAVE          0
#define BUTTON_EVENT_DOWN           3
#define BUTTON_EVENT_UP             4
#define BUTTON_EVENT_DRAG           5
#define BUTTON_EVENT_DRAG_CANCEL    6
#define BUTTON_EVENT_DROP           7

#define HOVER_ENTER         1
#define HOVER_LEAVE         2
#define HOVER_LOITER        3
#define BUTTON_MOUSE_LEFT   1

static void app_state_init(void) {
    state.game.game_speed = 1.0f; 
    state.game.input_state = INPUT_ON; 
    state.game.language = NG_STRING("en");
    state.game.language_vo = NG_STRING("en");
    state.vm.thread_id = (ng_id){0x2710, 0x7fffffff, 0x2710};
    state.next_room_id = (ng_id){0x3d0900, 0x7fffffff, 0x3d0900};
    state.entities.actor_id = (ng_id){0x4c4b40, 0x7fffffff, 0x4c4b40};
    state.entities.object_id = (ng_id){0x5b8d80, 0x7fffffff, 0x5b8d80};
    state.debug.max_width = 600.0f;
}

static uint32_t app_alignments[]={
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT,
};

static int app_flags(void) {
    return app_alignments[NG_CLAMP(state.debug.align, 0, 2)] | state.debug.max_width;
}

static void app_init(void) {
    app_state_init();
    arena_t *arena = arena_init(MB(6));
    state.arena = arena;

    ng_packs_init(arena, state.pack_path);
    ng_pack_data data = ng_packs_read("Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    dink_func_t *boot_root = dink_get_func(dink, "Boot.dinky", "$root$", 0);
    dink_vm_t *vm = vm_init(arena, dink);

    state.default_prefs.data = rwd_read_from_file(arena, NG_STRING("Prefs.json"));
    state.private_prefs.data = rwd_read_from_file(arena, NG_STRING("Save.dat"));
    load_translations(arena);

    stdlib_init();
    corelib_init();
    roomlib_init();
    gamelib_init();
    vmlib_init();
    entitylib_init();
    soundlib_init();
    imagelib_init();

    stm_setup();
    sg_setup(&(sg_desc){
        .environment = sglue_environment(),
        .logger.func = slog_func,
    });
    sgl_setup(&(sgl_desc_t){ .logger.func = slog_func });
    sspine_setup(&(sspine_desc){ .logger.func = slog_func });
    
    simgui_desc_t simgui_desc = { 
        .ini_filename = "imgui.ini",
        .logger.func = slog_func,
    };
    simgui_setup(&simgui_desc);
    igGetIO()->ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    font_init(sapp_dpi_scale());

    state.gfx.pip = sgl_make_pipeline(&(sg_pipeline_desc){
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
            .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA
        }
    });

    state.gfx.pass_action = (sg_pass_action) {
        .colors[0] = {
            .load_action = SG_LOADACTION_CLEAR,
            .clear_value = { 0.0f, 0.0f, 0.0f, 1.0f }
        }
    };

    dbg_init();
    gfx_init();

    state.cursor.image = room_get_image(arena, NG_STRING("GameSheet"), NG_STRING("cursor")); // or touch_cursor

    // init constants
    ng_dict_set(arena, ng_dict(vm->root_table), "PLATFORM", ng_integer(MAC));
    ng_dict_set(arena, ng_dict(vm->root_table), "TEST_BRANCH", ng_integer(0));
    ng_dict_set(arena, ng_dict(vm->root_table), "RESTARTING_GAME", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_X", ng_integer(SCREEN_WIDTH * 0.5f));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_Y", ng_integer(SCREEN_HEIGHT * 0.5f));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_WIDTH", ng_integer(SCREEN_WIDTH));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_HEIGHT", ng_integer(SCREEN_HEIGHT));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_TOP", ng_integer(SCREEN_HEIGHT));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_BOTTOM", ng_integer(0));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_LEFT", ng_integer(0));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_RIGHT", ng_integer(SCREEN_WIDTH));
    ng_dict_set(arena, ng_dict(vm->root_table), "STEAM", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "USING_PACKFILES", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "ENGINE_BUILD_NUM", ng_integer(573));
    ng_dict_set(arena, ng_dict(vm->root_table), "GAME_BUILD_NUM", ng_integer(741)); // read this from userinfo.json
    

    // run boot scripts
    dink_thread_t *thread = vm_new_thread();
    thread->state = RUNNING;
    for (uint32_t i = 0; i < dink->funcs.count; i++) {
        if (strcmp(dink->funcs.data[i].script_name, "Boot.dinky") && !strcmp(dink->funcs.data[i].name, "$root$")) {
            ng_log("*** Execute script: %s\n", dink->funcs.data[i].script_name);
            dink_func_t* f =  &dink->funcs.data[i];
            thread->state = RUNNING;
            vm_run_function(arena, thread, vm_closure(arena, f, 0, thread->vm->root_table));
            if(thread->state != DEAD) {
                NG_ASSERT(0);
            }
        }
    }
    
    thread->state = RUNNING;
    vm_run_function(arena, thread, vm_closure(arena, boot_root, 0, thread->vm->root_table));
    state.thread = thread;

    // enable all debug flags
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_abundant_collectables", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_room_enters", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_gestures", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_room_enters", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_print_idles", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_print_collectables", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_print_input_change", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_collectables", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_jumping", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_framed_people", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_stick_ui", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_selection_offset", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_unframed_pics_in_inventory", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_hint_system", ng_integer(1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_disable_walkbox_filtering", ng_integer(1));
    printf("Game booted!\n");

    _dbg_add_var(NG_STRING("Root table"), state.vm.vm->root_table);

    state.debug.test_font = font_create(thread->vm->arena, "BalsamiqSans-Regular-wc.ttf", 72.f);
    font_add_image(thread->vm->arena, state.debug.test_font, NG_STRING("Ⓐ"), NG_STRING("FontImages:xbox_button_a"), (ng_point_t){-15, -5}, 4);

    state.debug.text = NG_STRING("Ⓐ Making up #{FF00FF}“trials”#{} for each other Ⓐ and writing #{000080}memoirs#{}Ⓐ that no one will read.");
    state.debug.test_render_text = font_text(thread->vm->arena, state.debug.test_font, state.debug.text, app_flags());
}

static void app_event(const sapp_event* event) {
    if(simgui_handle_event(event))
        return;
    // handle events here
    switch(event->type) {
        case SAPP_EVENTTYPE_FOCUSED:
        case SAPP_EVENTTYPE_UNFOCUSED: {
            int focus_state = event->type == SAPP_EVENTTYPE_FOCUSED;
            vm_run_with_args2("_receiveGameFocus", 
                state.vm.vm->root_table, 
                ng_integer(focus_state), 0);
            // scene_pause_game(state ^ 1, 0x100);
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_MOVE: {
            if (state.pan_button_enabled) {
                ng_point_t delta = (ng_point_t){state.pan_pos.x - event->mouse_x,
                                            event->mouse_y - state.pan_pos.y};
                state.gfx.camera_pos = (ng_point_t){state.gfx.camera_pos.x + delta.x,
                                                state.gfx.camera_pos.y - delta.y};
                state.pan_pos = (ng_point_t){event->mouse_x, event->mouse_y};
            }
            state.cursor.pos = window_to_screen((ng_point_t){event->mouse_x, event->mouse_y});
            state.hover_image = scene_find_image_at(state.cursor.pos);
            if(state.game.input_state & INPUT_BUTTONS) {
                ng_button* hover_button = scene_find_button_at(state.cursor.pos);
                if(state.hover_button != hover_button) {
                    // mouse leave
                    if(state.hover_button) {
                        dink_func_closure_t* closure = ng_func(state.hover_button->code);
                        vm_run_with_args(closure, state.vm.vm->root_table, state.hover_button->id, ng_integer(BUTTON_EVENT_LEAVE), 0);
                    }

                    // mouse enter
                    if(hover_button) {
                        dink_func_closure_t* closure = ng_func(hover_button->code);
                        vm_run_with_args(closure, state.vm.vm->root_table, hover_button->id, ng_integer(BUTTON_EVENT_ENTER), 0);
                    }
                    state.hover_button = hover_button;
                } else if(hover_button) {
                    dink_func_closure_t* closure = ng_func(hover_button->code);
                    vm_run_with_args(closure, state.vm.vm->root_table, hover_button->id, ng_integer(BUTTON_EVENT_LOITER), 0);
                }
            }
            ng_room* room = scene_get_room();
            if(room) {
                ng_point_t room_pos = screen_to_room(state.cursor.pos);
                entity_t* e = find_object_at(room_pos);
                if(state.hover_entity != e) {
                    if(state.hover_entity) {
                        // mouse leave
                        vm_run_with_args2("_hoverObject", 
                            state.vm.vm->root_table,
                            ng_integer(HOVER_LEAVE),
                            state.hover_entity->table,
                            ng_point(room_pos.x, room_pos.y), 0);
                    }
                    if(e) {
                        // mouse enter  
                        vm_run_with_args2("_hoverObject", 
                            state.vm.vm->root_table,
                            ng_integer(HOVER_ENTER),
                            e->table,
                            ng_point(room_pos.x, room_pos.y), 0);
                    }
                } else if(e) {
                    vm_run_with_args2("_hoverObject", 
                        state.vm.vm->root_table,
                        ng_integer(HOVER_LOITER),
                        e->table,
                        ng_point(room_pos.x, room_pos.y), 0);
                }
                state.hover_entity = e;
            }
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_DOWN: {
            if (state.pan_enabled) {
                state.pan_button_enabled = true;
                state.pan_pos = (ng_point_t){event->mouse_x, event->mouse_y};
            }
            
            // _receiveClickedDownAt
            ng_point_t room_pos = screen_to_room(state.cursor.pos);
            entity_t* e = find_object_at(room_pos);
            if(e) {
                vm_run_with_args2("_receiveClickedDownAt",
                    state.vm.vm->root_table, 
                    ng_point(state.cursor.pos.x, state.cursor.pos.y),
                    e->table,
                    ng_integer(BUTTON_MOUSE_LEFT), 0);
                
            }

            if(state.game.input_state & INPUT_BUTTONS) {
                if(state.hover_button && !state.hover_button->is_pressed) {
                    dink_func_closure_t* closure = ng_func(state.hover_button->code);
                    vm_run_with_args(closure,
                        closure->table,
                        state.hover_button->id, // button id
                        ng_integer(BUTTON_EVENT_DOWN), // event
                        ng_point(state.cursor.pos.x, state.cursor.pos.y), // pos
                        ng_integer(BUTTON_MOUSE_LEFT), // flags
                        0);
                    state.hover_button->is_pressed = 1;
                }
            }
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_UP: {
            state.pan_button_enabled = false;
            if(state.game.input_state & INPUT_BUTTONS) {
                if(state.hover_button && state.hover_button->is_pressed) {
                    dink_func_closure_t* closure = ng_func(state.hover_button->code);
                    vm_run_with_args(closure,
                        closure->table,
                        state.hover_button->id, // button id
                        ng_integer(BUTTON_EVENT_UP), // event
                        ng_point(state.cursor.pos.x, state.cursor.pos.y), // pos
                        ng_integer(BUTTON_MOUSE_LEFT), // flags
                        0);
                    state.hover_button->is_pressed = 0;
                }
            }
            // _receiveClickedUpAt
            ng_point_t room_pos = screen_to_room(state.cursor.pos);
            entity_t* e = find_object_at(room_pos);
            if(e) {
                vm_run_with_args2("_receiveClickedUpAt",
                    state.vm.vm->root_table, 
                    ng_point(state.cursor.pos.x, state.cursor.pos.y),
                    e->table,
                    ng_integer(BUTTON_MOUSE_LEFT), 0);
                
            }
            break;
        }
        case SAPP_EVENTTYPE_KEY_DOWN:
        case SAPP_EVENTTYPE_KEY_UP:
            switch(event->key_code) {
                case SAPP_KEYCODE_SPACE:
                    state.pan_enabled = event->type == SAPP_EVENTTYPE_KEY_DOWN;
                break;
                case SAPP_KEYCODE_R:
                    if(event->type == SAPP_EVENTTYPE_KEY_DOWN && !state.start) {
                        state.thread->state = RUNNING;
                        vm_run_with_args2("_main", state.thread->vm->root_table, 0);
                        state.start = true;
                    }
                break;
            case SAPP_KEYCODE_ESCAPE:
                sapp_request_quit();
                break;
            default:
                break;
        }
        case SAPP_EVENTTYPE_RESIZED: {
            ng_room* room = scene_get_room();
            vm_run_with_args2("receiveAppLayoutDidChange", room ? room->table : state.thread->vm->root_table, 0);
            break;
        }
        default:
            break;
    }
}

static void app_frame(void) {
    float dw = sapp_widthf();
    float dh = sapp_heightf();
    float dpi = sapp_dpi_scale();

    simgui_new_frame(&(simgui_frame_desc_t){ 
        .width = dw, 
        .height = dh, 
        .delta_time = sapp_frame_duration(), 
        .dpi_scale = dpi
    });

    double frame_time_s = sapp_frame_duration();

    dbg_draw();

    // render room
    sgl_defaults();
    sgl_viewportf(0, 0, dw, dh, true);
    sgl_load_pipeline(state.gfx.pip);
    sgl_enable_texture();
    font_clear_state();
    ng_room *room = scene_get_room();
    ng_room_render(room, state.gfx.camera_pos);

    // render scene
    scene_render();

    if(state.game.input_state & INPUT_CURSOR) {
        // render cursor
        sgl_matrix_mode_modelview();
        sgl_load_identity();
        sgl_translate(state.cursor.pos.x, SCREEN_HEIGHT * sapp_dpi_scale() - state.cursor.pos.y, 0);
        gfx_draw_sprite(state.cursor.image, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
    }

    font_flush();

    if(state.debug.test_render_text && state.debug.test_render_text->char_count) {
        sgl_matrix_mode_modelview();
        sgl_load_identity();
        sgl_translate(120+state.debug.x, 120+state.debug.y, 0);
        sgl_c4f(0.8f, 0.2f, 0.2f, 0.8f);
        sgl_disable_texture();
        sgl_begin_triangle_strip();
        _draw_rect_radius(0, 0, state.debug.max_width, state.debug.test_render_text->bounds_h, 12.f);
        sgl_end();

        font_render_text(state.debug.test_render_text, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
    }

    const sspine_layer_transform tform = {
        .size = { .x = SCREEN_WIDTH, .y = SCREEN_HEIGHT },
    };

    // render
    sg_begin_pass(&(sg_pass){ .action = state.gfx.pass_action, .swapchain = sglue_swapchain() });
    sgl_draw();
    for (int32_t layer = MAX_LAYERS-1; layer >= -1; layer--) {
        sgl_draw_layer(layer);
        sspine_draw_layer(layer, &tform);
    }
    
    simgui_render();
    sg_end_pass();
    sg_commit();

    // update
    frame_time_s *= state.game.game_speed;
    state.game.game_time += frame_time_s;
    ng_motor_update(&state.gfx.zoom_motor, frame_time_s);
    ng_room_update(room, frame_time_s);
    scene_update(frame_time_s);
    vm_run_threads(frame_time_s);
}

static void app_cleanup(void) {
    rwd_sync_prefs();
}

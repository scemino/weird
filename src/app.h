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

static void app_state_init(arena_t *arena) {
	state = ARENA_ALLOC(arena, app_state_t);
	if(!state) {
		fprintf(stderr, "Failed to allocate app state\n");
		exit(1);
	}
    state->game.game_speed = 1.0f; 
    state->game.language = NG_STRING("en");
    state->game.language_vo = NG_STRING("en");
    state->vm.thread_id = (ng_id){0x2710, 0x7fffffff, 0x2710};
    state->next_room_id = (ng_id){0x3d0900, 0x7fffffff, 0x3d0900};
    state->entities.actor_id = (ng_id){0x4c4b40, 0x7fffffff, 0x4c4b40};
    state->entities.object_id = (ng_id){0x5b8d80, 0x7fffffff, 0x5b8d80};
    state->audio.id = (ng_id){0x30d40, 0x7fffffff, 0x30d40};
    state->audio.instance_id = (ng_id){0x30d40, 0x7fffffff, 0x30d40};
    state->scene.device_scale = 1;
    state->scene.effective_max_aspect = sapp_widthf() / sapp_heightf();
    state->scene.virtual_screen_size = (ng_point_t){SCREEN_WIDTH, SCREEN_HEIGHT};
    state->scene.camera_position = (ng_point_t){SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2};
    state->scene.camera_pos_dest = (ng_point_t){SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2};
    state->scene.camera_base_zoom = 1.0f;
    state->scene.camera_base_zoom_dest = 1.0f;
    state->scene.camera_zoom_motor.float_value = 1.0f;
    state->scene.camera_zoom_speed = 1.0f;
}

static uint32_t app_alignments[]={
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT,
};

static void app_update_hover(void) {
    state->hover_image = scene_find_image_at(state->cursor.pos);
    if(state->game.input_state & INPUT_BUTTONS) {
        ng_button* hover_button = scene_find_button_at(state->cursor.pos);
        if(state->hover_button != hover_button) {
            // mouse leave
            if(state->hover_button) {
                dink_func_closure_t* closure = ng_func(state->hover_button->code);
                vm_run_with_args(closure, state->vm.vm->root_table, state->hover_button->id, ng_integer(BUTTON_EVENT_LEAVE), 0);
            }

            // mouse enter
            if(hover_button) {
                dink_func_closure_t* closure = ng_func(hover_button->code);
                vm_run_with_args(closure, state->vm.vm->root_table, hover_button->id, ng_integer(BUTTON_EVENT_ENTER), 0);
            }
            state->hover_button = hover_button;
        } else if(hover_button) {
            dink_func_closure_t* closure = ng_func(hover_button->code);
            vm_run_with_args(closure, state->vm.vm->root_table, hover_button->id, ng_integer(BUTTON_EVENT_LOITER), 0);
        }
    }

    ng_room* room = state->scene.room;
    if(room) {
        ng_point_t room_pos = screen_to_room(state->cursor.pos);
        entity_t* e = room_find_actor_at(room, room_pos, state->actor, 0, 0.0f);
        if(!e) {
            e = find_object_at(room_pos);
        }
        if(state->hover_entity != e) {
            if(state->hover_entity) {
                // mouse leave
                vm_run_with_args2(NG_STRING("_hoverObject"), 
                    state->vm.vm->root_table,
                    ng_integer(HOVER_LEAVE),
                    state->hover_entity->table,
                    ng_point(room_pos.x, room_pos.y), 0);
            }
            if(e) {
                // mouse enter  
                vm_run_with_args2(NG_STRING("_hoverObject"), 
                    state->vm.vm->root_table,
                    ng_integer(HOVER_ENTER),
                    e->table,
                    ng_point(room_pos.x, room_pos.y), 0);
            }
        } else if(e) {
            vm_run_with_args2(NG_STRING("_hoverObject"), 
                state->vm.vm->root_table,
                ng_integer(HOVER_LOITER),
                e->table,
                ng_point(room_pos.x, room_pos.y), 0);
        }
        state->hover_entity = e;
    }
}

static void app_init(void) {
    ng_packs_init(state->arena, state->pack_path);
    ng_pack_data data = ng_packs_read(NG_STRING("Weird.dink"));
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    dink_t *dink = dink_parse(state->arena, data);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = timespec_diff_ns(t1, t0);
    printf("Δt = %f ms\n", ns/1000000.0);

    dink_func_t *boot_root = dink_get_func(dink, "Boot.dinky", "$root$", 0);
    dink_vm_t *vm = vm_init(state->arena, dink);

    state->default_prefs.data = rwd_read_from_file(state->arena, NG_STRING("Prefs.json"));
    settings_init_once();
    // TODO: activate private prefs
    //state->private_prefs.data = rwd_read_from_file(state->arena, NG_STRING("Save.dat"));
    state->private_prefs.data = ng_dictionary(state->arena);
    load_translations(state->arena);

    stm_setup();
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
        .image_pool_size = 256,
        .sampler_pool_size = 256,
    });
    sgl_setup(&(sgl_desc_t){ .logger.func = slog_func });
    
    simgui_desc_t simgui_desc = { 
        .ini_filename = "imgui.ini",
        .logger.func = slog_func,
    };
    simgui_setup(&simgui_desc);
    igGetIO()->ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    state->scene.device_scale = sapp_dpi_scale();
    font_init(state->scene.device_scale);

    state->gfx.pip = sgl_make_pipeline(&(sg_pipeline_desc){
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
            .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA
        }
    });

    state->gfx.pip_blend_add = sgl_make_pipeline(&(sg_pipeline_desc){
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
            .dst_factor_rgb = SG_BLENDFACTOR_ONE
        }
    });

    state->gfx.pass_action = (sg_pass_action) {
        .colors[0] = {
            .load_action = SG_LOADACTION_CLEAR,
            .clear_value = { 0.0f, 0.0f, 0.0f, 1.0f }
        }
    };

    dbg_init();
    gfx_init();
    audio_init();
    audio_load_banks();

    state->cursor.image = room_get_image(state->arena, NG_STRING("GameSheet"), NG_STRING("cursor")); // or touch_cursor

    // init constants
    ng_point_t screen = scene_aspect_size(sapp_widthf(), sapp_heightf(), SCREEN_WIDTH, SCREEN_HEIGHT, MIN_ASPECT_RATIO, state->scene.effective_max_aspect);
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("PLATFORM"), ng_integer(MAC));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("TEST_BRANCH"), ng_integer(0));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("RESTARTING_GAME"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_CENTER_X"), ng_integer(screen.x * 0.5f));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_CENTER_Y"), ng_integer(screen.y * 0.5f));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_WIDTH"), ng_integer(screen.x));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_HEIGHT"), ng_integer(screen.y));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_TOP"), ng_integer(screen.y));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_BOTTOM"), ng_integer(0));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_LEFT"), ng_integer(0));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("SCREEN_RIGHT"), ng_integer(screen.x));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("STEAM"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("USING_PACKFILES"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("ENGINE_BUILD_NUM"), ng_integer(573));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("GAME_BUILD_NUM"), ng_integer(741)); // read this from userinfo.json
    

    // run boot scripts
    dink_thread_t *thread = vm_new_thread();
    thread->state = RUNNING;
    for (uint32_t i = 0; i < dink->funcs.count; i++) {
        if (strcmp(dink->funcs.data[i].script_name, "Boot.dinky") && !strcmp(dink->funcs.data[i].name, "$root$")) {
            ng_log("*** Execute script: %s\n", dink->funcs.data[i].script_name);
            dink_func_t* f =  &dink->funcs.data[i];
            thread->state = RUNNING;
            vm_run_function(state->arena, thread, vm_closure(state->arena, f, 0, thread->vm->root_table));
            if(thread->state != DEAD) {
                NG_ASSERT(0);
            }
        }
    }
    
    thread->state = RUNNING;
    vm_run_function(state->arena, thread, vm_closure(state->arena, boot_root, 0, thread->vm->root_table));
    state->thread = thread;

    // enable all debug flags
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_abundant_collectables"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_show_room_enters"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_show_gestures"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_show_room_enters"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_print_idles"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_print_collectables"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_print_input_change"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_collectables"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_jumping"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_framed_people"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_stick_ui"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_selection_offset"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_unframed_pics_in_inventory"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_hint_system"), ng_integer(1));
    ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_disable_walkbox_filtering"), ng_integer(1));
    printf("Game booted!\n");

    _dbg_add_var(NG_STRING("Root table"), state->vm.vm->root_table);

    state->thread->state = RUNNING;
    vm_run_with_args2(NG_STRING("_main"), state->thread->vm->root_table, 0);
}

static void app_event(const sapp_event* event) {
    if(simgui_handle_event(event))
        return;
    // handle events here
    switch(event->type) {
        case SAPP_EVENTTYPE_FOCUSED:
        case SAPP_EVENTTYPE_UNFOCUSED: {
            int focus_state = event->type == SAPP_EVENTTYPE_FOCUSED;
            vm_run_with_args2(NG_STRING("_receiveGameFocus"), 
                state->vm.vm->root_table, 
                ng_integer(focus_state), 0);
            // scene_pause_game(state ^ 1, 0x100);
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_MOVE: {
            if (state->pan_button_enabled) {
                ng_point_t delta = (ng_point_t){state->pan_pos.x - event->mouse_x,
                                            event->mouse_y - state->pan_pos.y};
                state->scene.camera_position = (ng_point_t){state->scene.camera_position.x + delta.x,
                                                state->scene.camera_position.y - delta.y};
                state->pan_pos = (ng_point_t){event->mouse_x, event->mouse_y};
            }
            state->cursor.pos = window_to_screen((ng_point_t){event->mouse_x, event->mouse_y});
            app_update_hover();
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_DOWN: {
            if (state->pan_enabled) {
                state->pan_button_enabled = true;
                state->pan_pos = (ng_point_t){event->mouse_x, event->mouse_y};
            }
            
            // _receiveClickedDownAt
            ng_point_t room_pos = screen_to_room(state->cursor.pos);
            entity_t* e = room_find_actor_at(state->scene.room, room_pos, state->actor, 0, 0.0f);
            if(!e) {
                e = find_object_at(room_pos);
            }
            vm_run_with_args2(NG_STRING("_receiveClickedDownAt"),
                state->vm.vm->root_table, 
                ng_point(state->cursor.pos.x, state->cursor.pos.y),
                e ? e->table : ng_null(),
                ng_integer(BUTTON_MOUSE_LEFT), 0);
            app_update_hover();

            if(state->game.input_state & INPUT_BUTTONS) {
                if(state->hover_button && !state->hover_button->is_pressed) {
                    dink_func_closure_t* closure = ng_func(state->hover_button->code);
                    vm_run_with_args(closure,
                        closure->table,
                        state->hover_button->id, // button id
                        ng_integer(BUTTON_EVENT_DOWN), // event
                        ng_point(state->cursor.pos.x, state->cursor.pos.y), // pos
                        ng_integer(BUTTON_MOUSE_LEFT), // flags
                        0);
                    state->hover_button->is_pressed = 1;
                }
            }
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_UP: {
            state->pan_button_enabled = false;
            if(state->game.input_state & INPUT_BUTTONS) {
                if(state->hover_button && state->hover_button->is_pressed) {
                    dink_func_closure_t* closure = ng_func(state->hover_button->code);
                    vm_run_with_args(closure,
                        closure->table,
                        state->hover_button->id, // button id
                        ng_integer(BUTTON_EVENT_UP), // event
                        ng_point(state->cursor.pos.x, state->cursor.pos.y), // pos
                        ng_integer(BUTTON_MOUSE_LEFT), // flags
                        0);
                    state->hover_button->is_pressed = 0;
                }
            }
            // _receiveClickedUpAt
            ng_point_t room_pos = screen_to_room(state->cursor.pos);
            entity_t* e = room_find_actor_at(state->scene.room, room_pos, state->actor, 0, 0.0f);
            if(!e) {
                e = find_object_at(room_pos);
            }
            vm_run_with_args2(NG_STRING("_receiveClickedUpAt"),
                    state->vm.vm->root_table, 
                    ng_point(state->cursor.pos.x, state->cursor.pos.y),
                    e ? e->table : ng_null(),
                    ng_integer(BUTTON_MOUSE_LEFT), 0);
                app_update_hover();
            break;
        }
        case SAPP_EVENTTYPE_KEY_DOWN:
        case SAPP_EVENTTYPE_KEY_UP:
            switch(event->key_code) {
                case SAPP_KEYCODE_SPACE:
                    state->pan_enabled = event->type == SAPP_EVENTTYPE_KEY_DOWN;
                break;
            case SAPP_KEYCODE_ESCAPE:
                sapp_request_quit();
                break;
            default:
                break;
        }
        case SAPP_EVENTTYPE_RESIZED: {
            ng_room* room = state->scene.room;
            vm_run_with_args2(NG_STRING("receiveAppLayoutDidChange"), room ? room->table : state->thread->vm->root_table, 0);
            break;
        }
        default:
            break;
    }
}

static void app_frame(void) {
    audio_update();
    float dw = sapp_widthf();
    float dh = sapp_heightf();
    float dpi = sapp_dpi_scale();
    ng_room *room = state->scene.room;

    // update
    double frame_time_s = sapp_frame_duration();
    frame_time_s *= state->game.game_speed;
    state->game.game_time += frame_time_s;
    
    scene_check_events();
    camera_update(frame_time_s);
    ng_room_update(room, frame_time_s);
    scene_update(frame_time_s);
    vm_run_threads(frame_time_s);
    sayline_update(frame_time_s);
    app_update_hover();

    // draw
    simgui_new_frame(&(simgui_frame_desc_t){ .width = dw, .height = dh, .delta_time = sapp_frame_duration(), .dpi_scale = dpi });
    dbg_draw();
    sgl_defaults();

    state->scene.effective_max_aspect = MAX_ASPECT_RATIO;
    if (room && room->room_source_size.y > 0.f) {
        float room_native_aspect = room->room_source_size.x / room->room_source_size.y;
        state->scene.effective_max_aspect = fminf(MAX_ASPECT_RATIO, room_native_aspect);
    }

    ng_rect_t viewport = scene_game_viewport(dw, dh, MIN_ASPECT_RATIO, state->scene.effective_max_aspect);
    sgl_viewportf(viewport.x1, viewport.y1, rect_width(viewport), rect_height(viewport), true);

    sgl_load_pipeline(state->gfx.pip);
    sgl_enable_texture();
    font_clear_state();
    ng_room_render(room);

    scene_render_overlays();

    scene_render();

    if(state->game.input_state & INPUT_CURSOR) {
        // render cursor
        sgl_matrix_mode_modelview();
        sgl_load_identity();
        sgl_translate(state->cursor.pos.x, state->cursor.pos.y, 0);
        gfx_draw_sprite(state->cursor.image, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
    }

    font_flush();

    // render
    sg_begin_pass(&(sg_pass){ .action = state->gfx.pass_action, .swapchain = sglue_swapchain() });
    for (int32_t layer = MAX_LAYERS-1; layer >= -1; layer--) {
        sgl_draw_layer(layer);
    }
    
    simgui_render();
    sg_end_pass();
    sg_commit();
}

static void app_cleanup(void) {
    rwd_sync_prefs();
}

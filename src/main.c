#include "nglib.h"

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

static void app_init(void) {
    arena_t *arena = arena_init(MB(6));
    state.arena = arena;

    ng_packs_init(arena, state.pack_path);
    ng_pack_data data = ng_packs_read("Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    dink_func_t *boot_root = dink_get_func(dink, "Boot.dinky", "$root$", 0);
    dink_vm_t *vm = vm_init(arena, dink);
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
        .logger.func = slog_func
    };
    simgui_setup(&simgui_desc);
    igGetIO()->ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    font_init(sapp_dpi_scale());

    state.pip = sgl_make_pipeline(&(sg_pipeline_desc){
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
            .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA
        }
    });

    state.pass_action = (sg_pass_action) {
        .colors[0] = {
            .load_action = SG_LOADACTION_CLEAR,
            .clear_value = { 0.0f, 0.0f, 0.0f, 1.0f }
        }
    };

    dbg_init();
    gfx_init();

    state.cursor.image = room_get_image(arena, NG_STRING("GameSheet"), NG_STRING("cursor")); // or touch_cursor
    
    // init constants
    ng_dict_set(arena, ng_dict(vm->root_table), "PLATFORM", ng_integer(arena, MAC));
    ng_dict_set(arena, ng_dict(vm->root_table), "TEST_BRANCH", ng_integer(arena, 0));
    ng_dict_set(arena, ng_dict(vm->root_table), "RESTARTING_GAME", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_X", ng_integer(arena, SCREEN_WIDTH * 0.5f));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_Y", ng_integer(arena, SCREEN_HEIGHT * 0.5f));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_WIDTH", ng_integer(arena, SCREEN_WIDTH));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_HEIGHT", ng_integer(arena, SCREEN_HEIGHT));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_TOP", ng_integer(arena, SCREEN_HEIGHT));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_BOTTOM", ng_integer(arena, 0));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_LEFT", ng_integer(arena, 0));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_RIGHT", ng_integer(arena, SCREEN_WIDTH));
    ng_dict_set(arena, ng_dict(vm->root_table), "STEAM", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "USING_PACKFILES", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "ENGINE_BUILD_NUM", ng_integer(arena, 573));
    ng_dict_set(arena, ng_dict(vm->root_table), "GAME_BUILD_NUM", ng_integer(arena, 741)); // read this from userinfo.json
    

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
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_abundant_collectables", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_room_enters", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_gestures", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_room_enters", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_print_idles", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_print_collectables", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_print_input_change", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_collectables", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_jumping", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_framed_people", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_stick_ui", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_selection_offset", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_unframed_pics_in_inventory", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_hint_system", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_disable_walkbox_filtering", ng_integer(arena, 1));
    printf("Game booted!\n");

    _dbg_add_var(NG_STRING("Root table"), state_vm.vm->root_table);
}

static void app_event(const sapp_event* event) {
    if(simgui_handle_event(event))
        return;
    // handle events here
    switch(event->type) {
        case SAPP_EVENTTYPE_FOCUSED:
        case SAPP_EVENTTYPE_UNFOCUSED: {
            int state = event->type == SAPP_EVENTTYPE_FOCUSED;
            vm_run_with_args2("_receiveGameFocus", 
                state_vm.vm->root_table, 
                ng_integer(state_vm.vm->arena, state));
            // scene_pause_game(state ^ 1, 0x100);
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_MOVE: {
            if (state.pan_button_enabled) {
                ng_point_t delta = (ng_point_t){state.pan_pos.x - event->mouse_x,
                                            event->mouse_y - state.pan_pos.y};
                gfx_state.camera_pos = (ng_point_t){gfx_state.camera_pos.x + delta.x,
                                                gfx_state.camera_pos.y - delta.y};
                state.pan_pos = (ng_point_t){event->mouse_x, event->mouse_y};
            }
            state.cursor.pos.x = event->mouse_x * SCREEN_WIDTH / event->window_width;
            state.cursor.pos.y = event->mouse_y * SCREEN_HEIGHT / event->window_height;

            if(game_state.input_state & INPUT_BUTTONS) {
                ng_button* hover_button = 0;
                for (uint32_t i = 0; i < scene_state.buttons.count; i++) {
                    ng_button* btn = scene_state.buttons.data[i];
                    if(btn->deleted)
                        continue;
                    uint8_t is_hover = is_in_button(btn, state.cursor.pos);
                    if(is_hover) {
                        hover_button = btn;
                    }
                    if(is_hover && !btn->is_hover) {
                        // mouse enter
                        dink_func_closure_t* closure = ng_func(btn->code);
                        closure->locals.data[1] = btn->id;
                        closure->locals.data[2] = ng_integer(state_vm.vm->arena, 1);
                        closure->pc = 0;
                        vm_run_function(state_vm.vm->arena, vm_new_thread(), closure);
                    } else if(!is_hover && btn->is_hover) {
                        // mouse leave
                        dink_func_closure_t* closure = ng_func(btn->code);
                        closure->locals.data[1] = btn->id;
                        closure->locals.data[2] = ng_integer(state_vm.vm->arena, 0);
                        closure->pc = 0;
                        vm_run_function(state_vm.vm->arena, vm_new_thread(), closure);
                    }
                    btn->is_hover = is_hover;
                }
                state.hover_button = hover_button;
            }
            ng_room* room = scene_get_room();
            if(room) {
                ng_point_t room_pos = screen_to_room(state.cursor.pos);
                entity_t* e = find_object_at(room_pos);
                if(state.hover_entity != e) {
                    if(state.hover_entity) {
                        // mouse leave
                        vm_run_with_args2("_hoverObject", 
                            state_vm.vm->root_table,
                            ng_integer(state_vm.vm->arena, HOVER_LEAVE),
                            state.hover_entity->table,
                            ng_point(state_vm.vm->arena, room_pos.x, room_pos.y), 0);
                    }
                    if(e) {
                        // mouse enter  
                        vm_run_with_args2("_hoverObject", 
                            state_vm.vm->root_table,
                            ng_integer(state_vm.vm->arena, HOVER_ENTER),
                            e->table,
                            ng_point(state_vm.vm->arena, room_pos.x, room_pos.y), 0);
                    }
                } else if(e) {
                    vm_run_with_args2("_hoverObject", 
                        state_vm.vm->root_table,
                        ng_integer(state_vm.vm->arena, HOVER_LOITER),
                        e->table,
                        ng_point(state_vm.vm->arena, room_pos.x, room_pos.y), 0);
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
                    state_vm.vm->root_table, 
                    ng_point(state_vm.vm->arena, state.cursor.pos.x, state.cursor.pos.y),
                    e->table,
                    ng_integer(state_vm.vm->arena, BUTTON_MOUSE_LEFT), 0);
                
            }

            if(game_state.input_state & INPUT_BUTTONS) {
                for (uint32_t i = 0; i < scene_state.buttons.count; i++) {
                    ng_button* btn = scene_state.buttons.data[i];
                    if(btn->deleted)
                        continue;
                    uint8_t is_hover = is_in_button(btn, state.cursor.pos);
                    if(is_hover && !btn->is_pressed) {
                        dink_func_closure_t* closure = ng_func(btn->code);
                        vm_run_with_args(closure,
                            state_vm.vm->root_table,
                            btn->id, // button id
                            ng_integer(state_vm.vm->arena, BUTTON_EVENT_DOWN), // event
                            ng_point(state_vm.vm->arena, state.cursor.pos.x, state.cursor.pos.y), // pos
                            ng_integer(state_vm.vm->arena, BUTTON_MOUSE_LEFT), // flags
                            0);
                        btn->is_pressed = 1;
                        break;
                    }
                }
            }
            break;
        }
        case SAPP_EVENTTYPE_MOUSE_UP: {
            state.pan_button_enabled = false;
            if(game_state.input_state & INPUT_BUTTONS) {
                for (uint32_t i = 0; i < scene_state.buttons.count; i++) {
                    ng_button* btn = scene_state.buttons.data[i];
                    if(btn->deleted)
                        continue;
                    uint8_t is_hover = is_in_button(btn, state.cursor.pos);
                    if(is_hover && btn->is_pressed) {
                        dink_func_closure_t* closure = ng_func(btn->code);
                        vm_run_with_args(closure,
                            state_vm.vm->root_table,
                            btn->id, // button id
                            ng_integer(state_vm.vm->arena, BUTTON_EVENT_UP), // event
                            ng_point(state_vm.vm->arena, state.cursor.pos.x, state.cursor.pos.y), // pos
                            ng_integer(state_vm.vm->arena, BUTTON_MOUSE_LEFT), // flags
                            0);
                        btn->is_pressed = 0;
                        break;
                    }
                }
            }
            // _receiveClickedUpAt
            ng_point_t room_pos = screen_to_room(state.cursor.pos);
            entity_t* e = find_object_at(room_pos);
            if(e) {
                vm_run_with_args2("_receiveClickedUpAt",
                    state_vm.vm->root_table, 
                    ng_point(state_vm.vm->arena, state.cursor.pos.x, state.cursor.pos.y),
                    e->table,
                    ng_integer(state_vm.vm->arena, BUTTON_MOUSE_LEFT), 0);
                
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
        default:
            break;
    }
}

static void app_frame(void) {

    simgui_new_frame(&(simgui_frame_desc_t){ sapp_width(), sapp_height(), sapp_frame_duration(), sapp_dpi_scale() });

    double frame_time_s = stm_sec(stm_laptime(&state.last_time));
    float dw = sapp_widthf();
    float dh = sapp_heightf();

    dbg_draw();
    
    sgl_viewportf(0, 0, dw, dh, false);
    sgl_defaults();
    sgl_load_pipeline(state.pip);
    sgl_enable_texture();

    font_clear_state();
    
    ng_room *room = scene_get_room();
    ng_room_render(room, gfx_state.camera_pos);
    scene_render();
    sgl_enable_texture();

    sgl_viewportf(0, 0, dw, dh, false);
    sgl_matrix_mode_projection();
    sgl_load_identity();
    sgl_ortho(0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f, -1.0f, +1.0f);
    sgl_matrix_mode_modelview();
    ng_point_t cursor_pos = { 
        .x = state.cursor.pos.x - state.cursor.image->ss_img->frame.size.x * 0.5f,
        .y = state.cursor.pos.y - state.cursor.image->ss_img->frame.size.y * 0.5f };
    if(game_state.input_state & INPUT_CURSOR) {
        gfx_draw_sprite(state.cursor.image, cursor_pos, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
    }
    font_flush();

    const sspine_layer_transform tform = {
        .size = { .x = SCREEN_WIDTH, .y = SCREEN_HEIGHT },
    };

    // render
    sg_begin_pass(&(sg_pass){ .action = state.pass_action, .swapchain = sglue_swapchain() });
    sgl_draw();
    sspine_draw_layer(0, &tform);
    simgui_render();
    sg_end_pass();
    sg_commit();

    frame_time_s *= game_state.game_speed;
    game_state.game_time += frame_time_s;
    ng_motor_update(&gfx_state.zoom_motor, frame_time_s);
    ng_room_update(room, frame_time_s);
    scene_update(frame_time_s);
    vm_run_threads(frame_time_s);
}

int main(int argc, char **argv) {
  if (argc == 2) {
    state.pack_path = argv[1];
    sapp_desc desc = sokol_main(argc, argv);
    // TODO: desc.high_dpi = true;
    desc.window_title = "Weird";
    desc.init_cb = app_init;
    desc.frame_cb = app_frame;
    desc.event_cb = app_event;
    _sapp_macos_run(&desc);
    return 0;
  }
  fprintf(stderr, "Usage: %s <packfile>\n", argv[0]);

  return 1;
}

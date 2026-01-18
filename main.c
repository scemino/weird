#include "nglib.h"

const char* pack_path = 0;

static struct {
    sg_pass_action pass_action;
    sgl_pipeline pip;
    uint64_t last_time;
    arena_t* arena;
    dink_thread_t* thread;
    dink_func_t *system_helpers_main;
    bool start;
} state = {0};

dink_inst_t opcode(enum dink_opcode_t op, uint32_t operand1, uint32_t operand2,
                   uint32_t operand3) {
  return (dink_inst_t){op, operand1, operand2, operand3};
}

static void app_init(void) {
    arena_t *arena = arena_init(MB(6));
    state.arena = arena;

    ng_packs_init(arena, pack_path);
    ng_pack_data data = ng_packs_read(arena, "Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    dink_func_t *boot_root = dink_get_func(dink, "Boot.dinky", "$root$", 0);
    state.system_helpers_main = dink_get_func(dink, "SystemHelpers.dinky", "_main", 0);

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

    gfx_init();
    
    dink_thread_t *thread = vm_new_thread();
    
    // init constants
    ng_dict_set(arena, ng_dict(vm->root_table), "PLATFORM", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "TEST_BRANCH", ng_integer(arena, 0));
    ng_dict_set(arena, ng_dict(vm->root_table), "RESTARTING_GAME", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_X", ng_integer(arena, 640));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_Y", ng_integer(arena, 480));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_WIDTH", ng_integer(arena, 1280));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_HEIGHT", ng_integer(arena, 960));
    ng_dict_set(arena, ng_dict(vm->root_table), "STEAM", ng_integer(arena, 1));

    // run boot scripts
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

    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_room_enters", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_show_gestures", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_print_idles", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "_d_debug_collectables", ng_integer(arena, 1));
    printf("Game booted!\n");
}

static void app_event(const sapp_event* event) {
    // handle events here
    if(event->type == SAPP_EVENTTYPE_KEY_UP) {
        switch(event->key_code) {
            case SAPP_KEYCODE_R:
                if(!state.start) {
                    state.thread->state = RUNNING;
                    vm_run_function(state.arena, state.thread, vm_closure(state.arena, state.system_helpers_main, 0, state.thread->vm->root_table));
                    state.start = true;
                }
                break;
            case SAPP_KEYCODE_ESCAPE:
                sapp_request_quit();
                break;
            default:
                break;
        }
    }
}

static void app_frame(void) {
    double frame_time_s = stm_sec(stm_laptime(&state.last_time));

    float dw = sapp_widthf();
    float dh = sapp_heightf();
    
    sgl_viewport(0, 0, dw, dh, false);
    sgl_defaults();
    sgl_load_pipeline(state.pip);
    sgl_enable_texture();

    font_clear_state();
    
    ng_room *room = scene_get_room();
    ng_room_render(room, scene_state.camera_pos);
    scene_render();
    font_flush();

    if(room) {
        dw = room->room_size.x;
        dh = room->room_size.y;
    }

    const sspine_layer_transform tform = {
        .size = { .x = 1280, .y = 960 },
    };

    // render
    sg_begin_pass(&(sg_pass){ .action = state.pass_action, .swapchain = sglue_swapchain() });
    sgl_draw();
    //sspine_draw_layer(0, &tform);
    sg_end_pass();
    sg_commit();

    frame_time_s *= 10.0f; // speed up time for testing
    game_state.game_time += frame_time_s;
    ng_room_update(room, frame_time_s);
    vm_run_threads(frame_time_s);
}

int main(int argc, char **argv) {
  if (argc == 2) {
    pack_path = argv[1];
    sapp_desc desc = sokol_main(argc, argv);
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

#include "nglib.h"

const char* pack_path = 0;

static struct {
    sg_pass_action pass_action;
    sgl_pipeline pip;
    ng_image* tt_logo;
    ng_motor tt_logo_motor;
    ng_image* lucasfilm;
    ng_motor lucasfilm_motor;
    ng_image* devolver;
    ng_motor devolver_motor;
    uint64_t last_time;
    dink_vm_t *vm;
} state;

dink_inst_t opcode(enum dink_opcode_t op, uint32_t operand1, uint32_t operand2,
                   uint32_t operand3) {
  return (dink_inst_t){op, operand1, operand2, operand3};
}

static void app_init(void) {
    arena_t *arena = arena_init(MB(6));

    // execute $root$ and show functions from LogoScreen.dinky
    ng_packs_init(arena, pack_path);
    ng_pack_data data = ng_packs_read(arena, "Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    dink_func_t *roomhelpers_defineRoom = dink_get_func(dink, "RoomHelpers.dinky", "_defineRoom", 0);
    dink_func_t *logo_root = dink_get_func(dink, "LogoScreen.dinky", "$root$", 0);
    dink_func_t *logo_show = dink_get_func(dink, "LogoScreen.dinky", "show", 0);
    ng_value_t *_r_master_room_list = ng_array(arena);
    dink_vm_t *vm = vm_init(arena, dink);
    state.vm = vm;
    stdlib_init(vm);
    corelib_init(vm);
    roomlib_init(vm);
    gamelib_init(vm);
    vmlib_init(vm);
    entitylib_init(vm);
    ng_dict_set(arena, ng_dict(vm->root_table), "_defineRoom", ng_function(vm->arena, roomhelpers_defineRoom));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_master_room_list", _r_master_room_list);

    dink_thread_t *thread = vm_new_thread(vm);
    vm_run_function(arena, thread, logo_root);

    line_infos_t line_infos;
    line_infos.count = 0;
    // declares constants
    dink_consts_t consts;
    consts.data[0] = NG_STR(arena, "LogoScreen");
    consts.data[1] = NG_STR(arena, "defineRoom");
    consts.count = 2;

    // declare opcodes
    dink_inst_t opcodes[] = {
        opcode(OP_PUSH_VAR, 0, 0, 0), opcode(OP_PUSH_VAR, 0, 0, 1),
        opcode(OP_CALL, 0, 0, 2),
        opcode(OP_RETURN, 0, 0, 0)};
    // and instructions
    dink_insts_t insts;
    memcpy(insts.data, opcodes, sizeof(opcodes));
    insts.count = sizeof(opcodes) / sizeof(opcodes[0]);
    // declare function
    dink_func_t define_all_rooms_func = (dink_func_t){"HPRENMAYZUKWCGNG",
                                    "defineAllRooms",
                                    "DefineRooms.dinky",
                                    0,
                                    0,
                                    0,
                                    0,
                                    (ng_pack_data){0, 0},
                                    line_infos,
                                    consts,
                                    insts};

    stm_setup();
    // setup sokol gfx
    sg_setup(&(sg_desc){
        .environment = sglue_environment(),
        .logger.func = slog_func,
    });
    // setup sokol-gl
    sgl_setup(&(sgl_desc_t){
        .logger.func = slog_func,
    });

    // load sprite
    state.tt_logo = _room_get_image(arena, NG_STRING("LogoScreen"), NG_STRING("ttlogo"));
    state.devolver = _room_get_image(arena, NG_STRING("LogoScreen"), NG_STRING("devolver"));
    state.lucasfilm = _room_get_image(arena, NG_STRING("LogoScreen"), NG_STRING("lucasfilm"));
    ng_motor_alpha_from_to(&state.devolver_motor, 0.0f, 1.0f, 3.0f);
    ng_motor_alpha_from_to(&state.lucasfilm_motor, 0.0f, 1.0f, 4.0f);
    ng_motor_alpha_from_to(&state.tt_logo_motor, 1.0f, 0.0f, 5.0f);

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
    thread->state = RUNNING;
    thread->pc = 0;
    vm_run_function(arena, thread, &define_all_rooms_func);
    ng_value_t *logoScreen = ng_dict_get(ng_dict(vm->root_table), "LogoScreen");
    thread->vm->table = logoScreen;
    thread->state = RUNNING;
    thread->pc = 0;
    vm_run_function(arena, thread, logo_show);
}

static void app_frame(void) {
    double frame_time_s = stm_sec(stm_laptime(&state.last_time));

    const int dw = sapp_width();
    const int dh = sapp_height();
    
    sgl_viewport(0, 0, dw, dh, false);
    sgl_defaults();
    sgl_load_pipeline(state.pip);
    sgl_enable_texture();
    sgl_matrix_mode_projection();
    sgl_ortho(0.0f, (float)1560, (float)960, 0.0f, -1.0f, 1.0f);

    ng_room *room = scene_get_room();
    if(state.tt_logo) {
      gfx_draw_sprite(state.tt_logo, (ng_fvec2){764.f, 500.f}, state.tt_logo_motor.alpha);
      gfx_draw_sprite(state.lucasfilm, (ng_fvec2){764.f, 500.f}, state.lucasfilm_motor.alpha);
      gfx_draw_sprite(state.devolver, (ng_fvec2){764.f, 500.f}, state.devolver_motor.alpha);
    }

    // render
    sg_begin_pass(&(sg_pass){ .action = state.pass_action, .swapchain = sglue_swapchain() });
    sgl_draw();
    sg_end_pass();
    sg_commit();

    ng_motor_update(&state.tt_logo_motor, frame_time_s);
    ng_motor_update(&state.lucasfilm_motor, frame_time_s);
    ng_motor_update(&state.devolver_motor, frame_time_s);

    vm_run_threads(state.vm, frame_time_s);
}

int main(int argc, char **argv) {
  if (argc == 2) {
    pack_path = argv[1];
    sapp_desc desc = sokol_main(argc, argv);
    desc.window_title = "Weird";
    desc.init_cb = app_init;
    desc.frame_cb = app_frame;
    _sapp_macos_run(&desc);
    return 0;
  }
  fprintf(stderr, "Usage: %s <packfile>\n", argv[0]);

  return 1;
}

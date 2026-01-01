#include "nglib.h"

const char* pack_path = 0;

static struct {
    sg_pass_action pass_action;
    sgl_pipeline pip;
    uint64_t last_time;
    dink_vm_t *vm;
    arena_t* arena;
    dink_thread_t* thread;
    dink_func_t *scrapbook_open;
    bool start;
} state;

dink_inst_t opcode(enum dink_opcode_t op, uint32_t operand1, uint32_t operand2,
                   uint32_t operand3) {
  return (dink_inst_t){op, operand1, operand2, operand3};
}

static void app_init(void) {
    arena_t *arena = arena_init(MB(6));
    state.arena = arena;

    // execute $root$ and show functions from LogoScreen.dinky
    ng_packs_init(arena, pack_path);
    ng_pack_data data = ng_packs_read(arena, "Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    dink_func_t *roomhelpers_defineObject = dink_get_func(dink, "ObjectHelpers.dinky", "_defineObject", 0);
    dink_func_t *roomhelpers_defineRoom = dink_get_func(dink, "RoomHelpers.dinky", "_defineRoom", 0);
    dink_func_t *roomhelpers_receiveEnterRoom = dink_get_func(dink, "RoomHelpers.dinky", "_receiveEnterRoom", 0);
    dink_func_t *scrapbook_root = dink_get_func(dink, "Scrapbook.dinky", "$root$", 0);
    dink_func_t *inventoryui_root = dink_get_func(dink, "InventoryUI.dinky", "$root$", 0);
    dink_func_t *scrapbook_open = dink_get_func(dink, "Scrapbook.dinky", 0, "FLRABNETMKVTWFJP");
    dink_func_t *helpers_closeupsAllowed = dink_get_func(dink, "Helpers.dinky", "closeupsAllowed", 0);
    dink_func_t *helpers_root = dink_get_func(dink, "Helpers.dinky", "$root$", 0);
    dink_func_t *helpers_showInventoryIcon = dink_get_func(dink, "Helpers.dinky", "showInventoryIcon", 0);
    dink_func_t *defineSounds2_root = dink_get_func(dink, "DefineSounds2.dinky", "$root$", 0);
    dink_func_t *helpers_startCloseup = dink_get_func(dink, "Helpers.dinky", "startCloseup", 0);
    dink_func_t *inventoryui_closeInventory = dink_get_func(dink, "InventoryUI.dinky", "closeInventory", 0);
    dink_func_t *systemhelpers_root = dink_get_func(dink, "SystemHelpers.dinky", "$root$", 0);
    dink_func_t *systemhelpers_main = dink_get_func(dink, "SystemHelpers.dinky", "_main", 0);
    dink_func_t *boot_root = dink_get_func(dink, "Boot.dinky", "$root$", 0);
    dink_func_t *boot_main = dink_get_func(dink, "Boot.dinky", "main", 0);
    state.scrapbook_open = scrapbook_open;  
    ng_value_t *_r_master_room_list = ng_array(arena);
    dink_vm_t *vm = vm_init(arena, dink);
    state.vm = vm;
    stdlib_init();
    corelib_init();
    roomlib_init();
    gamelib_init();
    vmlib_init();
    entitylib_init();
    soundlib_init();
    imagelib_init();
    ng_dict_set(arena, ng_dict(vm->root_table), "_defineObject", ng_function(vm->arena, vm_closure(arena, roomhelpers_defineObject, 0)));
    ng_dict_set(arena, ng_dict(vm->root_table), "_defineRoom", ng_function(vm->arena, vm_closure(arena, roomhelpers_defineRoom, 0)));
    ng_dict_set(arena, ng_dict(vm->root_table), "_receiveEnterRoom", ng_function(vm->arena, vm_closure(arena, roomhelpers_receiveEnterRoom, 0)));
    ng_dict_set(arena, ng_dict(vm->root_table), "closeupsAllowed", ng_function(vm->arena, vm_closure(arena, helpers_closeupsAllowed, 0)));
    ng_dict_set(arena, ng_dict(vm->root_table), "startCloseup", ng_function(vm->arena, vm_closure(arena, helpers_startCloseup, 0)));
    ng_dict_set(arena, ng_dict(vm->root_table), "closeInventory", ng_function(vm->arena, vm_closure(arena, inventoryui_closeInventory, 0)));
    ng_dict_set(arena, ng_dict(vm->root_table), "showInventoryIcon", ng_function(vm->arena, vm_closure(arena, helpers_showInventoryIcon, 0)));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_master_room_list", _r_master_room_list);
    ng_dict_set(arena, ng_dict(vm->root_table), "currentRoom", ng_null(arena));
    ng_dict_set(arena, ng_dict(vm->root_table), "selectedActor", ng_null(arena));

    dink_thread_t *thread = vm_new_thread();
    vm_run_function(arena, thread, vm_closure(arena, scrapbook_root, 0));
    thread->state = RUNNING;
    vm_run_function(arena, thread, vm_closure(arena, inventoryui_root, 0));

    line_infos_t line_infos;
    line_infos.count = 0;
    // declares constants
    dink_consts_t consts;
    consts.data[0] = NG_STR(arena, "Scrapbook");
    consts.data[1] = NG_STR(arena, "defineRoom");
    consts.count = 2;

    // declare opcodes
    dink_inst_t opcodes[] = {
        opcode(OP_PUSH_VAR, 0, 0, 0), opcode(OP_PUSH_VAR, 0, 0, 1),
        opcode(OP_CALL, 0, 0, 1),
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
    vm_run_function(arena, thread, vm_closure(arena, defineSounds2_root, 0));
    
    ng_dict_set(arena, ng_dict(vm->root_table), "PLATFORM", ng_integer(arena, 2));
    ng_dict_set(arena, ng_dict(vm->root_table), "TEST_BRANCH", ng_integer(arena, 0));
    ng_dict_set(arena, ng_dict(vm->root_table), "RESTARTING_GAME", ng_integer(arena, 1));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_X", ng_integer(arena, 640));
    ng_dict_set(arena, ng_dict(vm->root_table), "SCREEN_CENTER_Y", ng_integer(arena, 480));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_image_inventory", ng_null(arena));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_image_inventory_hover", ng_null(arena));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_image_inventory_btn_prompt", ng_null(arena));

    for (uint32_t i = 0; i < dink->funcs.count; i++) {
        if (!strcmp(dink->funcs.data[i].name, "$root$")) {
            dink_func_t* f =  &dink->funcs.data[i];
            thread->state = RUNNING;
            vm_run_function(arena, thread, vm_closure(arena, f, 0));
        }
    }
    thread->state = RUNNING;
    vm_run_function(arena, thread, vm_closure(arena, &define_all_rooms_func, 0));
    ng_value_t *scrapbook = ng_dict_get(ng_dict(vm->root_table), "Scrapbook");
    thread->vm->table = scrapbook;
    state.thread = thread;
    ng_dict_set(arena, ng_dict(vm->root_table), "currentRoom", scrapbook);
}

static void app_event(const sapp_event* event) {
    // handle events here
    if(event->type == SAPP_EVENTTYPE_KEY_UP) {
        switch(event->key_code) {
            case SAPP_KEYCODE_R:
                if(!state.start) {
                    state.thread->state = RUNNING;
                    vm_run_function(state.arena, state.thread, vm_closure(state.arena, state.scrapbook_open, 0));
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

    const int dw = sapp_width();
    const int dh = sapp_height();
    
    sgl_viewport(0, 0, dw, dh, false);
    sgl_defaults();
    sgl_load_pipeline(state.pip);
    sgl_enable_texture();
    
    ng_room *room = scene_get_room();
    ng_room_render(room);

    // render
    sg_begin_pass(&(sg_pass){ .action = state.pass_action, .swapchain = sglue_swapchain() });
    sgl_draw();
    sg_end_pass();
    sg_commit();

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

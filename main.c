#include "nglib.h"

const char* pack_path = 0;
static struct {
    sg_pass_action pass_action;
    sg_sampler smp;
    sgl_pipeline pip;
    ng_spritesheet spritesheet;
    ng_spritesheet_image* tt_logo;
} state;

dink_inst_t opcode(enum dink_opcode_t op, uint32_t operand1, uint32_t operand2,
                   uint32_t operand3) {
  return (dink_inst_t){op, operand1, operand2, operand3};
}

static void ng_pack_list(ng_pack *pack) {
  map_iter_t iter = map_iter(pack->files);
  const char *key;
  while ((key = map_next(&pack->files, &iter))) {
    ng_pack_file_info *info = (ng_pack_file_info *)map_get(&pack->files, key);
    printf("'%s' -> (%u, %u)\n", key, info->offset, info->len);
  }
}

static ng_spritesheet_image *ng_ss_get(ng_spritesheet* spritesheet, const char* name) {
  for (size_t i = 0; i < spritesheet->images.count; i++) {
    if(!strcmp(spritesheet->images.data[i].name.data, name)) return &spritesheet->images.data[i];
  }
  return 0;
} 

static void app_init(void) {
    arena_t *arena = arena_init(MB(6));

    // execute $root$ and show functions from LogoScreen.dinky
    ng_packs *packs = ng_packs_init(arena, pack_path);
    ng_pack_data data = ng_packs_read(arena, packs, "Weird.dink");
    dink_t *dink = dink_parse(arena, data);

    dink_func_t *roomhelpers_defineRoom = dink_get_func(dink, "RoomHelpers.dinky", "_defineRoom", 0);
    dink_func_t *logo_root = dink_get_func(dink, "LogoScreen.dinky", "$root$", 0);
    dink_func_t *logo_show = dink_get_func(dink, "LogoScreen.dinky", "show", 0);
    ng_value_t *_r_master_room_list = ng_array(arena);
    dink_vm_t *vm = vm_init(arena, packs, dink);
    stdlib_init(vm);
    corelib_init(vm);
    roomlib_init(vm);
    gamelib_init(vm);
    vmlib_init(vm);
    ng_dict_set(arena, ng_dict(vm->root_table), "_defineRoom", ng_function(vm->arena, roomhelpers_defineRoom));
    ng_dict_set(arena, ng_dict(vm->root_table), "_r_master_room_list", _r_master_room_list);
    vm_run_function(arena, vm, logo_root);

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

    // setup sokol gfx
    sg_setup(&(sg_desc){
        .environment = sglue_environment(),
        .logger.func = slog_func,
    });
    // setup sokol-gl
    sgl_setup(&(sgl_desc_t){
        .logger.func = slog_func,
    });

    // load texture
    ng_pack_data logo_data = ng_packs_read(arena, packs, "LogoScreen0-hd.ktxbz");
    ng_value_t *j_spritesheet = ng_packs_read_dict(arena, packs, "LogoScreen0-hd.json");
    ng_dictionary_t *j_spritesheet_obj = ng_dict(j_spritesheet);
    _ng_read_spritesheet(j_spritesheet_obj, &state.spritesheet);
    ng_load_ktx_data(logo_data, "LogoScreen0-hd.ktxbz", state.spritesheet.image);
    state.tt_logo = ng_ss_get(&state.spritesheet, "ttlogo");

    // and sampler
    state.smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_NEAREST,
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

    vm_run_function(arena, vm, &define_all_rooms_func);
    vm_run_function(arena, vm, logo_show);
}

static void gfx_draw_sprite(sg_image img, ng_spritesheet_image* sprite) {
  sgl_texture(img, state.smp);

  sg_image_desc desc = sg_query_image_desc(img);
  float tx0 = (float)(sprite->frame.pos.x) / desc.width;
  float ty0 = (float)(sprite->frame.pos.y) / desc.height;
  float tx1 = tx0 + (float)(sprite->frame.size.x) / desc.width;
  float ty1 = ty0 + (float)(sprite->frame.size.y) / desc.height;
  
  sgl_begin_quads();
  sgl_v2f_t2f( -1.0f, -1.0f,  tx0, ty1);
  sgl_v2f_t2f(  1.0f, -1.0f,  tx1, ty1);
  sgl_v2f_t2f(  1.0f,  1.0f,  tx1, ty0);
  sgl_v2f_t2f( -1.0f,  1.0f,  tx0, ty0);
  sgl_end();
}

static void app_frame(void) {
    const int dw = sapp_width();
    const int dh = sapp_height();
    
    sgl_viewport(0, 0, dw, dh, true);
    sgl_defaults();
    sgl_load_pipeline(state.pip);
    sgl_enable_texture();

    ng_room *room = scene_get_room();
    if(state.tt_logo) {
      gfx_draw_sprite(state.spritesheet.image, state.tt_logo);
    }

    // render
    sg_begin_pass(&(sg_pass){ .action = state.pass_action, .swapchain = sglue_swapchain() });
    sgl_draw();
    sg_end_pass();
    sg_commit();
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

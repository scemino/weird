#define backend_window_width sapp_width
#define backend_window_height sapp_height
#define backend_window_widthf sapp_widthf
#define backend_window_heightf sapp_heightf
#define backend_window_dpi_scale sapp_dpi_scale
#define backend_frame_duration sapp_frame_duration
#define backend_quit sapp_quit
#define backend_is_fullscreen sapp_is_fullscreen
#define backend_toggle_fullscreen sapp_toggle_fullscreen
#define backend_timer_setup stm_setup

static void backend_renderer_setup(void) {
	sg_setup(&(sg_desc){
		.environment = sglue_environment(),
		.logger.func = slog_func,
		.view_pool_size = 512,
		.image_pool_size = 512,
		.sampler_pool_size = 256,
	});
	sgl_setup(&(sgl_desc_t){.logger.func = slog_func});
}

static void backend_imgui_setup(void) {
	simgui_setup(&(simgui_desc_t){
		.ini_filename = "imgui.ini",
		.logger.func = slog_func,
	});
}

static void backend_imgui_new_frame(float width, float height, float dpi, double delta_time) {
	simgui_new_frame(&(simgui_frame_desc_t){
		.width = width,
		.height = height,
		.delta_time = delta_time,
		.dpi_scale = dpi,
	});
}

static void backend_render_begin(void) {
	sg_begin_pass(&(sg_pass){
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
		},
		.swapchain = sglue_swapchain(),
	});
}

static void backend_render_layer(int layer) {
	sgl_draw_layer(layer);
}

static void backend_imgui_render(void) {
	simgui_render();
}

static void backend_request_screenshot(void) {
}

static void backend_render_end(void) {
	sg_end_pass();
	sg_commit();
}

static void backend_debug_init(void) {
	sgimgui_setup(&(sgimgui_desc_t){0});
}

static void backend_debug_menu(void) {
	if (igBeginMenu("sokol-gfx")) {
		sgimgui_draw_buffer_menu_item("Buffers");
		sgimgui_draw_image_menu_item("Images");
		sgimgui_draw_sampler_menu_item("Samplers");
		sgimgui_draw_shader_menu_item("Shaders");
		sgimgui_draw_pipeline_menu_item("Pipelines");
		sgimgui_draw_view_menu_item("Views");
		sgimgui_draw_capture_menu_item("Calls");
		sgimgui_draw_capabilities_menu_item("Capabilities");
		sgimgui_draw_frame_stats_menu_item("Frame Stats");
		igEndMenu();
	}
}

static void backend_debug_draw(void) {
	sgimgui_draw();
}

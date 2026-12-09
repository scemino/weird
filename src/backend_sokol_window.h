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
#define backend_show_mouse sapp_show_mouse

static backend_texture_t backend_postprocess_texture;
static sg_image backend_postprocess_color_image;
static sg_view backend_postprocess_attachment;
static sg_view backend_postprocess_resolve_attachment;
static sg_image backend_postprocess_depth_image;
static sg_view backend_postprocess_depth_attachment;
static int backend_postprocess_width, backend_postprocess_height;
static bool backend_postprocess_active;
static bool backend_postprocess_has_depth;
static bool backend_postprocess_has_msaa;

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

static void backend_sokol_resize_postprocess(int width, int height) {
	if (backend_postprocess_texture.image.id && backend_postprocess_width == width &&
		backend_postprocess_height == height)
		return;

	if (backend_postprocess_attachment.id)
		sg_destroy_view(backend_postprocess_attachment);
	if (backend_postprocess_resolve_attachment.id)
		sg_destroy_view(backend_postprocess_resolve_attachment);
	if (backend_postprocess_depth_attachment.id)
		sg_destroy_view(backend_postprocess_depth_attachment);
	if (backend_postprocess_texture.view.id)
		sg_destroy_view(backend_postprocess_texture.view);
	if (backend_postprocess_depth_image.id)
		sg_destroy_image(backend_postprocess_depth_image);
	if (backend_postprocess_color_image.id &&
		backend_postprocess_color_image.id != backend_postprocess_texture.image.id)
		sg_destroy_image(backend_postprocess_color_image);
	if (backend_postprocess_texture.image.id)
		sg_destroy_image(backend_postprocess_texture.image);

	sg_desc defaults = sg_query_desc();
	int sample_count = defaults.environment.defaults.sample_count;
	backend_postprocess_has_msaa = sample_count > 1;
	backend_postprocess_texture.image = sg_make_image(&(sg_image_desc){
		.width = width,
		.height = height,
		.pixel_format = defaults.environment.defaults.color_format,
		.sample_count = backend_postprocess_has_msaa ? 1 : sample_count,
		.usage.color_attachment = !backend_postprocess_has_msaa,
		.usage.resolve_attachment = backend_postprocess_has_msaa,
		.label = "postprocess-resolve",
	});
	backend_postprocess_color_image = backend_postprocess_texture.image;
	if (backend_postprocess_has_msaa) {
		backend_postprocess_color_image = sg_make_image(&(sg_image_desc){
			.width = width,
			.height = height,
			.pixel_format = defaults.environment.defaults.color_format,
			.sample_count = sample_count,
			.usage.color_attachment = true,
			.label = "postprocess-source",
		});
		backend_postprocess_resolve_attachment = sg_make_view(&(sg_view_desc){
			.resolve_attachment.image = backend_postprocess_texture.image,
			.label = "postprocess-resolve-attachment",
		});
	}
	backend_postprocess_texture.view = sg_make_view(&(sg_view_desc){
		.texture.image = backend_postprocess_texture.image,
		.label = "postprocess-source-sampler",
	});
	backend_postprocess_attachment = sg_make_view(&(sg_view_desc){
		.color_attachment.image = backend_postprocess_color_image,
		.label = "postprocess-source-attachment",
	});
	backend_postprocess_has_depth = defaults.environment.defaults.depth_format != SG_PIXELFORMAT_NONE;
	if (backend_postprocess_has_depth) {
		backend_postprocess_depth_image = sg_make_image(&(sg_image_desc){
			.width = width,
			.height = height,
			.pixel_format = defaults.environment.defaults.depth_format,
			.sample_count = sample_count,
			.usage.depth_stencil_attachment = true,
			.label = "postprocess-depth",
		});
		backend_postprocess_depth_attachment = sg_make_view(&(sg_view_desc){
			.depth_stencil_attachment.image = backend_postprocess_depth_image,
			.label = "postprocess-depth-attachment",
		});
	}
	if (sg_query_image_state(backend_postprocess_texture.image) != SG_RESOURCESTATE_VALID ||
		sg_query_image_state(backend_postprocess_color_image) != SG_RESOURCESTATE_VALID ||
		sg_query_view_state(backend_postprocess_texture.view) != SG_RESOURCESTATE_VALID ||
		sg_query_view_state(backend_postprocess_attachment) != SG_RESOURCESTATE_VALID ||
		(backend_postprocess_has_msaa &&
		 sg_query_view_state(backend_postprocess_resolve_attachment) != SG_RESOURCESTATE_VALID) ||
		(backend_postprocess_has_depth &&
		 (sg_query_image_state(backend_postprocess_depth_image) != SG_RESOURCESTATE_VALID ||
		  sg_query_view_state(backend_postprocess_depth_attachment) != SG_RESOURCESTATE_VALID))) {
		fprintf(stderr, "Failed to create postprocess render target\n");
		exit(1);
	}
	backend_postprocess_width = width;
	backend_postprocess_height = height;
}

static void backend_render_begin(void) {
	backend_postprocess_active = false;
	sg_begin_pass(&(sg_pass){
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
		},
		.swapchain = sglue_swapchain(),
	});
}

static void backend_render_begin_postprocess(void) {
	int width = backend_window_width();
	int height = backend_window_height();
	if (width <= 0 || height <= 0) {
		backend_render_begin();
		return;
	}
	backend_sokol_resize_postprocess(width, height);
	backend_postprocess_active = true;
	sg_pass pass = {
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.store_action = backend_postprocess_has_msaa ? SG_STOREACTION_DONTCARE : SG_STOREACTION_STORE,
			.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
		},
		.action.depth = {
			.load_action = SG_LOADACTION_CLEAR,
			.clear_value = 1.0f,
		},
		.attachments.colors[0] = backend_postprocess_attachment,
	};
	if (backend_postprocess_has_msaa)
		pass.attachments.resolves[0] = backend_postprocess_resolve_attachment;
	if (backend_postprocess_has_depth)
		pass.attachments.depth_stencil = backend_postprocess_depth_attachment;
	sg_begin_pass(&pass);
}

static void backend_render_prepare(void) {}

static backend_texture_t backend_render_texture(void) {
	return backend_postprocess_texture;
}

static void backend_render_effect(void) {
	if (!backend_postprocess_active)
		return;
	sg_end_pass();
	sg_begin_pass(&(sg_pass){
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
		},
		.swapchain = sglue_swapchain(),
	});
	backend_render_layer(-2);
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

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

#include "backend_sokol_lighting.glsl.h"
#include "backend_sokol_spyglass.glsl.h"
#if !defined(MAX_LAYERS)
#define MAX_LAYERS (11)
#endif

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

/* Lighting: the light group renders into its own target, then a fullscreen
 * composite applies the PostProcessLighting grade. */
static sg_image backend_light_image;
static sg_image backend_light_color_image;
static sg_view backend_light_attachment;
static sg_view backend_light_resolve_attachment;
static backend_texture_t backend_light_texture;
static int backend_light_width, backend_light_height;
static bool backend_light_has_msaa;
static sg_pipeline backend_lighting_pipeline;
static sg_buffer backend_lighting_quad;
static bool backend_sokol_lighting_enabled;

/* Post-process spyglass and the intermediate targets used to chain
 * distortion -> spyglass -> lighting passes. */
static sg_pipeline backend_spyglass_pipeline;
static sg_sampler backend_spyglass_sampler;
static bool backend_sokol_spyglass_enabled;
static backend_spyglass_params_t backend_sokol_spyglass_params;
static backend_texture_t backend_sokol_spyglass_normal;
static backend_texture_t backend_sokol_spyglass_overlay;
static sg_image backend_effect_image[2];
static sg_view backend_effect_attachment[2];
static backend_texture_t backend_effect_texture[2];
static int backend_effect_width, backend_effect_height;

static void backend_sokol_lighting_init(void) {
	backend_lighting_pipeline = sg_make_pipeline(&(sg_pipeline_desc){
		.shader = sg_make_shader(lighting_shader_desc(sg_query_backend())),
		.layout.buffers[0].stride = 4 * sizeof(float),
		.layout.attrs[ATTR_lighting_position] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 0},
		.layout.attrs[ATTR_lighting_texcoord] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 8},
		.label = "lighting-composite",
	});
	float quad[] = {
		-1.0f, -1.0f, 0.0f, 1.0f,
		 1.0f, -1.0f, 1.0f, 1.0f,
		 1.0f,  1.0f, 1.0f, 0.0f,
		-1.0f, -1.0f, 0.0f, 1.0f,
		 1.0f,  1.0f, 1.0f, 0.0f,
		-1.0f,  1.0f, 0.0f, 0.0f,
	};
	backend_lighting_quad = sg_make_buffer(&(sg_buffer_desc){
		.data = {.ptr = quad, .size = sizeof(quad)},
		.label = "lighting-quad",
	});
	if (!backend_lighting_pipeline.id || !backend_lighting_quad.id) {
		fprintf(stderr, "Failed to create lighting composite resources\n");
		exit(1);
	}
}

static void backend_sokol_spyglass_init(void) {
	backend_spyglass_pipeline = sg_make_pipeline(&(sg_pipeline_desc){
		.shader = sg_make_shader(spyglass_shader_desc(sg_query_backend())),
		.layout.buffers[0].stride = 4 * sizeof(float),
		.layout.attrs[ATTR_spyglass_position] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 0},
		.layout.attrs[ATTR_spyglass_texcoord] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 8},
		.label = "spyglass",
	});
	backend_spyglass_sampler = sg_make_sampler(&(sg_sampler_desc){
		.min_filter = SG_FILTER_LINEAR,
		.mag_filter = SG_FILTER_LINEAR,
		.mipmap_filter = SG_FILTER_LINEAR,
		.wrap_u = SG_WRAP_REPEAT,
		.wrap_v = SG_WRAP_REPEAT,
		.label = "spyglass-sampler",
	});
	if (!backend_spyglass_pipeline.id || !backend_spyglass_sampler.id) {
		fprintf(stderr, "Failed to create spyglass composite resources\n");
		exit(1);
	}
}

static void backend_renderer_setup(void) {
	sg_setup(&(sg_desc){
		.environment = sglue_environment(),
		.logger.func = slog_func,
		.view_pool_size = 512,
		.image_pool_size = 512,
		.sampler_pool_size = 256,
	});
	sgl_setup(&(sgl_desc_t){.logger.func = slog_func});
	backend_sokol_lighting_init();
	backend_sokol_spyglass_init();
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
	for (int i = 0; i < 2; i++) {
		if (backend_effect_attachment[i].id)
			sg_destroy_view(backend_effect_attachment[i]);
		if (backend_effect_texture[i].view.id)
			sg_destroy_view(backend_effect_texture[i].view);
		if (backend_effect_texture[i].image.id)
			sg_destroy_image(backend_effect_texture[i].image);
		backend_effect_attachment[i] = (sg_view){0};
		backend_effect_texture[i] = (backend_texture_t){0};
	}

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
	for (int i = 0; i < 2; i++) {
		backend_effect_texture[i].image = sg_make_image(&(sg_image_desc){
			.width = width,
			.height = height,
			.pixel_format = defaults.environment.defaults.color_format,
			.sample_count = 1,
			.usage.color_attachment = true,
			.label = "postprocess-effect",
		});
		backend_effect_texture[i].view = sg_make_view(&(sg_view_desc){
			.texture.image = backend_effect_texture[i].image,
			.label = "postprocess-effect-sampler",
		});
		backend_effect_attachment[i] = sg_make_view(&(sg_view_desc){
			.color_attachment.image = backend_effect_texture[i].image,
			.label = "postprocess-effect-attachment",
		});
		if (sg_query_image_state(backend_effect_texture[i].image) != SG_RESOURCESTATE_VALID ||
			sg_query_view_state(backend_effect_texture[i].view) != SG_RESOURCESTATE_VALID ||
			sg_query_view_state(backend_effect_attachment[i]) != SG_RESOURCESTATE_VALID) {
			fprintf(stderr, "Failed to create postprocess effect target\n");
			exit(1);
		}
	}
	backend_postprocess_width = width;
	backend_postprocess_height = height;
	backend_effect_width = width;
	backend_effect_height = height;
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

static void backend_sokol_begin_postprocess_pass(void) {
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

static void backend_render_begin_postprocess(void) {
	int width = backend_window_width();
	int height = backend_window_height();
	if (width <= 0 || height <= 0) {
		backend_render_begin();
		return;
	}
	backend_sokol_resize_postprocess(width, height);
	backend_postprocess_active = true;
	backend_sokol_begin_postprocess_pass();
}

static void backend_render_prepare(void) {}

static backend_texture_t backend_render_texture(void) {
	return backend_postprocess_texture;
}

static void backend_sokol_resize_light(int width, int height) {
	if (backend_light_image.id && backend_light_width == width && backend_light_height == height)
		return;
	if (backend_light_attachment.id)
		sg_destroy_view(backend_light_attachment);
	if (backend_light_resolve_attachment.id)
		sg_destroy_view(backend_light_resolve_attachment);
	if (backend_light_texture.view.id)
		sg_destroy_view(backend_light_texture.view);
	if (backend_light_color_image.id && backend_light_color_image.id != backend_light_image.id)
		sg_destroy_image(backend_light_color_image);
	if (backend_light_image.id)
		sg_destroy_image(backend_light_image);

	sg_desc defaults = sg_query_desc();
	int sample_count = defaults.environment.defaults.sample_count;
	backend_light_has_msaa = sample_count > 1;
	backend_light_image = sg_make_image(&(sg_image_desc){
		.width = width,
		.height = height,
		.pixel_format = defaults.environment.defaults.color_format,
		.sample_count = backend_light_has_msaa ? 1 : sample_count,
		.usage.color_attachment = !backend_light_has_msaa,
		.usage.resolve_attachment = backend_light_has_msaa,
		.label = "light-resolve",
	});
	backend_light_color_image = backend_light_image;
	if (backend_light_has_msaa) {
		backend_light_color_image = sg_make_image(&(sg_image_desc){
			.width = width,
			.height = height,
			.pixel_format = defaults.environment.defaults.color_format,
			.sample_count = sample_count,
			.usage.color_attachment = true,
			.label = "light-source",
		});
		backend_light_resolve_attachment = sg_make_view(&(sg_view_desc){
			.resolve_attachment.image = backend_light_image,
			.label = "light-resolve-attachment",
		});
	}
	backend_light_texture = (backend_texture_t){
		.image = backend_light_image,
		.view = sg_make_view(&(sg_view_desc){.texture.image = backend_light_image, .label = "light-sampler"}),
	};
	backend_light_attachment = sg_make_view(&(sg_view_desc){.color_attachment.image = backend_light_color_image, .label = "light-attachment"});
	if (sg_query_image_state(backend_light_image) != SG_RESOURCESTATE_VALID ||
		sg_query_image_state(backend_light_color_image) != SG_RESOURCESTATE_VALID ||
		sg_query_view_state(backend_light_texture.view) != SG_RESOURCESTATE_VALID ||
		sg_query_view_state(backend_light_attachment) != SG_RESOURCESTATE_VALID ||
		(backend_light_has_msaa && sg_query_view_state(backend_light_resolve_attachment) != SG_RESOURCESTATE_VALID)) {
		fprintf(stderr, "Failed to create light render target\n");
		exit(1);
	}
	backend_light_width = width;
	backend_light_height = height;
}

/* Snapshot of the recorded draw state, restored after the light pass. */
typedef struct backend_sokol_capture_t {
	backend_layer_t layers[BACKEND_LAYER_COUNT];
	int next_sublayer;
	backend_batch_t *batches;
	int batch_count, batch_capacity;
	float *vertices;
	size_t vertex_floats, vertex_capacity;
	uint32_t *indices;
	size_t index_count, index_capacity;
	backend_blend_t blend;
	int blend_top;
	backend_blend_t blend_stack[32];
	sg_view view;
} backend_sokol_capture_t;

static backend_sokol_capture_t backend_light_capture;
static lighting_params_t backend_sokol_lighting_params;

static backend_layer_t backend_light_layers[BACKEND_LAYER_COUNT];
static backend_batch_t *backend_light_batches;
static int backend_light_batch_capacity;
static float *backend_light_vertices;
static size_t backend_light_vertex_capacity;
static uint32_t *backend_light_indices;
static size_t backend_light_index_capacity;

static void backend_render_light_target_begin(void) {
	if (!backend_postprocess_active)
		return;
	sg_end_pass();

	memcpy(backend_light_capture.layers, backend_sokol.layers, sizeof(backend_sokol.layers));
	backend_light_capture.next_sublayer = backend_sokol.next_sublayer;
	backend_light_capture.batches = backend_sokol.batches;
	backend_light_capture.batch_count = backend_sokol.batch_count;
	backend_light_capture.batch_capacity = backend_sokol.batch_capacity;
	backend_light_capture.vertices = backend_sokol.vertices;
	backend_light_capture.vertex_floats = backend_sokol.vertex_floats;
	backend_light_capture.vertex_capacity = backend_sokol.vertex_capacity;
	backend_light_capture.indices = backend_sokol.indices;
	backend_light_capture.index_count = backend_sokol.index_count;
	backend_light_capture.index_capacity = backend_sokol.index_capacity;
	backend_light_capture.blend = backend_sokol.blend;
	backend_light_capture.blend_top = backend_sokol.blend_top;
	memcpy(backend_light_capture.blend_stack, backend_sokol.blend_stack, sizeof(backend_sokol.blend_stack));
	backend_light_capture.view = backend_sokol.view;

	for (int i = 0; i < BACKEND_LAYER_COUNT; i++) {
		backend_sokol.layers[i] = backend_light_layers[i];
		backend_sokol.layers[i].count = 0;
		backend_sokol.layers[i].has_viewport = false;
	}
	backend_sokol.batches = backend_light_batches;
	backend_sokol.batch_count = 0;
	backend_sokol.batch_capacity = backend_light_batch_capacity;
	backend_sokol.vertices = backend_light_vertices;
	backend_sokol.vertex_floats = 0;
	backend_sokol.vertex_capacity = backend_light_vertex_capacity;
	backend_sokol.indices = backend_light_indices;
	backend_sokol.index_count = 0;
	backend_sokol.index_capacity = backend_light_index_capacity;
	backend_sokol.blend = BACKEND_BLEND_NORMAL;
	backend_sokol.blend_top = 0;
	backend_sokol.current = 0;
	backend_light_pass_active = true;

	backend_sokol_resize_light(backend_window_width(), backend_window_height());
	sg_pass light_pass = {
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.store_action = backend_light_has_msaa ? SG_STOREACTION_DONTCARE : SG_STOREACTION_STORE,
			.clear_value = {0.0f, 0.0f, 0.0f, 0.0f},
		},
		.attachments.colors[0] = backend_light_attachment,
	};
	/* The sokol pipelines expect the environment depth format, so the light pass
	 * needs the same depth attachment as the postprocess pass. */
	if (backend_postprocess_has_depth) {
		light_pass.action.depth = (sg_depth_attachment_action){.load_action = SG_LOADACTION_CLEAR, .clear_value = 1.0f};
		light_pass.attachments.depth_stencil = backend_postprocess_depth_attachment;
	}
	if (backend_light_has_msaa)
		light_pass.attachments.resolves[0] = backend_light_resolve_attachment;
	sg_begin_pass(&light_pass);
}

static void backend_render_light_target_end(void) {
	if (!backend_light_pass_active)
		return;
	for (int layer = MAX_LAYERS; layer >= 0; layer--) {
		int index = layer + BACKEND_LAYER_OFFSET;
		if (index >= 0 && index < BACKEND_LAYER_COUNT && backend_sokol.layers[index].count)
			backend_render_layer(layer);
	}
	sg_end_pass();

	for (int i = 0; i < BACKEND_LAYER_COUNT; i++) {
		backend_light_layers[i] = backend_sokol.layers[i];
	}
	backend_light_batches = backend_sokol.batches;
	backend_light_batch_capacity = backend_sokol.batch_capacity;
	backend_light_vertices = backend_sokol.vertices;
	backend_light_vertex_capacity = backend_sokol.vertex_capacity;
	backend_light_indices = backend_sokol.indices;
	backend_light_index_capacity = backend_sokol.index_capacity;

	memcpy(backend_sokol.layers, backend_light_capture.layers, sizeof(backend_sokol.layers));
	backend_sokol.next_sublayer = backend_light_capture.next_sublayer;
	backend_sokol.batches = backend_light_capture.batches;
	backend_sokol.batch_count = backend_light_capture.batch_count;
	backend_sokol.batch_capacity = backend_light_capture.batch_capacity;
	backend_sokol.vertices = backend_light_capture.vertices;
	backend_sokol.vertex_floats = backend_light_capture.vertex_floats;
	backend_sokol.vertex_capacity = backend_light_capture.vertex_capacity;
	backend_sokol.indices = backend_light_capture.indices;
	backend_sokol.index_count = backend_light_capture.index_count;
	backend_sokol.index_capacity = backend_light_capture.index_capacity;
	backend_sokol.blend = backend_light_capture.blend;
	backend_sokol.blend_top = backend_light_capture.blend_top;
	memcpy(backend_sokol.blend_stack, backend_light_capture.blend_stack, sizeof(backend_sokol.blend_stack));
	backend_sokol.view = backend_light_capture.view;
	backend_light_pass_active = false;

	/* Re-open the scene pass that the light pass interrupted. */
	backend_sokol_begin_postprocess_pass();
}

/* Lighting contract used by the game loop. */
static void backend_lighting_configure(bool enabled, const backend_lighting_params_t *params) {
	backend_sokol_lighting_enabled = enabled;
	if (!enabled)
		return;
	memcpy(backend_sokol_lighting_params.ambientFactor, params->ambient, sizeof(params->ambient));
	memcpy(backend_sokol_lighting_params.dynamicFactor, params->dynamic, sizeof(params->dynamic));
	memcpy(backend_sokol_lighting_params.shadowColor, params->shadow, sizeof(params->shadow));
	memcpy(backend_sokol_lighting_params.midtoneColor, params->midtone, sizeof(params->midtone));
	memcpy(backend_sokol_lighting_params.highlightColor, params->highlight, sizeof(params->highlight));
	backend_sokol_lighting_params.highlightIntensity = params->highlight_intensity;
	backend_sokol_lighting_params.highlightPower = params->highlight_power;
}

static bool backend_lighting_begin(void) {
	if (!backend_sokol_lighting_enabled || !backend_postprocess_active)
		return false;
	backend_render_light_target_begin();
	return true;
}

static void backend_lighting_end(void) {
	backend_render_light_target_end();
}

static void backend_sokol_draw_lighting(sg_view color_view) {
	if (!backend_lighting_pipeline.id || !backend_lighting_quad.id || !backend_light_texture.view.id ||
		!color_view.id)
		return;
	sg_apply_pipeline(backend_lighting_pipeline);
	sg_bindings bindings = {.vertex_buffers[0] = backend_lighting_quad};
	bindings.views[VIEW_colorMap] = color_view;
	bindings.samplers[SMP_colorSmp] = backend_sampler;
	bindings.views[VIEW_lightMap] = backend_light_texture.view;
	bindings.samplers[SMP_lightSmp] = backend_sampler;
	sg_apply_bindings(&bindings);
	sg_apply_uniforms(UB_lighting_params, &(sg_range){&backend_sokol_lighting_params, sizeof(backend_sokol_lighting_params)});
	sg_draw(0, 6, 1);
}

static void backend_spyglass_configure(bool enabled, const backend_spyglass_params_t *params,
									   backend_texture_t normal_map, backend_texture_t overlay_map) {
	backend_sokol_spyglass_enabled = enabled;
	backend_sokol_spyglass_normal = enabled ? normal_map : (backend_texture_t){0};
	backend_sokol_spyglass_overlay = enabled ? overlay_map : (backend_texture_t){0};
	if (enabled && params)
		backend_sokol_spyglass_params = *params;
}

static void backend_sokol_draw_spyglass(sg_view color_view) {
	if (!backend_spyglass_pipeline.id || !backend_lighting_quad.id || !color_view.id ||
		!backend_sokol_spyglass_normal.view.id || !backend_sokol_spyglass_overlay.view.id)
		return;
	const backend_spyglass_params_t *params = &backend_sokol_spyglass_params;
	spyglass_vertex_params_t vertex = {0};
	vertex.modelViewProj[0] = vertex.modelViewProj[5] = vertex.modelViewProj[10] = vertex.modelViewProj[15] = 1.0f;
	vertex.aspectRatio[0] = 16.0f / 9.0f;
	vertex.aspectRatio[1] = 9.0f / 16.0f;
	vertex.irisOrigin[0] = params->iris_origin[0];
	vertex.irisOrigin[1] = params->iris_origin[1];
	float radius = params->iris_radius > 0.0f ? params->iris_radius : 0.0001f;
	vertex.irisRadius[0] = radius;
	vertex.irisRadius[1] = 1.0f / radius;
	spyglass_fragment_params_t fragment = {0};
	fragment.distortion = params->distortion;
	memcpy(fragment.irisColor, params->iris_color, sizeof(fragment.irisColor));
	memcpy(fragment.overlayColor, params->overlay_color, sizeof(fragment.overlayColor));

	if (params->viewport[2] > 0.0f && params->viewport[3] > 0.0f)
		sg_apply_viewportf(params->viewport[0], params->viewport[1], params->viewport[2],
						   params->viewport[3], true);
	else
		sg_apply_viewportf(0, 0, backend_window_widthf(), backend_window_heightf(), true);
	sg_apply_pipeline(backend_spyglass_pipeline);
	sg_bindings bindings = {.vertex_buffers[0] = backend_lighting_quad};
	bindings.views[VIEW_colorMap] = color_view;
	bindings.samplers[SMP_colorSmp] = backend_spyglass_sampler;
	bindings.views[VIEW_normalMap] = backend_sokol_spyglass_normal.view;
	bindings.samplers[SMP_normalSmp] = backend_spyglass_sampler;
	bindings.views[VIEW_glassOverlayMap] = backend_sokol_spyglass_overlay.view;
	bindings.samplers[SMP_glassOverlaySmp] = backend_spyglass_sampler;
	sg_apply_bindings(&bindings);
	sg_apply_uniforms(UB_spyglass_vertex_params, &(sg_range){&vertex, sizeof(vertex)});
	sg_apply_uniforms(UB_spyglass_fragment_params, &(sg_range){&fragment, sizeof(fragment)});
	sg_draw(0, 6, 1);
}

static void backend_sokol_begin_effect_pass(sg_view attachment) {
	sg_begin_pass(&(sg_pass){
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.store_action = SG_STOREACTION_STORE,
			.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
		},
		.attachments.colors[0] = attachment,
	});
}

static void backend_render_effect(void) {
	if (!backend_postprocess_active)
		return;
	sg_end_pass();
	bool distortion = backend_sokol.layers[-2 + BACKEND_LAYER_OFFSET].count != 0;
	bool spyglass = backend_sokol_spyglass_enabled && backend_spyglass_pipeline.id &&
		backend_sokol_spyglass_normal.view.id && backend_sokol_spyglass_overlay.view.id;
	bool lighting = backend_sokol_lighting_enabled;
	bool stages[3] = {distortion, spyglass, lighting};
	int remaining = (int)distortion + (int)spyglass + (int)lighting;
	int total = remaining;
	sg_view source = backend_postprocess_texture.view;
	int effect_index = 0;
	if (total == 0) {
		sg_begin_pass(&(sg_pass){
			.action.colors[0] = {
				.load_action = SG_LOADACTION_CLEAR,
				.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
			},
			.swapchain = sglue_swapchain(),
		});
		return;
	}
	for (int stage = 0; stage < 3; stage++) {
		if (!stages[stage])
			continue;
		remaining--;
		bool last = remaining == 0;
		if (last) {
			sg_begin_pass(&(sg_pass){
				.action.colors[0] = {
					.load_action = SG_LOADACTION_CLEAR,
					.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
				},
				.swapchain = sglue_swapchain(),
			});
		} else {
			backend_sokol_begin_effect_pass(backend_effect_attachment[effect_index]);
		}
		if (stage == 0)
			backend_render_layer(-2);
		else if (stage == 1)
			backend_sokol_draw_spyglass(source);
		else {
			sg_apply_viewportf(0, 0, backend_window_widthf(), backend_window_heightf(), true);
			backend_sokol_draw_lighting(source);
		}
		if (!last) {
			source = backend_effect_texture[effect_index].view;
			effect_index ^= 1;
			sg_end_pass();
		}
	}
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

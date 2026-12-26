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
static bool backend_side_pass_open;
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

static sg_image backend_overlay_image;
static sg_image backend_overlay_color_image;
static sg_view backend_overlay_attachment;
static sg_view backend_overlay_resolve_attachment;
static backend_texture_t backend_overlay_texture;
static int backend_overlay_width, backend_overlay_height;
static bool backend_overlay_has_msaa;
static sg_pipeline backend_overlay_pipeline;
static bool backend_sokol_overlay_enabled;

#define OVERLAY_VIEW_baseLayer (0)
#define OVERLAY_VIEW_overlayLayer (1)
#define OVERLAY_SMP_baseSmp (0)
#define OVERLAY_SMP_overlaySmp (1)

/* Post-process spyglass and the intermediate targets used to chain
 * distortion -> spyglass -> lighting passes. */
static sg_pipeline backend_spyglass_pipeline;
static sg_sampler backend_spyglass_sampler;
static bool backend_sokol_spyglass_enabled;
static backend_spyglass_params_t backend_sokol_spyglass_params;
static backend_texture_t backend_sokol_spyglass_normal;
static backend_texture_t backend_sokol_spyglass_overlay;
static sg_image backend_effect_image[2];
static sg_image backend_effect_source_image[2];
static sg_view backend_effect_attachment[2];
static sg_view backend_effect_resolve_attachment[2];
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

static const char *backend_sokol_overlay_fs_glsl410 =
	"#version 410\n\n"
	"uniform sampler2D baseLayer_baseSmp;\n"
	"uniform sampler2D overlayLayer_overlaySmp;\n\n"
	"layout(location = 0) in vec2 uv;\n"
	"layout(location = 0) out vec4 frag_color;\n\n"
	"void main()\n"
	"{\n"
	"    vec3 base = texture(baseLayer_baseSmp, uv).xyz;\n"
	"    vec3 ov = texture(overlayLayer_overlaySmp, uv).xyz;\n"
	"    vec3 c = mix(2.0 * base * ov, 1.0 - 2.0 * (1.0 - base) * (1.0 - ov), step(vec3(0.5), base));\n"
	"    frag_color = vec4(c, 1.0);\n"
	"}\n";
static const char *backend_sokol_overlay_fs_hlsl5 =
	"Texture2D<float4> baseLayer : register(t0);\n"
	"SamplerState baseSmp : register(s0);\n"
	"Texture2D<float4> overlayLayer : register(t1);\n"
	"SamplerState overlaySmp : register(s1);\n\n"
	"static float2 uv;\n"
	"static float4 frag_color;\n\n"
	"struct SPIRV_Cross_Input\n"
	"{\n"
	"    float2 uv : TEXCOORD0;\n"
	"};\n\n"
	"struct SPIRV_Cross_Output\n"
	"{\n"
	"    float4 frag_color : SV_Target0;\n"
	"};\n\n"
	"void frag_main()\n"
	"{\n"
	"    float3 base = baseLayer.Sample(baseSmp, uv).xyz;\n"
	"    float3 ov = overlayLayer.Sample(overlaySmp, uv).xyz;\n"
	"    float3 c = lerp(2.0 * base * ov, 1.0 - 2.0 * (1.0 - base) * (1.0 - ov), step(float3(0.5, 0.5, 0.5), base));\n"
	"    frag_color = float4(c, 1.0f);\n"
	"}\n\n"
	"SPIRV_Cross_Output main(SPIRV_Cross_Input stage_input)\n"
	"{\n"
	"    uv = stage_input.uv;\n"
	"    frag_main();\n"
	"    SPIRV_Cross_Output stage_output;\n"
	"    stage_output.frag_color = frag_color;\n"
	"    return stage_output;\n"
	"}\n";
static const char *backend_sokol_overlay_fs_metal_macos =
	"#include <metal_stdlib>\n"
	"#include <simd/simd.h>\n\n"
	"using namespace metal;\n\n"
	"struct main0_out\n"
	"{\n"
	"    float4 frag_color [[color(0)]];\n"
	"};\n\n"
	"struct main0_in\n"
	"{\n"
	"    float2 uv [[user(locn0)]];\n"
	"};\n\n"
	"fragment main0_out main0(main0_in in [[stage_in]], texture2d<float> baseLayer [[texture(0)]], texture2d<float> overlayLayer [[texture(1)]], sampler baseSmp [[sampler(0)]], sampler overlaySmp [[sampler(1)]])\n"
	"{\n"
	"    main0_out out = {};\n"
	"    float3 base = baseLayer.sample(baseSmp, in.uv).xyz;\n"
	"    float3 ov = overlayLayer.sample(overlaySmp, in.uv).xyz;\n"
	"    float3 c = mix(2.0 * base * ov, 1.0 - 2.0 * (1.0 - base) * (1.0 - ov), step(float3(0.5), base));\n"
	"    out.frag_color = float4(c, 1.0);\n"
	"    return out;\n"
	"}\n";

static void backend_sokol_overlay_init(void) {
	sg_shader_desc desc = {0};
	switch (sg_query_backend()) {
	case SG_BACKEND_GLCORE:
		desc.vertex_func.source = (const char *)lighting_vs_source_glsl410;
		desc.vertex_func.entry = "main";
		desc.fragment_func.source = backend_sokol_overlay_fs_glsl410;
		desc.fragment_func.entry = "main";
		desc.attrs[0].base_type = SG_SHADERATTRBASETYPE_FLOAT;
		desc.attrs[0].glsl_name = "position";
		desc.attrs[1].base_type = SG_SHADERATTRBASETYPE_FLOAT;
		desc.attrs[1].glsl_name = "texcoord";
		desc.texture_sampler_pairs[0].glsl_name = "baseLayer_baseSmp";
		desc.texture_sampler_pairs[1].glsl_name = "overlayLayer_overlaySmp";
		break;
	case SG_BACKEND_D3D11:
		desc.vertex_func.source = (const char *)lighting_vs_source_hlsl5;
		desc.vertex_func.d3d11_target = "vs_5_0";
		desc.vertex_func.entry = "main";
		desc.fragment_func.source = backend_sokol_overlay_fs_hlsl5;
		desc.fragment_func.d3d11_target = "ps_5_0";
		desc.fragment_func.entry = "main";
		desc.attrs[0].base_type = SG_SHADERATTRBASETYPE_FLOAT;
		desc.attrs[0].hlsl_sem_name = "TEXCOORD";
		desc.attrs[0].hlsl_sem_index = 0;
		desc.attrs[1].base_type = SG_SHADERATTRBASETYPE_FLOAT;
		desc.attrs[1].hlsl_sem_name = "TEXCOORD";
		desc.attrs[1].hlsl_sem_index = 1;
		desc.views[0].texture.hlsl_register_t_n = 0;
		desc.views[1].texture.hlsl_register_t_n = 1;
		desc.samplers[0].hlsl_register_s_n = 0;
		desc.samplers[1].hlsl_register_s_n = 1;
		break;
	case SG_BACKEND_METAL_MACOS:
		desc.vertex_func.source = (const char *)lighting_vs_source_metal_macos;
		desc.vertex_func.entry = "main0";
		desc.fragment_func.source = backend_sokol_overlay_fs_metal_macos;
		desc.fragment_func.entry = "main0";
		desc.attrs[0].base_type = SG_SHADERATTRBASETYPE_FLOAT;
		desc.attrs[1].base_type = SG_SHADERATTRBASETYPE_FLOAT;
		desc.views[0].texture.msl_texture_n = 0;
		desc.views[1].texture.msl_texture_n = 1;
		desc.samplers[0].msl_sampler_n = 0;
		desc.samplers[1].msl_sampler_n = 1;
		break;
	default:
		break;
	}
	for (int i = 0; i < 2; i++) {
		desc.views[i].texture.stage = SG_SHADERSTAGE_FRAGMENT;
		desc.views[i].texture.image_type = SG_IMAGETYPE_2D;
		desc.views[i].texture.sample_type = SG_IMAGESAMPLETYPE_FLOAT;
		desc.views[i].texture.multisampled = false;
		desc.samplers[i].stage = SG_SHADERSTAGE_FRAGMENT;
		desc.samplers[i].sampler_type = SG_SAMPLERTYPE_FILTERING;
		desc.texture_sampler_pairs[i].stage = SG_SHADERSTAGE_FRAGMENT;
		desc.texture_sampler_pairs[i].view_slot = i;
		desc.texture_sampler_pairs[i].sampler_slot = i;
	}
	desc.label = "overlay_shader";
	backend_overlay_pipeline = sg_make_pipeline(&(sg_pipeline_desc){
		.shader = sg_make_shader(&desc),
		.layout.buffers[0].stride = 4 * sizeof(float),
		.layout.attrs[ATTR_lighting_position] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 0},
		.layout.attrs[ATTR_lighting_texcoord] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 8},
		.label = "overlay-composite",
	});
	if (!backend_overlay_pipeline.id) {
		fprintf(stderr, "Failed to create overlay composite resources\n");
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
	backend_sokol_overlay_init();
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
		if (backend_effect_resolve_attachment[i].id)
			sg_destroy_view(backend_effect_resolve_attachment[i]);
		if (backend_effect_texture[i].view.id)
			sg_destroy_view(backend_effect_texture[i].view);
		if (backend_effect_source_image[i].id && backend_effect_source_image[i].id != backend_effect_texture[i].image.id)
			sg_destroy_image(backend_effect_source_image[i]);
		if (backend_effect_texture[i].image.id)
			sg_destroy_image(backend_effect_texture[i].image);
		backend_effect_attachment[i] = (sg_view){0};
		backend_effect_resolve_attachment[i] = (sg_view){0};
		backend_effect_source_image[i] = (sg_image){0};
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
			.usage.color_attachment = !backend_postprocess_has_msaa,
			.usage.resolve_attachment = backend_postprocess_has_msaa,
			.label = "postprocess-effect",
		});
		backend_effect_source_image[i] = backend_effect_texture[i].image;
		if (backend_postprocess_has_msaa) {
			backend_effect_source_image[i] = sg_make_image(&(sg_image_desc){
				.width = width,
				.height = height,
				.pixel_format = defaults.environment.defaults.color_format,
				.sample_count = sample_count,
				.usage.color_attachment = true,
				.label = "postprocess-effect-source",
			});
			backend_effect_resolve_attachment[i] = sg_make_view(&(sg_view_desc){
				.resolve_attachment.image = backend_effect_texture[i].image,
				.label = "postprocess-effect-resolve-attachment",
			});
		}
		backend_effect_texture[i].view = sg_make_view(&(sg_view_desc){
			.texture.image = backend_effect_texture[i].image,
			.label = "postprocess-effect-sampler",
		});
		backend_effect_attachment[i] = sg_make_view(&(sg_view_desc){
			.color_attachment.image = backend_effect_source_image[i],
			.label = "postprocess-effect-attachment",
		});
		if (sg_query_image_state(backend_effect_texture[i].image) != SG_RESOURCESTATE_VALID ||
			sg_query_image_state(backend_effect_source_image[i]) != SG_RESOURCESTATE_VALID ||
			sg_query_view_state(backend_effect_texture[i].view) != SG_RESOURCESTATE_VALID ||
			sg_query_view_state(backend_effect_attachment[i]) != SG_RESOURCESTATE_VALID ||
			(backend_postprocess_has_msaa && sg_query_view_state(backend_effect_resolve_attachment[i]) != SG_RESOURCESTATE_VALID)) {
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
	backend_side_pass_open = true;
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

static void backend_sokol_resize_overlay(int width, int height) {
	if (backend_overlay_image.id && backend_overlay_width == width && backend_overlay_height == height)
		return;
	if (backend_overlay_attachment.id)
		sg_destroy_view(backend_overlay_attachment);
	if (backend_overlay_resolve_attachment.id)
		sg_destroy_view(backend_overlay_resolve_attachment);
	if (backend_overlay_texture.view.id)
		sg_destroy_view(backend_overlay_texture.view);
	if (backend_overlay_color_image.id && backend_overlay_color_image.id != backend_overlay_image.id)
		sg_destroy_image(backend_overlay_color_image);
	if (backend_overlay_image.id)
		sg_destroy_image(backend_overlay_image);

	sg_desc defaults = sg_query_desc();
	int sample_count = defaults.environment.defaults.sample_count;
	backend_overlay_has_msaa = sample_count > 1;
	backend_overlay_image = sg_make_image(&(sg_image_desc){
		.width = width,
		.height = height,
		.pixel_format = defaults.environment.defaults.color_format,
		.sample_count = backend_overlay_has_msaa ? 1 : sample_count,
		.usage.color_attachment = !backend_overlay_has_msaa,
		.usage.resolve_attachment = backend_overlay_has_msaa,
		.label = "overlay-resolve",
	});
	backend_overlay_color_image = backend_overlay_image;
	if (backend_overlay_has_msaa) {
		backend_overlay_color_image = sg_make_image(&(sg_image_desc){
			.width = width,
			.height = height,
			.pixel_format = defaults.environment.defaults.color_format,
			.sample_count = sample_count,
			.usage.color_attachment = true,
			.label = "overlay-source",
		});
		backend_overlay_resolve_attachment = sg_make_view(&(sg_view_desc){
			.resolve_attachment.image = backend_overlay_image,
			.label = "overlay-resolve-attachment",
		});
	}
	backend_overlay_texture = (backend_texture_t){
		.image = backend_overlay_image,
		.view = sg_make_view(&(sg_view_desc){.texture.image = backend_overlay_image, .label = "overlay-sampler"}),
	};
	backend_overlay_attachment = sg_make_view(&(sg_view_desc){.color_attachment.image = backend_overlay_color_image, .label = "overlay-attachment"});
	if (sg_query_image_state(backend_overlay_image) != SG_RESOURCESTATE_VALID ||
		sg_query_image_state(backend_overlay_color_image) != SG_RESOURCESTATE_VALID ||
		sg_query_view_state(backend_overlay_texture.view) != SG_RESOURCESTATE_VALID ||
		sg_query_view_state(backend_overlay_attachment) != SG_RESOURCESTATE_VALID ||
		(backend_overlay_has_msaa && sg_query_view_state(backend_overlay_resolve_attachment) != SG_RESOURCESTATE_VALID)) {
		fprintf(stderr, "Failed to create overlay render target\n");
		exit(1);
	}
	backend_overlay_width = width;
	backend_overlay_height = height;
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

typedef struct backend_sokol_saved_t {
	backend_layer_t layers[BACKEND_LAYER_COUNT];
	backend_batch_t *batches;
	int batch_capacity;
	float *vertices;
	size_t vertex_capacity;
	uint32_t *indices;
	size_t index_capacity;
} backend_sokol_saved_t;

static backend_sokol_saved_t backend_light_saved;
static backend_sokol_saved_t backend_overlay_saved;

static void backend_render_capture_begin(backend_sokol_saved_t *saved) {
	if (!backend_postprocess_active)
		return;
	if (backend_side_pass_open) {
		sg_end_pass();
		backend_side_pass_open = false;
	}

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
		backend_sokol.layers[i] = saved->layers[i];
		backend_sokol.layers[i].count = 0;
		backend_sokol.layers[i].has_viewport = false;
	}
	backend_sokol.batches = saved->batches;
	backend_sokol.batch_count = 0;
	backend_sokol.batch_capacity = saved->batch_capacity;
	backend_sokol.vertices = saved->vertices;
	backend_sokol.vertex_floats = 0;
	backend_sokol.vertex_capacity = saved->vertex_capacity;
	backend_sokol.indices = saved->indices;
	backend_sokol.index_count = 0;
	backend_sokol.index_capacity = saved->index_capacity;
	backend_sokol.blend = BACKEND_BLEND_NORMAL;
	backend_sokol.blend_top = 0;
	backend_sokol.current = 0;
	backend_light_pass_active = true;
}

static void backend_render_capture_end(backend_sokol_saved_t *saved) {
	if (!backend_light_pass_active)
		return;

	for (int i = 0; i < BACKEND_LAYER_COUNT; i++) {
		saved->layers[i] = backend_sokol.layers[i];
	}
	saved->batches = backend_sokol.batches;
	saved->batch_capacity = backend_sokol.batch_capacity;
	saved->vertices = backend_sokol.vertices;
	saved->vertex_capacity = backend_sokol.vertex_capacity;
	saved->indices = backend_sokol.indices;
	saved->index_capacity = backend_sokol.index_capacity;

	memcpy(backend_sokol.layers, backend_light_capture.layers, sizeof(backend_sokol.layers));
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
}

static void backend_render_capture_playback(const backend_sokol_saved_t *saved, sg_view attachment,
											sg_view resolve_attachment, bool has_msaa,
											const float clear_value[4]) {
	backend_layer_t scene_layers[BACKEND_LAYER_COUNT];
	memcpy(scene_layers, backend_sokol.layers, sizeof(scene_layers));
	backend_batch_t *scene_batches = backend_sokol.batches;
	int scene_batch_count = backend_sokol.batch_count, scene_batch_capacity = backend_sokol.batch_capacity;
	float *scene_vertices = backend_sokol.vertices;
	size_t scene_vertex_floats = backend_sokol.vertex_floats, scene_vertex_capacity = backend_sokol.vertex_capacity;
	uint32_t *scene_indices = backend_sokol.indices;
	size_t scene_index_count = backend_sokol.index_count, scene_index_capacity = backend_sokol.index_capacity;

	for (int i = 0; i < BACKEND_LAYER_COUNT; i++)
		backend_sokol.layers[i] = saved->layers[i];
	backend_sokol.batches = saved->batches;
	backend_sokol.batch_capacity = saved->batch_capacity;
	backend_sokol.vertices = saved->vertices;
	backend_sokol.vertex_capacity = saved->vertex_capacity;
	backend_sokol.indices = saved->indices;
	backend_sokol.index_capacity = saved->index_capacity;

	sg_pass pass = {
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.store_action = has_msaa ? SG_STOREACTION_DONTCARE : SG_STOREACTION_STORE,
			.clear_value = {clear_value[0], clear_value[1], clear_value[2], clear_value[3]},
		},
		.attachments.colors[0] = attachment,
	};
	if (backend_postprocess_has_depth) {
		pass.action.depth = (sg_depth_attachment_action){.load_action = SG_LOADACTION_CLEAR, .clear_value = 1.0f};
		pass.attachments.depth_stencil = backend_postprocess_depth_attachment;
	}
	if (has_msaa)
		pass.attachments.resolves[0] = resolve_attachment;
	sg_begin_pass(&pass);
	backend_side_pass_open = true;

	for (int layer = MAX_LAYERS; layer >= 0; layer--) {
		int index = layer + BACKEND_LAYER_OFFSET;
		if (index >= 0 && index < BACKEND_LAYER_COUNT && backend_sokol.layers[index].count)
			backend_render_layer(layer);
	}
	sg_end_pass();
	backend_side_pass_open = false;

	memcpy(backend_sokol.layers, scene_layers, sizeof(scene_layers));
	backend_sokol.batches = scene_batches;
	backend_sokol.batch_count = scene_batch_count;
	backend_sokol.batch_capacity = scene_batch_capacity;
	backend_sokol.vertices = scene_vertices;
	backend_sokol.vertex_floats = scene_vertex_floats;
	backend_sokol.vertex_capacity = scene_vertex_capacity;
	backend_sokol.indices = scene_indices;
	backend_sokol.index_count = scene_index_count;
	backend_sokol.index_capacity = scene_index_capacity;
}

static void backend_render_side_passes(void) {
	if (!backend_postprocess_active)
		return;
	static const float clear_black[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	static const float clear_grey[4] = {0.5f, 0.5f, 0.5f, 0.5f};
	if (backend_sokol_lighting_enabled)
		backend_render_capture_playback(&backend_light_saved, backend_light_attachment,
										backend_light_resolve_attachment, backend_light_has_msaa, clear_black);
	if (backend_sokol_overlay_enabled)
		backend_render_capture_playback(&backend_overlay_saved, backend_overlay_attachment,
										backend_overlay_resolve_attachment, backend_overlay_has_msaa, clear_grey);
	if (backend_sokol_lighting_enabled || backend_sokol_overlay_enabled)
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
	backend_sokol_resize_light(backend_window_width(), backend_window_height());
	backend_render_capture_begin(&backend_light_saved);
	return true;
}

static void backend_lighting_end(void) {
	backend_render_capture_end(&backend_light_saved);
}

static void backend_overlay_configure(bool enabled) {
	backend_sokol_overlay_enabled = enabled;
}

static bool backend_overlay_begin(void) {
	if (!backend_sokol_overlay_enabled || !backend_postprocess_active)
		return false;
	backend_sokol_resize_overlay(backend_window_width(), backend_window_height());
	backend_render_capture_begin(&backend_overlay_saved);
	return true;
}

static void backend_overlay_end(void) {
	backend_render_capture_end(&backend_overlay_saved);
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

static void backend_sokol_draw_overlay(sg_view base_view) {
	if (!backend_overlay_pipeline.id || !backend_lighting_quad.id || !backend_overlay_texture.view.id ||
		!base_view.id)
		return;
	sg_apply_pipeline(backend_overlay_pipeline);
	sg_bindings bindings = {.vertex_buffers[0] = backend_lighting_quad};
	bindings.views[OVERLAY_VIEW_baseLayer] = base_view;
	bindings.samplers[OVERLAY_SMP_baseSmp] = backend_sampler;
	bindings.views[OVERLAY_VIEW_overlayLayer] = backend_overlay_texture.view;
	bindings.samplers[OVERLAY_SMP_overlaySmp] = backend_sampler;
	sg_apply_bindings(&bindings);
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

static void backend_sokol_begin_effect_pass(int effect_index) {
	sg_pass pass = {
		.action.colors[0] = {
			.load_action = SG_LOADACTION_CLEAR,
			.store_action = backend_postprocess_has_msaa ? SG_STOREACTION_DONTCARE : SG_STOREACTION_STORE,
			.clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
		},
		.attachments.colors[0] = backend_effect_attachment[effect_index],
	};
	if (backend_postprocess_has_msaa)
		pass.attachments.resolves[0] = backend_effect_resolve_attachment[effect_index];
	if (backend_postprocess_has_depth) {
		pass.action.depth = (sg_depth_attachment_action){.load_action = SG_LOADACTION_CLEAR, .clear_value = 1.0f};
		pass.attachments.depth_stencil = backend_postprocess_depth_attachment;
	}
	sg_begin_pass(&pass);
}

static void backend_render_effect(void) {
	if (!backend_postprocess_active)
		return;
	sg_end_pass();
	bool distortion = backend_sokol.layers[-2 + BACKEND_LAYER_OFFSET].count != 0;
	bool spyglass = backend_sokol_spyglass_enabled && backend_spyglass_pipeline.id &&
		backend_sokol_spyglass_normal.view.id && backend_sokol_spyglass_overlay.view.id;
	bool lighting = backend_sokol_lighting_enabled;
	bool overlay = backend_sokol_overlay_enabled && backend_overlay_pipeline.id && backend_overlay_texture.view.id;
	bool stages[4] = {distortion, spyglass, lighting, overlay};
	int remaining = (int)distortion + (int)spyglass + (int)lighting + (int)overlay;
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
		backend_render_layer(-2);
		return;
	}
	for (int stage = 0; stage < 4; stage++) {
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
			backend_sokol_begin_effect_pass(effect_index);
		}
		if (stage == 0)
			backend_render_layer(-2);
		else if (stage == 1)
			backend_sokol_draw_spyglass(source);
		else if (stage == 2) {
			sg_apply_viewportf(0, 0, backend_window_widthf(), backend_window_heightf(), true);
			backend_sokol_draw_lighting(source);
		} else {
			sg_apply_viewportf(0, 0, backend_window_widthf(), backend_window_heightf(), true);
			backend_sokol_draw_overlay(source);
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

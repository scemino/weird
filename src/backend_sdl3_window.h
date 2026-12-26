#include "backend_sdl3_imgui.h"
#define MAX_LAYERS (11)

static SDL_Window *backend_window;
static SDL_GPUTexture *backend_target, *backend_scene_target, *backend_light_target, *backend_overlay_target, *backend_effect_targets[2], *backend_msaa, *backend_swapchain;
static SDL_GPUCommandBuffer *backend_commands;
static SDL_GPURenderPass *backend_pass;
static SDL_GPUTransferBuffer *backend_capture;
static Uint32 backend_target_width, backend_target_height, backend_capture_width, backend_capture_height;
static bool backend_running, backend_capture_requested, backend_capture_ready, backend_postprocess_active;
static double backend_elapsed;

static int backend_window_width(void) {
	int width = 1, height = 1;
	if (backend_window && !SDL_GetWindowSizeInPixels(backend_window, &width, &height))
		backend_sdl_fail("Failed to query window size", NULL);
	return width;
}

static int backend_window_height(void) {
	int width = 1, height = 1;
	if (backend_window && !SDL_GetWindowSizeInPixels(backend_window, &width, &height))
		backend_sdl_fail("Failed to query window size", NULL);
	return height;
}

static float backend_window_widthf(void) { return (float)backend_window_width(); }
static float backend_window_heightf(void) { return (float)backend_window_height(); }

static float backend_window_dpi_scale(void) {
	if (!backend_window)
		return 1.0f;
	float scale = SDL_GetWindowPixelDensity(backend_window);
	if (scale <= 0)
		backend_sdl_fail("Failed to query window pixel density", NULL);
	return scale;
}

static double backend_frame_duration(void) { return backend_elapsed; }
static void backend_timer_setup(void) {}
static void backend_quit(void) { backend_running = false; }
static bool backend_is_fullscreen(void) { return (SDL_GetWindowFlags(backend_window) & SDL_WINDOW_FULLSCREEN) != 0; }
static void backend_toggle_fullscreen(void) {
	if (!SDL_SetWindowFullscreen(backend_window, !backend_is_fullscreen()))
		backend_sdl_fail("Failed to toggle fullscreen", NULL);
}

static void backend_renderer_setup(void) {
	backend_render_format = SDL_GetGPUSwapchainTextureFormat(backend_device, backend_window);
	if (backend_render_format == SDL_GPU_TEXTUREFORMAT_INVALID)
		backend_sdl_fail("Failed to get swapchain format", NULL);
	backend_sample_count = SDL_GPUTextureSupportsSampleCount(backend_device, backend_render_format, SDL_GPU_SAMPLECOUNT_4)
							   ? SDL_GPU_SAMPLECOUNT_4 : SDL_GPU_SAMPLECOUNT_1;
	backend_light_format_supported = SDL_GPUTextureSupportsFormat(backend_device, backend_light_format,
																  SDL_GPU_TEXTURETYPE_2D,
																  SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	if (!backend_light_format_supported)
		fprintf(stderr, "[lighting] R16G16B16A16_FLOAT unsupported, using swapchain format for light target\n");
}

static void backend_imgui_setup(void) {
	if (!backend_sdl3_imgui_init(backend_window, backend_device, backend_render_format, backend_sample_count))
		backend_sdl_fail("Failed to initialise SDL3 ImGui", NULL);
}

static void backend_imgui_new_frame(float width, float height, float dpi, double delta_time) {
	(void)width; (void)height; (void)dpi; (void)delta_time;
	backend_sdl3_imgui_frame();
}

static void backend_sdl3_resize_target(Uint32 width, Uint32 height) {
	if (backend_target && backend_target_width == width && backend_target_height == height)
		return;
	if (backend_target) SDL_ReleaseGPUTexture(backend_device, backend_target);
	if (backend_scene_target) SDL_ReleaseGPUTexture(backend_device, backend_scene_target);
	if (backend_light_target) SDL_ReleaseGPUTexture(backend_device, backend_light_target);
	if (backend_overlay_target) SDL_ReleaseGPUTexture(backend_device, backend_overlay_target);
	if (backend_msaa) SDL_ReleaseGPUTexture(backend_device, backend_msaa);
	for (int i = 0; i < 2; i++) {
		if (backend_effect_targets[i])
			SDL_ReleaseGPUTexture(backend_device, backend_effect_targets[i]);
		backend_effect_targets[i] = NULL;
	}
	backend_target = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
		.type = SDL_GPU_TEXTURETYPE_2D, .format = backend_render_format,
		.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
		.width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
		.sample_count = SDL_GPU_SAMPLECOUNT_1,
	});
	backend_scene_target = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
		.type = SDL_GPU_TEXTURETYPE_2D, .format = backend_render_format,
		.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
		.width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
		.sample_count = SDL_GPU_SAMPLECOUNT_1,
	});
	backend_light_target = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
		.type = SDL_GPU_TEXTURETYPE_2D,
		.format = backend_light_format_supported ? backend_light_format : backend_render_format,
		.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
		.width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
		.sample_count = SDL_GPU_SAMPLECOUNT_1,
	});
	backend_overlay_target = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
		.type = SDL_GPU_TEXTURETYPE_2D, .format = backend_render_format,
		.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
		.width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
		.sample_count = SDL_GPU_SAMPLECOUNT_1,
	});
	for (int i = 0; i < 2; i++) {
		backend_effect_targets[i] = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
			.type = SDL_GPU_TEXTURETYPE_2D, .format = backend_render_format,
			.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
			.width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
			.sample_count = SDL_GPU_SAMPLECOUNT_1,
		});
	}
	backend_msaa = NULL;
	if (backend_sample_count != SDL_GPU_SAMPLECOUNT_1) {
		backend_msaa = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
			.type = SDL_GPU_TEXTURETYPE_2D, .format = backend_render_format,
			.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
			.width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
			.sample_count = backend_sample_count,
		});
	}
	if (!backend_target || !backend_scene_target || !backend_light_target || !backend_overlay_target ||
		!backend_effect_targets[0] || !backend_effect_targets[1] ||
		(backend_sample_count != SDL_GPU_SAMPLECOUNT_1 && !backend_msaa))
		backend_sdl_fail("Failed to create SDL GPU render target", NULL);
	backend_target_width = width;
	backend_target_height = height;
}

static void backend_render_acquire(void) {
	backend_commands = SDL_AcquireGPUCommandBuffer(backend_device);
	if (!backend_commands)
		backend_sdl_fail("Failed to acquire SDL GPU frame", NULL);
	Uint32 width = 0, height = 0;
	if (!SDL_WaitAndAcquireGPUSwapchainTexture(backend_commands, backend_window, &backend_swapchain, &width, &height))
		backend_sdl_fail("Failed to acquire SDL GPU swapchain", NULL);
	backend_pass = NULL;
	if (!backend_swapchain)
		return;
	backend_sdl3_resize_target(width, height);
}

static void backend_render_begin(void) {
	backend_render_acquire();
	backend_postprocess_active = false;
	if (!backend_swapchain)
		return;
	backend_sdl3_upload(backend_commands);
	backend_sdl3_imgui_prepare(backend_commands);
	SDL_GPUColorTargetInfo target = {
		.texture = backend_msaa ? backend_msaa : backend_target,
		.load_op = SDL_GPU_LOADOP_CLEAR,
		.store_op = backend_msaa ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE,
		.resolve_texture = backend_msaa ? backend_target : NULL,
		.clear_color = {0, 0, 0, 1},
	};
	backend_pass = SDL_BeginGPURenderPass(backend_commands, &target, 1, NULL);
	if (!backend_pass)
		backend_sdl_fail("Failed to begin SDL GPU frame", NULL);
}

static void backend_render_begin_postprocess(void) {
	backend_render_acquire();
	backend_postprocess_active = true;
}

static void backend_render_prepare(void) {
	backend_sdl3_upload(backend_commands);
	if (!backend_swapchain)
		return;
	backend_sdl3_imgui_prepare(backend_commands);
	SDL_GPUTexture *target_texture = backend_postprocess_active
										? (backend_msaa ? backend_msaa : backend_scene_target)
										: (backend_msaa ? backend_msaa : backend_target);
	SDL_GPUColorTargetInfo target = {
		.texture = target_texture,
		.load_op = SDL_GPU_LOADOP_CLEAR,
		.store_op = backend_msaa ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE,
		.resolve_texture = backend_msaa ? (backend_postprocess_active ? backend_scene_target : backend_target) : NULL,
		.clear_color = {0, 0, 0, 1},
	};
	backend_pass = SDL_BeginGPURenderPass(backend_commands, &target, 1, NULL);
	if (!backend_pass)
		backend_sdl_fail("Failed to begin SDL GPU frame", NULL);
}

static backend_texture_t backend_render_texture(void) {
	return (backend_texture_t){
		.texture = backend_scene_target,
		.width = (int)backend_target_width,
		.height = (int)backend_target_height,
	};
}

static void backend_render_layer(int layer) {
	if (backend_pass)
		backend_sdl3_draw_layer(backend_commands, backend_pass, layer);
}

typedef struct backend_draw_capture_t {
	backend_vertex_t *vertices, *pending;
	size_t vertex_count, vertex_capacity, pending_count, pending_capacity;
	Uint32 *indices, *pending_indices;
	size_t index_count, index_capacity, pending_index_count, pending_index_capacity;
	backend_draw_command_t *commands;
	size_t command_count, command_capacity;
} backend_draw_capture_t;

static backend_draw_capture_t backend_light_capture;

static void backend_render_capture_begin(void) {
	if (!backend_postprocess_active)
		return;
	if (backend_pass) {
		SDL_EndGPURenderPass(backend_pass);
		backend_pass = NULL;
	}
	/* Preserve scene draw commands (incl. layer -1) while recording light-only commands. */
	backend_light_capture = (backend_draw_capture_t){
		.vertices = backend_draw.vertices, .pending = backend_draw.pending,
		.vertex_count = backend_draw.vertex_count, .vertex_capacity = backend_draw.vertex_capacity,
		.pending_count = backend_draw.pending_count, .pending_capacity = backend_draw.pending_capacity,
		.indices = backend_draw.indices, .pending_indices = backend_draw.pending_indices,
		.index_count = backend_draw.index_count, .index_capacity = backend_draw.index_capacity,
		.pending_index_count = backend_draw.pending_index_count, .pending_index_capacity = backend_draw.pending_index_capacity,
		.commands = backend_draw.commands, .command_count = backend_draw.command_count, .command_capacity = backend_draw.command_capacity,
	};
	backend_draw.vertices = NULL; backend_draw.pending = NULL;
	backend_draw.indices = NULL; backend_draw.pending_indices = NULL;
	backend_draw.commands = NULL;
	backend_draw.vertex_count = backend_draw.vertex_capacity = 0;
	backend_draw.pending_count = backend_draw.pending_capacity = 0;
	backend_draw.index_count = backend_draw.index_capacity = 0;
	backend_draw.pending_index_count = backend_draw.pending_index_capacity = 0;
	backend_draw.command_count = backend_draw.command_capacity = 0;
	backend_draw.in_begin = false;
	backend_draw.deform = 0;
}

static void backend_render_capture_restore(void) {
	free(backend_draw.vertices); free(backend_draw.pending);
	free(backend_draw.indices); free(backend_draw.pending_indices);
	free(backend_draw.commands);
	backend_draw.vertices = backend_light_capture.vertices;
	backend_draw.pending = backend_light_capture.pending;
	backend_draw.vertex_count = backend_light_capture.vertex_count;
	backend_draw.vertex_capacity = backend_light_capture.vertex_capacity;
	backend_draw.pending_count = backend_light_capture.pending_count;
	backend_draw.pending_capacity = backend_light_capture.pending_capacity;
	backend_draw.indices = backend_light_capture.indices;
	backend_draw.pending_indices = backend_light_capture.pending_indices;
	backend_draw.index_count = backend_light_capture.index_count;
	backend_draw.index_capacity = backend_light_capture.index_capacity;
	backend_draw.pending_index_count = backend_light_capture.pending_index_count;
	backend_draw.pending_index_capacity = backend_light_capture.pending_index_capacity;
	backend_draw.commands = backend_light_capture.commands;
	backend_draw.command_count = backend_light_capture.command_count;
	backend_draw.command_capacity = backend_light_capture.command_capacity;
	memset(&backend_light_capture, 0, sizeof(backend_light_capture));

	backend_sdl3_upload(backend_commands);
}

static void backend_render_light_target_end(void) {
	if (backend_commands && backend_light_target) {
		backend_sdl3_upload(backend_commands);
		SDL_GPUColorTargetInfo target = {
			.texture = backend_light_target,
			.load_op = SDL_GPU_LOADOP_CLEAR,
			.store_op = SDL_GPU_STOREOP_STORE,
			/* Light buffer: black = no light contribution. Light sprites draw into it. */
			.clear_color = {0, 0, 0, 0},
		};
		SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(backend_commands, &target, 1, NULL);
		if (!pass)
			backend_sdl_fail("Failed to begin SDL GPU light pass", NULL);
		backend_draw.light_pass_draw = true;
		/* Room light content first, then spine "#light" sources accumulated on top. */
		backend_draw.light_draw_filter = 1;
		for (int32_t layer = MAX_LAYERS; layer >= 0; layer--)
			backend_sdl3_draw_layer(backend_commands, pass, layer);
		backend_draw.light_draw_filter = 2;
		for (int32_t layer = MAX_LAYERS; layer >= 0; layer--)
			backend_sdl3_draw_layer(backend_commands, pass, layer);
		backend_draw.light_draw_filter = 0;
		backend_draw.light_pass_draw = false;
		SDL_EndGPURenderPass(pass);
	}

	backend_render_capture_restore();
}

/* Lighting contract used by the game loop. */
static void backend_lighting_configure(bool enabled, const backend_lighting_params_t *params) {
	backend_draw.lighting_enabled = enabled;
	if (!enabled)
		return;
	memcpy(backend_draw.lighting_uniforms.ambient_factor, params->ambient, sizeof(params->ambient));
	memcpy(backend_draw.lighting_uniforms.dynamic_factor, params->dynamic, sizeof(params->dynamic));
	memcpy(backend_draw.lighting_uniforms.shadow_color, params->shadow, sizeof(params->shadow));
	memcpy(backend_draw.lighting_uniforms.midtone_color, params->midtone, sizeof(params->midtone));
	memcpy(backend_draw.lighting_uniforms.highlight_color, params->highlight, sizeof(params->highlight));
	backend_draw.lighting_uniforms.highlight_intensity = params->highlight_intensity;
	backend_draw.lighting_uniforms.highlight_power = params->highlight_power;
}

static bool backend_lighting_begin(void) {
	if (!backend_draw.lighting_enabled || !backend_postprocess_active)
		return false;
	backend_render_capture_begin();
	return true;
}

static void backend_lighting_end(void) {
	backend_render_light_target_end();
}

static void backend_render_side_passes(void) {}

static void backend_overlay_configure(bool enabled) {
	backend_draw.overlay_enabled = enabled;
}

static bool backend_overlay_begin(void) {
	if (!backend_draw.overlay_enabled || !backend_postprocess_active)
		return false;
	backend_render_capture_begin();
	return true;
}

static void backend_overlay_end(void) {
	if (backend_commands && backend_overlay_target) {
		backend_sdl3_upload(backend_commands);
		SDL_GPUColorTargetInfo target = {
			.texture = backend_overlay_target,
			.load_op = SDL_GPU_LOADOP_CLEAR,
			.store_op = SDL_GPU_STOREOP_STORE,
			.clear_color = {0.5f, 0.5f, 0.5f, 0.5f},
		};
		SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(backend_commands, &target, 1, NULL);
		if (!pass)
			backend_sdl_fail("Failed to begin SDL GPU overlay pass", NULL);
		for (int32_t layer = MAX_LAYERS; layer >= 0; layer--)
			backend_sdl3_draw_layer(backend_commands, pass, layer);
		SDL_EndGPURenderPass(pass);
	}

	backend_render_capture_restore();
}

static void backend_spyglass_configure(bool enabled, const backend_spyglass_params_t *params,
									   backend_texture_t normal_map, backend_texture_t overlay_map) {
	backend_draw.spyglass_enabled = enabled;
	if (!enabled) {
		backend_draw.spyglass_normal = NULL;
		backend_draw.spyglass_overlay = NULL;
		return;
	}
	if (params)
		backend_draw.spyglass_params = *params;
	backend_draw.spyglass_normal = normal_map.texture;
	backend_draw.spyglass_overlay = overlay_map.texture;
}

static SDL_GPURenderPass *backend_sdl3_begin_effect_pass(SDL_GPUTexture *texture, const char *label) {
	SDL_GPUColorTargetInfo target = {
		.texture = texture,
		.load_op = SDL_GPU_LOADOP_CLEAR,
		.store_op = SDL_GPU_STOREOP_STORE,
		.clear_color = {0, 0, 0, 1},
	};
	SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(backend_commands, &target, 1, NULL);
	if (!pass)
		backend_sdl_fail(label, NULL);
	return pass;
}

static void backend_render_effect(void) {
	if (!backend_postprocess_active)
		return;
	if (backend_pass) {
		SDL_EndGPURenderPass(backend_pass);
		backend_pass = NULL;
	}
	bool distortion = false;
	for (size_t i = 0; i < backend_draw.command_count; i++) {
		if (backend_draw.commands[i].layer == -2) {
			distortion = true;
			break;
		}
	}
	bool spyglass = backend_draw.spyglass_enabled && backend_draw.spyglass_pipeline;
	bool lighting = backend_draw.lighting_enabled;
	bool overlay = backend_draw.overlay_enabled && backend_draw.overlay_pipeline && backend_overlay_target;
	bool stages[4] = {distortion, spyglass, lighting, overlay};
	int remaining = (int)distortion + (int)spyglass + (int)lighting + (int)overlay;
	int total = remaining;
	SDL_GPUTexture *source = backend_scene_target;
	int effect_index = 0;
	SDL_GPUViewport full_viewport = {0, 0, (float)backend_target_width, (float)backend_target_height, 0, 1};
	if (total == 0) {
		backend_pass = backend_sdl3_begin_effect_pass(backend_target, "Failed to begin SDL GPU postprocess output pass");
		backend_draw.single_sample_draw = true;
		backend_sdl3_draw_layer(backend_commands, backend_pass, -2);
		backend_draw.single_sample_draw = false;
		return;
	}
	for (int stage = 0; stage < 4; stage++) {
		if (!stages[stage])
			continue;
		remaining--;
		bool last = remaining == 0;
		if (last)
			backend_pass = backend_sdl3_begin_effect_pass(backend_target, "Failed to begin SDL GPU postprocess output pass");
		else
			backend_pass = backend_sdl3_begin_effect_pass(backend_effect_targets[effect_index],
														  "Failed to begin SDL GPU postprocess effect pass");
		if (stage == 0) {
			backend_draw.single_sample_draw = true;
			backend_sdl3_draw_layer(backend_commands, backend_pass, -2);
			backend_draw.single_sample_draw = false;
		} else if (stage == 1) {
			SDL_GPUViewport viewport = full_viewport;
			const backend_spyglass_params_t *params = &backend_draw.spyglass_params;
			if (params->viewport[2] > 0.0f && params->viewport[3] > 0.0f) {
				viewport.x = params->viewport[0];
				viewport.y = params->viewport[1];
				viewport.w = params->viewport[2];
				viewport.h = params->viewport[3];
			}
			backend_sdl3_draw_spyglass(backend_commands, backend_pass, source, params,
									   backend_draw.spyglass_normal, backend_draw.spyglass_overlay, &viewport);
		} else if (stage == 2) {
			backend_sdl3_draw_lighting(backend_commands, backend_pass, source, backend_light_target,
									   &backend_draw.lighting_uniforms, &full_viewport);
		} else {
			backend_sdl3_draw_overlay(backend_commands, backend_pass, source, backend_overlay_target,
									  &full_viewport);
		}
		if (!last) {
			source = backend_effect_targets[effect_index];
			effect_index ^= 1;
			SDL_EndGPURenderPass(backend_pass);
			backend_pass = NULL;
		}
	}
}

static void backend_imgui_render(void) {
	if (backend_pass)
		backend_sdl3_imgui_draw(backend_commands, backend_pass);
}

static void backend_request_screenshot(void) {
	backend_capture_requested = true;
}

static void backend_render_end(void) {
	backend_capture_ready = false;
	if (backend_pass) {
		SDL_EndGPURenderPass(backend_pass);
		backend_pass = NULL;
		if (backend_capture_requested) {
			size_t bytes = (size_t)backend_target_width * backend_target_height * 4;
			if (bytes > UINT32_MAX) {
				fprintf(stderr, "Screenshot is too large\n");
				exit(1);
			}
			if (backend_capture)
				SDL_ReleaseGPUTransferBuffer(backend_device, backend_capture);
			backend_capture = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
				.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = (Uint32)bytes,
			});
			if (!backend_capture)
				backend_sdl_fail("Failed to create screenshot buffer", NULL);
			SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(backend_commands);
			if (!copy)
				backend_sdl_fail("Failed to begin screenshot download", NULL);
			SDL_GPUTexture *capture_texture = backend_target;
			SDL_DownloadFromGPUTexture(copy, &(SDL_GPUTextureRegion){
				.texture = capture_texture, .w = backend_target_width, .h = backend_target_height, .d = 1,
			}, &(SDL_GPUTextureTransferInfo){.transfer_buffer = backend_capture});
			SDL_EndGPUCopyPass(copy);
			backend_capture_width = backend_target_width;
			backend_capture_height = backend_target_height;
			backend_capture_ready = true;
		}
		SDL_BlitGPUTexture(backend_commands, &(SDL_GPUBlitInfo){
			.source = {.texture = backend_target, .w = backend_target_width, .h = backend_target_height},
			.destination = {.texture = backend_swapchain, .w = backend_target_width, .h = backend_target_height},
			.load_op = SDL_GPU_LOADOP_DONT_CARE, .filter = SDL_GPU_FILTER_NEAREST,
		});
	}
	if (!SDL_SubmitGPUCommandBuffer(backend_commands))
		backend_sdl_fail("Failed to submit SDL GPU frame", NULL);
	backend_commands = NULL;
	if (backend_capture_ready && !SDL_WaitForGPUIdle(backend_device))
		backend_sdl_fail("Failed to complete screenshot", NULL);
	backend_capture_requested = false;
	backend_sdl3_release_retired_textures();
}

static void backend_debug_init(void) {}
static void backend_debug_menu(void) {}
static void backend_debug_draw(void) {}

static void backend_show_mouse(uint8_t show) {
	if(show) {
		SDL_ShowCursor();
	} else {
		SDL_HideCursor();
	}
}

static int backend_max_texture_size(void) {
	SDL_Renderer* renderer = SDL_GetRenderer(backend_window);
	if (!renderer) {
        return 0;
    }

	SDL_PropertiesID props = SDL_GetRendererProperties(renderer);
    if (props == 0) {
        return 0;
    }

	int max_size = SDL_GetNumberProperty(props, SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0);
    if (max_size <= 0) {
        return 0;
    }

    return max_size;
}

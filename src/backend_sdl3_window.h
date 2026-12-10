#include "backend_sdl3_imgui.h"

static SDL_Window *backend_window;
static SDL_GPUTexture *backend_target, *backend_scene_target, *backend_msaa, *backend_swapchain;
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
	if (backend_msaa) SDL_ReleaseGPUTexture(backend_device, backend_msaa);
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
	backend_msaa = NULL;
	if (backend_sample_count != SDL_GPU_SAMPLECOUNT_1) {
		backend_msaa = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
			.type = SDL_GPU_TEXTURETYPE_2D, .format = backend_render_format,
			.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
			.width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
			.sample_count = backend_sample_count,
		});
	}
	if (!backend_target || !backend_scene_target ||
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

static void backend_render_effect(void) {
	if (!backend_pass || !backend_postprocess_active)
		return;
	SDL_EndGPURenderPass(backend_pass);
	backend_pass = NULL;
	SDL_GPUColorTargetInfo target = {
		.texture = backend_target,
		.load_op = SDL_GPU_LOADOP_CLEAR,
		.store_op = SDL_GPU_STOREOP_STORE,
		.clear_color = {0, 0, 0, 1},
	};
	backend_pass = SDL_BeginGPURenderPass(backend_commands, &target, 1, NULL);
	if (!backend_pass)
		backend_sdl_fail("Failed to begin SDL GPU postprocess output pass", NULL);
	backend_sdl3_draw_layer(backend_commands, backend_pass, -2);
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
			SDL_DownloadFromGPUTexture(copy, &(SDL_GPUTextureRegion){
				.texture = backend_target, .w = backend_target_width, .h = backend_target_height, .d = 1,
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

#include "backend_sdl3_event.h"

static void backend_run(int argc, char **argv) {
	(void)argc;
	(void)argv;
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
		backend_sdl_fail("Failed to initialise SDL3", NULL);
	backend_window = SDL_CreateWindow("Weird", 978, 664, SDL_WINDOW_RESIZABLE);
	if (!backend_window)
		backend_sdl_fail("Failed to create SDL3 window", NULL);
	backend_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL |
										SDL_GPU_SHADERFORMAT_DXIL, false, NULL);
	if (!backend_device)
		backend_sdl_fail("Failed to create SDL GPU device", NULL);
	if (!SDL_ClaimWindowForGPUDevice(backend_device, backend_window))
		backend_sdl_fail("Failed to claim SDL GPU window", NULL);

	backend_running = true;
	backend_elapsed = 1.0 / 60.0;
	app_init();
	Uint64 last_frame = SDL_GetPerformanceCounter();
	Uint64 frequency = SDL_GetPerformanceFrequency();
	while (backend_running) {
		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
				backend_running = false;
				continue;
			}
			if (backend_sdl3_imgui_event(&event))
				continue;
			int width = 0, height = 0;
			if (!SDL_GetWindowSize(backend_window, &width, &height))
				backend_sdl_fail("Failed to query SDL window size", NULL);
			float scale_x = width ? (float)backend_window_width() / width : 1.0f;
			float scale_y = height ? (float)backend_window_height() / height : 1.0f;
			backend_event_t translated;
			if (backend_sdl3_translate_event(&event, scale_x, scale_y, width, height, &translated))
				app_event(&translated);
		}
		if (!backend_running)
			break;
		Uint64 now = SDL_GetPerformanceCounter();
		backend_elapsed = (double)(now - last_frame) / (double)frequency;
		last_frame = now;
		app_frame();
	}
	app_cleanup();
	backend_sdl3_imgui_shutdown();
	if (state->font.fons)
		fonsDeleteInternal(state->font.fons);
	for (size_t i = 0; i < ng_shlenu(state->cache.images); i++)
		backend_texture_destroy(state->cache.images[i].value.texture);
	backend_sdl3_draw_shutdown();
	if (backend_capture) SDL_ReleaseGPUTransferBuffer(backend_device, backend_capture);
	if (backend_target) SDL_ReleaseGPUTexture(backend_device, backend_target);
	if (backend_msaa) SDL_ReleaseGPUTexture(backend_device, backend_msaa);
	if (backend_sampler) SDL_ReleaseGPUSampler(backend_device, backend_sampler);
	SDL_ReleaseWindowFromGPUDevice(backend_device, backend_window);
	SDL_DestroyGPUDevice(backend_device);
	SDL_DestroyWindow(backend_window);
	SDL_Quit();
}

#include "backend_sdl3_event.h"

static void backend_poll_controller(void) {
	ng_point_t left = {0.0f, 0.0f};
	ng_point_t right = {0.0f, 0.0f};
	SDL_Gamepad *pad = (SDL_Gamepad *)state->input.gamepad;
	if (pad && !state->settings.DISABLE_CONTROLLER) {
		const int dead = 8000;
		Sint16 lx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
		Sint16 ly = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
		Sint16 rx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
		Sint16 ry = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
		if (abs((int)lx) > dead) left.x = (float)lx / 32767.0f;
		if (abs((int)ly) > dead) left.y = -(float)ly / 32767.0f;
		if (abs((int)rx) > dead) right.x = (float)rx / 32767.0f;
		if (abs((int)ry) > dead) right.y = -(float)ry / 32767.0f;
	}
	if (left.x != 0.0f || left.y != 0.0f || right.x != 0.0f || right.y != 0.0f) {
		state->scene.input_mode |= (1u << 24);
		state->scene.input_mode &= ~(1u << 23);
	}
	scene_poll_controller(left, right);
}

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
			if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
				if (!state->input.gamepad) {
					SDL_Gamepad *pad = SDL_OpenGamepad(event.gdevice.which);
					if (pad) {
						state->input.gamepad = pad;
						state->input.gamepad_id = event.gdevice.which;
					}
				}
				continue;
			}
			if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
				if (state->input.gamepad && state->input.gamepad_id == event.gdevice.which) {
					SDL_CloseGamepad((SDL_Gamepad *)state->input.gamepad);
					state->input.gamepad = NULL;
					state->input.gamepad_id = 0;
				}
				continue;
			}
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

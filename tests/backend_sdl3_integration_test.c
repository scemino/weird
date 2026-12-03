#include <assert.h>
#define WEIRD_BACKEND_SDL3
#include "../src/nglib.h"

static void draw_rect(float x, float y, float width, float height) {
	backend_begin_quads();
	backend_vertex2f(x, y);
	backend_vertex2f(x + width, y);
	backend_vertex2f(x + width, y + height);
	backend_vertex2f(x, y + height);
	backend_end();
}

static void test_events(void) {
	static app_state_t test_state;
	state = &test_state;
	backend_keyboard_init();
	backend_event_t out;
	SDL_Event event = {.type = SDL_EVENT_MOUSE_MOTION};
	event.motion.x = 12;
	event.motion.y = 25;
	assert(backend_sdl3_translate_event(&event, 2, 3, 100, 80, &out));
	assert(out.type == BACKEND_EVENT_MOUSE_MOVE && out.mouse_x == 24 && out.mouse_y == 75);
	event = (SDL_Event){.type = SDL_EVENT_KEY_DOWN};
	event.key.scancode = SDL_SCANCODE_A;
	event.key.mod = SDL_KMOD_SHIFT;
	assert(backend_sdl3_translate_event(&event, 1, 1, 100, 80, &out));
	assert(out.type == BACKEND_EVENT_KEY_DOWN && out.key_code == kNGKeyA);
	assert(out.modifiers & kNGKeyModifierShift);
	event = (SDL_Event){.type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED};
	assert(backend_sdl3_translate_event(&event, 2, 2, 100, 80, &out));
	assert(out.type == BACKEND_EVENT_RESIZED && out.window_width == 100 && out.window_height == 80);
}

static void test_font(void) {
	FONScontext *font = backend_font_create(16, 16);
	font->texData[0] = 123;
	backend_font_atlas_dirty(font);
	backend_font_flush(font);
	backend_sdl3_font_t *renderer = font->params.userPtr;
	SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
		.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = 16 * 16 * 4,
	});
	assert(download);
	SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(backend_device);
	assert(commands);
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
	assert(copy);
	SDL_DownloadFromGPUTexture(copy, &(SDL_GPUTextureRegion){.texture = renderer->texture.texture, .w = 16, .h = 16, .d = 1},
							   &(SDL_GPUTextureTransferInfo){.transfer_buffer = download});
	SDL_EndGPUCopyPass(copy);
	assert(SDL_SubmitGPUCommandBuffer(commands) && SDL_WaitForGPUIdle(backend_device));
	const uint8_t *pixels = SDL_MapGPUTransferBuffer(backend_device, download, false);
	assert(pixels && pixels[0] == 255 && pixels[1] == 255 && pixels[2] == 255 && pixels[3] == 123);
	SDL_UnmapGPUTransferBuffer(backend_device, download);
	SDL_ReleaseGPUTransferBuffer(backend_device, download);
	assert(fonsExpandAtlas(font, 32, 32));
	backend_font_flush(font);
	assert(renderer->texture.width == 32 && renderer->texture.height == 32);
	fonsDeleteInternal(font);
}

static void test_frame(void) {
	int width = backend_window_width(), height = backend_window_height();
	assert(width > 0 && height > 0);
	backend_imgui_new_frame(width, height, backend_window_dpi_scale(), 1.0 / 60.0);
	igSetNextWindowPos((ImVec2){30, 30}, 0);
	igSetNextWindowSize((ImVec2){80, 50}, 0);
	igBegin("Backend integration", NULL, 0);
	igText("SDL GPU");
	igEnd();
	backend_defaults();
	backend_layer(0);
	backend_viewport(0, 0, width, height, true);
	backend_projection();
	backend_ortho(0, width, height, 0, -1, 1);
	backend_modelview();
	backend_color4f(1, 0, 0, 1);
	draw_rect(0, 0, width, height / 2.0f);
	backend_color4f(0, 0, 1, 1);
	draw_rect(0, height / 2.0f, width, height / 2.0f);
	backend_render_begin();
	backend_render_layer(0);
	backend_imgui_render();
	backend_request_screenshot();
	backend_render_end();
	ng_pack_data png = backend_take_screenshot();
	int w, h, channels;
	uint8_t *image = stbi_load_from_memory(png.data, (int)png.size, &w, &h, &channels, 4);
	assert(image && w == 320 && h == 180);
	const uint8_t *top = image + (10 * w + 10) * 4;
	const uint8_t *bottom = image + (170 * w + 10) * 4;
	assert(top[0] > 240 && top[1] < 15 && top[2] < 15);
	assert(bottom[0] < 15 && bottom[1] < 15 && bottom[2] > 240);
	stbi_image_free(image);
}

int main(void) {
	test_events();
	assert(SDL_Init(SDL_INIT_VIDEO));
	backend_window = SDL_CreateWindow("Backend integration", 160, 120, SDL_WINDOW_RESIZABLE);
	assert(backend_window);
	backend_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL |
										SDL_GPU_SHADERFORMAT_DXIL, true, NULL);
	assert(backend_device && SDL_ClaimWindowForGPUDevice(backend_device, backend_window));
	backend_renderer_setup();
	backend_texture_init();
	backend_blend_init();
	backend_imgui_setup();
	igGetIO()->IniFilename = NULL;
	test_font();
	test_frame();
	Uint32 previous_width = backend_target_width, previous_height = backend_target_height;
	assert(SDL_SetWindowSize(backend_window, 240, 160));
	assert(SDL_SyncWindow(backend_window));
	test_frame();
	assert(backend_target_width == (Uint32)backend_window_width());
	assert(backend_target_height == (Uint32)backend_window_height());
	assert(backend_target_width != previous_width || backend_target_height != previous_height);
	backend_sdl3_imgui_shutdown();
	backend_sdl3_draw_shutdown();
	SDL_ReleaseGPUTransferBuffer(backend_device, backend_capture);
	SDL_ReleaseGPUTexture(backend_device, backend_target);
	if (backend_msaa) SDL_ReleaseGPUTexture(backend_device, backend_msaa);
	SDL_ReleaseGPUSampler(backend_device, backend_sampler);
	SDL_ReleaseWindowFromGPUDevice(backend_device, backend_window);
	SDL_DestroyGPUDevice(backend_device);
	SDL_DestroyWindow(backend_window);
	SDL_Quit();
	return 0;
}

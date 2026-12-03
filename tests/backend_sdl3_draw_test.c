#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WEIRD_BACKEND_SDL3
#include "../src/backend.h"

static void quad(float x, float y, float width, float height) {
	backend_begin_quads();
	backend_vertex2f(x, y);
	backend_vertex2f(x + width, y);
	backend_vertex2f(x + width, y + height);
	backend_vertex2f(x, y + height);
	backend_end();
}

int main(void) {
	if (!SDL_Init(SDL_INIT_VIDEO))
		backend_sdl_fail("Failed to initialise SDL video", NULL);
	backend_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL |
										SDL_GPU_SHADERFORMAT_DXIL, true, NULL);
	if (!backend_device)
		backend_sdl_fail("Failed to create SDL GPU device", NULL);
	backend_render_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	backend_sample_count = SDL_GPU_SAMPLECOUNT_1;
	backend_blend_init();
	backend_texture_init();

	uint8_t yellow_pixel[] = {255, 255, 0, 255};
	backend_mip_t yellow_mip = {.data = yellow_pixel, .size = sizeof(yellow_pixel)};
	backend_texture_t yellow_texture = backend_texture_create(1, 1, 1, BACKEND_PIXELFORMAT_RGBA8, &yellow_mip, "yellow");

	SDL_GPUTexture *target = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
		.type = SDL_GPU_TEXTURETYPE_2D, .format = backend_render_format,
		.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
		.width = 32, .height = 32, .layer_count_or_depth = 1, .num_levels = 1,
		.sample_count = SDL_GPU_SAMPLECOUNT_1,
	});
	SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
		.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = 32 * 32 * 4,
	});
	if (!target || !download)
		backend_sdl_fail("Failed to create test target", NULL);

	backend_defaults();
	backend_layer(1);
	backend_viewport(0, 0, 32, 32, true);
	backend_layer(0);
	backend_viewport(0, 0, 32, 32, true);
	backend_projection();
	backend_ortho(0, 32, 32, 0, -1, 1);
	backend_modelview();
	backend_color4f(0, 1, 0, 1);
	quad(12, 12, 16, 16);
	backend_layer(1);
	backend_color4f(1, 0, 0, 1);
	backend_push_matrix();
	backend_translate(4, 4, 0);
	quad(0, 0, 20, 20);
	backend_pop_matrix();
	backend_enable_texture();
	backend_texture_bind(yellow_texture);
	backend_color4f(1, 1, 1, 1);
	quad(0, 24, 8, 8);
	backend_texture_destroy(yellow_texture);
	backend_disable_texture();
	backend_color4f(0, 1, 0, 1);
	quad(24, 0, 8, 8);
	backend_set_blend(BACKEND_BLEND_ADD);
	backend_color4f(1, 0, 0, 0.5f);
	quad(24, 0, 8, 8);

	SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(backend_device);
	if (!commands)
		backend_sdl_fail("Failed to create test command buffer", NULL);
	backend_sdl3_upload(commands);
	SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){
		.texture = target, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE,
		.clear_color = {0, 0, 0, 1},
	}, 1, NULL);
	if (!pass)
		backend_sdl_fail("Failed to begin test render pass", NULL);
	backend_sdl3_draw_layer(pass, 1);
	backend_sdl3_draw_layer(pass, 0);
	SDL_EndGPURenderPass(pass);
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
	if (!copy)
		backend_sdl_fail("Failed to begin test download", NULL);
	SDL_DownloadFromGPUTexture(copy, &(SDL_GPUTextureRegion){.texture = target, .w = 32, .h = 32, .d = 1},
							   &(SDL_GPUTextureTransferInfo){.transfer_buffer = download});
	SDL_EndGPUCopyPass(copy);
	if (!SDL_SubmitGPUCommandBuffer(commands) || !SDL_WaitForGPUIdle(backend_device))
		backend_sdl_fail("Failed to submit test render", NULL);
	uint8_t *pixels = SDL_MapGPUTransferBuffer(backend_device, download, false);
	if (!pixels)
		backend_sdl_fail("Failed to map test pixels", NULL);
	uint8_t *background = pixels + (2 * 32 + 2) * 4;
	uint8_t *red = pixels + (6 * 32 + 6) * 4;
	uint8_t *green = pixels + (16 * 32 + 16) * 4;
	uint8_t *yellow = pixels + (28 * 32 + 4) * 4;
	uint8_t *add = pixels + (4 * 32 + 28) * 4;
	assert(background[0] == 0 && background[1] == 0 && background[2] == 0);
	assert(red[0] == 255 && red[1] == 0 && red[2] == 0);
	assert(green[0] == 0 && green[1] == 255 && green[2] == 0);
	assert(yellow[0] == 255 && yellow[1] == 255 && yellow[2] == 0);
	assert(add[0] >= 127 && add[0] <= 128 && add[1] == 255 && add[2] == 0);
	SDL_UnmapGPUTransferBuffer(backend_device, download);
	SDL_ReleaseGPUTransferBuffer(backend_device, download);
	SDL_ReleaseGPUTexture(backend_device, target);
	backend_sdl3_draw_shutdown();
	SDL_ReleaseGPUSampler(backend_device, backend_sampler);
	SDL_DestroyGPUDevice(backend_device);
	SDL_Quit();
	return 0;
}

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WEIRD_BACKEND_SDL3
#include "../src/backend.h"

static void check_texture_data(backend_texture_t texture, int level, int width, int height,
							   const uint8_t *expected, Uint32 size) {
	SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
		.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
		.size = size,
	});
	if (!download)
		backend_sdl_fail("Failed to create download buffer", NULL);
	SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(backend_device);
	if (!commands)
		backend_sdl_fail("Failed to acquire download command buffer", NULL);
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
	if (!copy)
		backend_sdl_fail("Failed to begin texture download", NULL);
	SDL_DownloadFromGPUTexture(copy,
		&(SDL_GPUTextureRegion){.texture = texture.texture, .mip_level = (Uint32)level,
								.w = (Uint32)width, .h = (Uint32)height, .d = 1},
		&(SDL_GPUTextureTransferInfo){.transfer_buffer = download});
	SDL_EndGPUCopyPass(copy);
	if (!SDL_SubmitGPUCommandBuffer(commands) || !SDL_WaitForGPUIdle(backend_device))
		backend_sdl_fail("Failed to download texture", NULL);
	void *mapped = SDL_MapGPUTransferBuffer(backend_device, download, false);
	if (!mapped)
		backend_sdl_fail("Failed to map download buffer", NULL);
	assert(memcmp(mapped, expected, size) == 0);
	SDL_UnmapGPUTransferBuffer(backend_device, download);
	SDL_ReleaseGPUTransferBuffer(backend_device, download);
}

int main(void) {
	if (!SDL_Init(SDL_INIT_VIDEO))
		backend_sdl_fail("Failed to initialise SDL video", NULL);
	backend_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL |
										SDL_GPU_SHADERFORMAT_DXIL, true, NULL);
	if (!backend_device)
		backend_sdl_fail("Failed to create SDL GPU device", NULL);
	backend_texture_init();

	uint8_t rgba[4 * 3 * 4];
	for (size_t i = 0; i < sizeof(rgba); i++)
		rgba[i] = (uint8_t)(i * 3);
	backend_mip_t pixels = {.data = rgba, .size = sizeof(rgba)};
	backend_texture_t texture = backend_texture_create(4, 3, 1, BACKEND_PIXELFORMAT_RGBA8, &pixels, "rgba");
	assert(backend_texture_valid(texture));
	assert(backend_texture_width(texture) == 4);
	assert(backend_texture_height(texture) == 3);
	backend_texture_bind(texture);
	assert(backend_bound_texture == texture.texture);
	check_texture_data(texture, 0, 4, 3, rgba, sizeof(rgba));
	backend_texture_destroy(texture);
	assert(backend_bound_texture == NULL);

	if (SDL_GPUTextureSupportsFormat(backend_device, SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM,
									 SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
		uint8_t bc7[2][16];
		for (size_t i = 0; i < sizeof(bc7); i++)
			((uint8_t *)bc7)[i] = (uint8_t)(i * 7);
		backend_mip_t mips[] = {
			{.data = bc7[0], .size = sizeof(bc7[0])},
			{.data = bc7[1], .size = sizeof(bc7[1])},
		};
		texture = backend_texture_create(4, 4, 2, BACKEND_PIXELFORMAT_BC7, mips, "bc7");
		assert(backend_texture_valid(texture));
		check_texture_data(texture, 0, 4, 4, bc7[0], sizeof(bc7[0]));
		check_texture_data(texture, 1, 2, 2, bc7[1], sizeof(bc7[1]));
		backend_texture_destroy(texture);
	} else {
		fprintf(stderr, "BC7 is not supported on this GPU; BC7 test skipped\n");
	}

	SDL_WaitForGPUIdle(backend_device);
	backend_sdl3_draw_shutdown();
	SDL_ReleaseGPUSampler(backend_device, backend_sampler);
	SDL_DestroyGPUDevice(backend_device);
	SDL_Quit();
	return 0;
}

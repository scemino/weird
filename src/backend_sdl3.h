#include <SDL3/SDL.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct backend_texture_t {
	SDL_GPUTexture *texture;
	int width;
	int height;
} backend_texture_t;

static SDL_GPUDevice *backend_device;
static SDL_GPUSampler *backend_sampler;
static SDL_GPUTexture *backend_bound_texture;
static SDL_GPUSampler *backend_bound_sampler;
static void backend_sdl3_retire_texture(SDL_GPUTexture *texture);

static void backend_sdl_fail(const char *operation, const char *label) {
	fprintf(stderr, "%s%s%s: %s\n", operation, label ? ": " : "", label ? label : "", SDL_GetError());
	exit(1);
}

static void backend_texture_init(void) {
	backend_sampler = SDL_CreateGPUSampler(backend_device, &(SDL_GPUSamplerCreateInfo){
		.min_filter = SDL_GPU_FILTER_NEAREST,
		.mag_filter = SDL_GPU_FILTER_NEAREST,
		.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
		.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
		.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
		.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
		.max_lod = FLT_MAX,
	});
	if (!backend_sampler)
		backend_sdl_fail("Failed to create texture sampler", NULL);
	backend_bound_sampler = backend_sampler;
}

static backend_texture_t backend_texture_create(int width, int height, int mip_count,
												backend_pixel_format_t format,
												const backend_mip_t *mips, const char *label) {
	if (width <= 0 || height <= 0 || mip_count <= 0 || mip_count > BACKEND_MAX_MIP_LEVELS) {
		fprintf(stderr, "Invalid texture dimensions or mip count: %s\n", label);
		exit(1);
	}
	SDL_GPUTextureFormat pixel_format;
	switch (format) {
	case BACKEND_PIXELFORMAT_RGBA8: pixel_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM; break;
	case BACKEND_PIXELFORMAT_BC7: pixel_format = SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM; break;
	default:
		fprintf(stderr, "Unsupported texture format: %s\n", label);
		exit(1);
	}
	if (!SDL_GPUTextureSupportsFormat(backend_device, pixel_format, SDL_GPU_TEXTURETYPE_2D,
									  SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
		fprintf(stderr, "GPU does not support texture format for %s\n", label);
		exit(1);
	}

	Uint32 offsets[BACKEND_MAX_MIP_LEVELS];
	size_t total = 0;
	int mip_width = width;
	int mip_height = height;
	for (int i = 0; i < mip_count; i++) {
		Uint32 size = SDL_CalculateGPUTextureFormatSize(pixel_format, mip_width, mip_height, 1);
		if (!size || !mips[i].data || mips[i].size != size || total > UINT32_MAX - 15u) {
			fprintf(stderr, "Invalid mip level %d for texture %s\n", i, label);
			exit(1);
		}
		total = (total + 15u) & ~(size_t)15u;
		if (size > UINT32_MAX - total) {
			fprintf(stderr, "Texture too large: %s\n", label);
			exit(1);
		}
		offsets[i] = (Uint32)total;
		total += size;
		mip_width = mip_width > 1 ? mip_width / 2 : 1;
		mip_height = mip_height > 1 ? mip_height / 2 : 1;
	}

	SDL_GPUTexture *texture = SDL_CreateGPUTexture(backend_device, &(SDL_GPUTextureCreateInfo){
		.type = SDL_GPU_TEXTURETYPE_2D,
		.format = pixel_format,
		.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
		.width = (Uint32)width,
		.height = (Uint32)height,
		.layer_count_or_depth = 1,
		.num_levels = (Uint32)mip_count,
		.sample_count = SDL_GPU_SAMPLECOUNT_1,
	});
	if (!texture)
		backend_sdl_fail("Failed to create texture", label);
	SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
		.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
		.size = (Uint32)total,
	});
	if (!transfer)
		backend_sdl_fail("Failed to create texture upload buffer", label);
	uint8_t *mapped = SDL_MapGPUTransferBuffer(backend_device, transfer, false);
	if (!mapped)
		backend_sdl_fail("Failed to map texture upload buffer", label);
	for (int i = 0; i < mip_count; i++)
		memcpy(mapped + offsets[i], mips[i].data, mips[i].size);
	SDL_UnmapGPUTransferBuffer(backend_device, transfer);

	SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(backend_device);
	if (!commands)
		backend_sdl_fail("Failed to acquire texture upload command buffer", label);
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
	if (!copy)
		backend_sdl_fail("Failed to begin texture upload", label);
	mip_width = width;
	mip_height = height;
	for (int i = 0; i < mip_count; i++) {
		SDL_UploadToGPUTexture(copy,
			&(SDL_GPUTextureTransferInfo){.transfer_buffer = transfer, .offset = offsets[i]},
			&(SDL_GPUTextureRegion){.texture = texture, .mip_level = (Uint32)i,
									.w = (Uint32)mip_width, .h = (Uint32)mip_height, .d = 1}, false);
		mip_width = mip_width > 1 ? mip_width / 2 : 1;
		mip_height = mip_height > 1 ? mip_height / 2 : 1;
	}
	SDL_EndGPUCopyPass(copy);
	if (!SDL_SubmitGPUCommandBuffer(commands))
		backend_sdl_fail("Failed to submit texture upload", label);
	SDL_ReleaseGPUTransferBuffer(backend_device, transfer);
	return (backend_texture_t){.texture = texture, .width = width, .height = height};
}

static void backend_texture_destroy(backend_texture_t texture) {
	if (backend_bound_texture == texture.texture)
		backend_bound_texture = NULL;
	backend_sdl3_retire_texture(texture.texture);
}

static int backend_texture_valid(backend_texture_t texture) {
	return texture.texture != NULL;
}

static int backend_texture_width(backend_texture_t texture) {
	return texture.width;
}

static int backend_texture_height(backend_texture_t texture) {
	return texture.height;
}

static void backend_texture_bind(backend_texture_t texture) {
	backend_bound_texture = texture.texture;
	backend_bound_sampler = backend_sampler;
}

static void backend_texture_update_rgba(backend_texture_t texture, const uint8_t *pixels) {
	size_t size = (size_t)texture.width * (size_t)texture.height * 4;
	if (size > UINT32_MAX) {
		fprintf(stderr, "Texture update is too large\n");
		exit(1);
	}
	SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
		.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (Uint32)size,
	});
	if (!transfer)
		backend_sdl_fail("Failed to create texture update buffer", NULL);
	void *mapped = SDL_MapGPUTransferBuffer(backend_device, transfer, false);
	if (!mapped)
		backend_sdl_fail("Failed to map texture update buffer", NULL);
	memcpy(mapped, pixels, size);
	SDL_UnmapGPUTransferBuffer(backend_device, transfer);
	SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(backend_device);
	if (!commands)
		backend_sdl_fail("Failed to acquire texture update commands", NULL);
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
	if (!copy)
		backend_sdl_fail("Failed to begin texture update", NULL);
	SDL_UploadToGPUTexture(copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = transfer},
						   &(SDL_GPUTextureRegion){.texture = texture.texture, .w = texture.width,
												   .h = texture.height, .d = 1}, false);
	SDL_EndGPUCopyPass(copy);
	if (!SDL_SubmitGPUCommandBuffer(commands))
		backend_sdl_fail("Failed to submit texture update", NULL);
	SDL_ReleaseGPUTransferBuffer(backend_device, transfer);
}

static void backend_max_display_resolution(int *width, int *height) {
	SDL_Rect bounds;
	if (SDL_GetDisplayBounds(0, &bounds) != 0)
		backend_sdl_fail("Failed to query desktop display mode", NULL);
	*width = bounds.w;
	*height = bounds.h;
}

#include "backend_sdl3_draw.h"

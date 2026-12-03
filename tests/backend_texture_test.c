#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define SOKOL_DUMMY_BACKEND
#define SOKOL_IMPL
#include "../libs/sokol/sokol_gfx.h"
#include "../libs/sokol/util/sokol_gl.h"

#include "../src/backend.h"

int main(void) {
	sg_setup(&(sg_desc){0});
	sgl_setup(&(sgl_desc_t){0});
	backend_texture_init();

	uint8_t rgba[4 * 3 * 4] = {0};
	backend_mip_t pixels = {.data = rgba, .size = sizeof(rgba)};
	backend_texture_t texture = backend_texture_create(4, 3, 1, BACKEND_PIXELFORMAT_RGBA8, &pixels, "rgba");
	assert(backend_texture_valid(texture));
	assert(backend_texture_width(texture) == 4);
	assert(backend_texture_height(texture) == 3);
	assert(sg_query_image_state(texture.image) == SG_RESOURCESTATE_VALID);
	backend_texture_bind(texture);
	backend_texture_destroy(texture);
	assert(sg_query_image_state(texture.image) == SG_RESOURCESTATE_INVALID);

	uint8_t bc7[2][16] = {{0}};
	backend_mip_t mips[] = {
		{.data = bc7[0], .size = sizeof(bc7[0])},
		{.data = bc7[1], .size = sizeof(bc7[1])},
	};
	texture = backend_texture_create(4, 4, 2, BACKEND_PIXELFORMAT_BC7, mips, "bc7");
	assert(backend_texture_valid(texture));
	assert(backend_texture_width(texture) == 4);
	assert(backend_texture_height(texture) == 4);
	assert(sg_query_image_state(texture.image) == SG_RESOURCESTATE_VALID);
	backend_texture_destroy(texture);

	sg_destroy_sampler(backend_sampler);
	sgl_shutdown();
	sg_shutdown();
	return 0;
}

typedef struct backend_sdl3_font_t {
	backend_texture_t texture;
	SDL_GPUSampler *sampler;
	uint8_t *rgba;
	size_t rgba_capacity;
	bool dirty;
} backend_sdl3_font_t;

static int backend_sdl3_font_resize(void *user, int width, int height) {
	backend_sdl3_font_t *font = user;
	if (font->texture.texture && font->texture.width == width && font->texture.height == height) {
		font->dirty = true;
		return 1;
	}
	if (width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / 4 / (size_t)height) {
		fprintf(stderr, "Invalid font atlas dimensions\n");
		exit(1);
	}
	size_t size = (size_t)width * (size_t)height * 4;
	uint8_t *blank = calloc(1, size);
	if (!blank) {
		fprintf(stderr, "Failed to allocate font atlas\n");
		exit(1);
	}
	backend_mip_t pixels = {.data = blank, .size = size};
	backend_texture_t texture = backend_texture_create(width, height, 1, BACKEND_PIXELFORMAT_RGBA8, &pixels, "font atlas");
	free(blank);
	backend_sdl3_retire_texture(font->texture.texture);
	font->texture = texture;
	font->dirty = true;
	return 1;
}

static void backend_sdl3_font_delete(void *user) {
	backend_sdl3_font_t *font = user;
	backend_sdl3_retire_texture(font->texture.texture);
	if (font->sampler)
		SDL_ReleaseGPUSampler(backend_device, font->sampler);
	free(font->rgba);
	free(font);
}

static FONScontext *backend_font_create(int width, int height) {
	backend_sdl3_font_t *font = calloc(1, sizeof(*font));
	if (!font) {
		fprintf(stderr, "Failed to allocate font backend\n");
		exit(1);
	}
	font->sampler = SDL_CreateGPUSampler(backend_device, &(SDL_GPUSamplerCreateInfo){
		.min_filter = SDL_GPU_FILTER_LINEAR,
		.mag_filter = SDL_GPU_FILTER_LINEAR,
		.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
		.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.max_lod = FLT_MAX,
	});
	if (!font->sampler)
		backend_sdl_fail("Failed to create font sampler", NULL);
	FONSparams params = {
		.width = width, .height = height, .flags = FONS_ZERO_BOTTOMLEFT,
		.userPtr = font, .renderCreate = backend_sdl3_font_resize,
		.renderResize = backend_sdl3_font_resize, .renderDelete = backend_sdl3_font_delete,
	};
	FONScontext *context = fonsCreateInternal(&params);
	if (!context) {
		fprintf(stderr, "Failed to create font atlas\n");
		exit(1);
	}
	return context;
}

static void backend_font_atlas_dirty(FONScontext *context) {
	backend_sdl3_font_t *font = context->params.userPtr;
	font->dirty = true;
}

static void backend_font_flush(FONScontext *context) {
	backend_sdl3_font_t *font = context->params.userPtr;
	if (!font->dirty)
		return;
	int width, height;
	const uint8_t *atlas = fonsGetTextureData(context, &width, &height);
	size_t pixel_count = (size_t)width * (size_t)height;
	if (pixel_count > SIZE_MAX / 4) {
		fprintf(stderr, "Font atlas is too large\n");
		exit(1);
	}
	size_t size = pixel_count * 4;
	if (font->rgba_capacity < size) {
		uint8_t *rgba = realloc(font->rgba, size);
		if (!rgba) {
			fprintf(stderr, "Failed to allocate font atlas pixels\n");
			exit(1);
		}
		font->rgba = rgba;
		font->rgba_capacity = size;
	}
	for (size_t i = 0; i < pixel_count; i++) {
		font->rgba[4*i] = font->rgba[4*i+1] = font->rgba[4*i+2] = 255;
		font->rgba[4*i+3] = atlas[i];
	}
	backend_texture_update_rgba(font->texture, font->rgba);
	font->dirty = false;
}

static void backend_font_begin(FONScontext *context) {
	backend_sdl3_font_t *font = context->params.userPtr;
	backend_bound_texture = font->texture.texture;
	backend_bound_sampler = font->sampler;
	backend_push_blend();
	backend_set_blend(BACKEND_BLEND_NORMAL);
}

static void backend_font_end(void) {
	backend_pop_blend();
}

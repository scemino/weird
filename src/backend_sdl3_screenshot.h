static ng_pack_data_t backend_take_screenshot(void) {
	if (!backend_capture_ready || !backend_capture) {
		fprintf(stderr, "Screenshot unavailable while the window has no drawable\n");
		return (ng_pack_data_t){0};
	}
	bool bgra;
	switch (backend_render_format) {
	case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
	case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:
		bgra = true;
		break;
	case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
	case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:
		bgra = false;
		break;
	default:
		fprintf(stderr, "Unsupported screenshot pixel format: %d\n", (int)backend_render_format);
		return (ng_pack_data_t){0};
	}
	const uint8_t *source = SDL_MapGPUTransferBuffer(backend_device, backend_capture, false);
	if (!source)
		backend_sdl_fail("Failed to map screenshot", NULL);
	const int out_width = 320, out_height = 180, channels = 4;
	uint8_t *pixels = malloc((size_t)out_width * out_height * channels);
	if (!pixels) {
		SDL_UnmapGPUTransferBuffer(backend_device, backend_capture);
		fprintf(stderr, "Failed to allocate screenshot pixels\n");
		return (ng_pack_data_t){0};
	}
	for (int y = 0; y < out_height; y++) {
		Uint32 sy = (Uint32)((uint64_t)y * backend_capture_height / out_height);
		for (int x = 0; x < out_width; x++) {
			Uint32 sx = (Uint32)((uint64_t)x * backend_capture_width / out_width);
			size_t src = ((size_t)sy * backend_capture_width + sx) * 4;
			size_t dst = ((size_t)y * out_width + x) * 4;
			pixels[dst] = source[src + (bgra ? 2 : 0)];
			pixels[dst + 1] = source[src + 1];
			pixels[dst + 2] = source[src + (bgra ? 0 : 2)];
			pixels[dst + 3] = source[src + 3];
		}
	}
	SDL_UnmapGPUTransferBuffer(backend_device, backend_capture);
	int length = 0;
	uint8_t *encoded = stbi_write_png_to_mem(pixels, out_width * channels, out_width, out_height, channels, &length);
	free(pixels);
	if (!encoded) {
		fprintf(stderr, "Failed to encode screenshot PNG\n");
		return (ng_pack_data_t){0};
	}
	static uint8_t *buffer;
	static size_t capacity;
	if ((size_t)length > capacity) {
		uint8_t *new_buffer = realloc(buffer, (size_t)length);
		if (!new_buffer) {
			STBIW_FREE(encoded);
			fprintf(stderr, "Failed to allocate screenshot PNG\n");
			return (ng_pack_data_t){0};
		}
		buffer = new_buffer;
		capacity = (size_t)length;
	}
	memcpy(buffer, encoded, (size_t)length);
	STBIW_FREE(encoded);
	return (ng_pack_data_t){.data = buffer, .size = (uint32_t)length};
}

static ng_pack_data_t backend_take_screenshot(void) {
	int src_width = backend_window_width();
	int src_height = backend_window_height();
	int out_width = 320;
	int out_height = 180;
	int channels = 4;

	uint8_t *src_pixels = malloc(src_width * src_height * channels);
	uint8_t *out_pixels = malloc(out_width * out_height * channels);
	if (!src_pixels || !out_pixels) {
		fprintf(stderr, "Failed to allocate screenshot buffer\n");
		free(src_pixels);
		free(out_pixels);
		return (ng_pack_data_t){0};
	}

	#if defined(__APPLE__)
	{
		extern _sg_state_t _sg;

		const void *drawable_ptr = sapp_get_swapchain().metal.current_drawable;
		if (!drawable_ptr) {
			fprintf(stderr, "Failed to get current drawable\n");
			free(src_pixels);
			free(out_pixels);
			return (ng_pack_data_t){0};
		}

		id drawable_obj = (__bridge id)drawable_ptr;
		id<MTLTexture> source_tex = [drawable_obj texture];

		if (!source_tex) {
			fprintf(stderr, "Failed to get drawable texture\n");
			free(src_pixels);
			free(out_pixels);
			return (ng_pack_data_t){0};
		}

		MTLTextureDescriptor *textureDescriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
			width:src_width height:src_height mipmapped:NO];
		textureDescriptor.storageMode = MTLStorageModeManaged;
		textureDescriptor.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		id<MTLTexture> temp_texture = [_sg.mtl.device newTextureWithDescriptor:textureDescriptor];

		if (temp_texture) {
			id<MTLCommandBuffer> cmdbuffer = [_sg.mtl.cmd_queue commandBuffer];
			id<MTLBlitCommandEncoder> blitcmd = [cmdbuffer blitCommandEncoder];

			[blitcmd copyFromTexture:source_tex sourceSlice:0 sourceLevel:0
				sourceOrigin:MTLOriginMake(0,0,0) sourceSize:MTLSizeMake(src_width,src_height,1)
				toTexture:temp_texture destinationSlice:0 destinationLevel:0
				destinationOrigin:MTLOriginMake(0,0,0)];

			[blitcmd synchronizeTexture:temp_texture slice:0 level:0];
			[blitcmd endEncoding];

			[cmdbuffer commit];
			[cmdbuffer waitUntilCompleted];

			MTLRegion region = MTLRegionMake2D(0, 0, src_width, src_height);
			NSUInteger rowbyte = src_width * 4;
			[temp_texture getBytes:src_pixels bytesPerRow:rowbyte fromRegion:region mipmapLevel:0];
		}

		float x_ratio = (float)src_width / out_width;
		float y_ratio = (float)src_height / out_height;

		for (int y = 0; y < out_height; y++) {
			for (int x = 0; x < out_width; x++) {
				int src_x = (int)(x * x_ratio);
				int src_y = (int)(y * y_ratio);

				int src_idx = (src_y * src_width + src_x) * 4;
				int dst_idx = (y * out_width + x) * 4;

				// Convert BGRA to RGBA
				out_pixels[dst_idx] = src_pixels[src_idx + 2];     // R
				out_pixels[dst_idx + 1] = src_pixels[src_idx + 1]; // G
				out_pixels[dst_idx + 2] = src_pixels[src_idx];     // B
				out_pixels[dst_idx + 3] = src_pixels[src_idx + 3]; // A
			}
		}
	}
	#elif defined(SOKOL_GLCORE)
	{
		glReadPixels(0, 0, src_width, src_height, GL_RGBA, GL_UNSIGNED_BYTE, src_pixels);

		float x_ratio = (float)src_width / out_width;
		float y_ratio = (float)src_height / out_height;

		for (int y = 0; y < out_height; y++) {
			for (int x = 0; x < out_width; x++) {
				int src_x = (int)(x * x_ratio);
				int src_y = (int)(y * y_ratio);

				int src_idx = (src_y * src_width + src_x) * 4;
				int dst_idx = (y * out_width + x) * 4;

				out_pixels[dst_idx] = src_pixels[src_idx];         // R
				out_pixels[dst_idx + 1] = src_pixels[src_idx + 1]; // G
				out_pixels[dst_idx + 2] = src_pixels[src_idx + 2]; // B
				out_pixels[dst_idx + 3] = src_pixels[src_idx + 3]; // A
			}
		}
	}
	#elif defined(_WIN32)
	{
		extern _sg_state_t _sg;

		ID3D11Device *device = (ID3D11Device *)_sg.d3d11.dev;
		ID3D11DeviceContext *context = (ID3D11DeviceContext *)_sg.d3d11.ctx;
		ID3D11RenderTargetView *rtv = (ID3D11RenderTargetView *)sglue_swapchain().d3d11.render_view;

		if (!device || !context || !rtv) {
			fprintf(stderr, "Failed to get D3D11 objects\n");
			free(src_pixels);
			free(out_pixels);
			return (ng_pack_data_t){0};
		}

		ID3D11Resource *resource = NULL;
		rtv->lpVtbl->GetResource(rtv, &resource);

		D3D11_TEXTURE2D_DESC desc = {0};
		desc.Width = src_width;
		desc.Height = src_height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_STAGING;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

		ID3D11Texture2D *staging = NULL;
		device->lpVtbl->CreateTexture2D(device, &desc, NULL, &staging);

		if (staging) {
			context->lpVtbl->CopyResource(context, (ID3D11Resource *)staging, resource);

			D3D11_MAPPED_SUBRESOURCE mapped = {0};
			context->lpVtbl->Map(context, (ID3D11Resource *)staging, 0, D3D11_MAP_READ, 0, &mapped);

			uint8_t *src = (uint8_t *)mapped.pData;
			for (int y = 0; y < src_height; y++) {
				memcpy(src_pixels + y * src_width * 4, src + y * mapped.RowPitch, src_width * 4);
			}

			context->lpVtbl->Unmap(context, (ID3D11Resource *)staging, 0);

			float x_ratio = (float)src_width / out_width;
			float y_ratio = (float)src_height / out_height;

			for (int y = 0; y < out_height; y++) {
				for (int x = 0; x < out_width; x++) {
					int src_x = (int)(x * x_ratio);
					int src_y = (int)(y * y_ratio);

					int src_idx = (src_y * src_width + src_x) * 4;
					int dst_idx = (y * out_width + x) * 4;

					out_pixels[dst_idx] = src_pixels[src_idx];         // R
					out_pixels[dst_idx + 1] = src_pixels[src_idx + 1]; // G
					out_pixels[dst_idx + 2] = src_pixels[src_idx + 2]; // B
					out_pixels[dst_idx + 3] = src_pixels[src_idx + 3]; // A
				}
			}

			staging->lpVtbl->Release(staging);
		}

		if (resource) resource->lpVtbl->Release(resource);
	}
	#else
	{
		fprintf(stderr, "Screenshot not supported on this platform\n");
		free(src_pixels);
		free(out_pixels);
		return (ng_pack_data_t){0};
	}
	#endif

	int out_len = 0;
	uint8_t* png_data = NULL;
	uint8_t* png_data_src = stbi_write_png_to_mem(out_pixels, out_width*channels, out_width, out_height, channels, &out_len);
	if (!png_data_src) {
		fprintf(stderr, "Failed to write PNG\n");
		out_len = 0;
	} else {
		// one reusable buffer: the screenshot is consumed before the next one is taken
		static uint8_t *shot_buf;
		static int shot_cap;
		if (out_len > shot_cap) {
			shot_buf = (uint8_t *)realloc(shot_buf, out_len);
			shot_cap = out_len;
		}
		png_data = shot_buf;
		memcpy(png_data, png_data_src, out_len);
	}

	free(src_pixels);
	free(out_pixels);
	STBIW_FREE(png_data_src);
	return (ng_pack_data_t){.data = png_data, .size = out_len};
}

#define SCREEN_WIDTH (1280.f)
#define SCREEN_HEIGHT (960.f)

static void img_absolute_bounds(ng_game_image_t *img, float *bounds);
static ng_point_t img_align_offset(ng_game_image_t *img);
static backend_texture_t gfx_load_image(ng_image_t *sprite);

static void _draw_rect(float x, float y, float w, float h) {
	backend_vertex2f(x, y);
	backend_vertex2f(x, y);
	backend_vertex2f(x + w, y);
	backend_vertex2f(x, y + h);
	backend_vertex2f(x + w, y + h);
	backend_vertex2f(x + w, y + h);
}

typedef struct circle_t {
	float cx;
	float cy;
	float radius;
	int segments;
} circle_t;

static void gfx_draw_circle(circle_t circle) {
	if (circle.segments <= 0)
		circle.segments = 12;
	backend_begin_line_strip();
	for (int i = 0; i <= circle.segments; ++i) {
		float angle = (2.0f * (float)M_PI * i) / circle.segments;
		backend_vertex2f(circle.cx + cosf(angle) * circle.radius, circle.cy + sinf(angle) * circle.radius);
	}
	backend_end();
}

static void _draw_corner(float x, float y, float rx, float ry) {
	static float _SIN[16] = {
		0.000000f,
		0.104528f,
		0.207912f,
		0.309017f,
		0.406737f,
		0.500000f,
		0.587785f,
		0.669131f,
		0.743145f,
		0.809017f,
		0.866025f,
		0.913545f,
		0.951057f,
		0.978148f,
		0.994522f,
		1.000000f,
	};

	x -= rx;
	y -= ry;
	backend_vertex2f(x, y);
	for (int i = 0; i < 16; ++i) {
		backend_vertex2f(x, y);
		backend_vertex2f(x + (rx * _SIN[15 - i]), y + (ry * _SIN[i]));
	}
	backend_vertex2f(x + (rx * _SIN[0]), y + (ry * _SIN[15]));
}

static void _draw_rect_radius(float x, float y, float w, float h, float r) {
	if (r <= 0.0f) {
		_draw_rect(x, y, w, h);
		return;
	}

	const float two_r = r + r;
	_draw_corner(x, y, -r, -r);
	_draw_corner(x + w, y, r, -r);
	_draw_rect(x + r, y, w - two_r, r);

	_draw_corner(x, y + h, -r, r);
	_draw_corner(x + w, y + h, r, r);
	_draw_rect(x + r, y + h - r, w - two_r, r);

	_draw_rect(x, y + r, r, h - two_r);
	_draw_rect(x + r, y + r, w - two_r, h - two_r);
	_draw_rect(x + w - r, y + r, r, h - two_r);
}

static void gfx_init(void) {
	backend_texture_init();
}

static void gfx_draw_sprite(ng_image_t *sprite, color_t color) {
	if (!sprite || !sprite->image_name.size)
		return;
	backend_enable_texture();
	backend_texture_t texture = gfx_load_image(sprite);
	backend_texture_bind(texture);
	int width = backend_texture_width(texture);
	int height = backend_texture_height(texture);
	ng_spritesheet_image_t *ss_img = sprite->ss_img;

	float tx0, ty0, tx1, ty1;
	float px0, py0, px1, py1;

	if (ss_img) {
		tx0 = (float)(ss_img->frame.x1) / width;
		ty0 = (float)(ss_img->frame.y1) / height;
		tx1 = (float)(ss_img->frame.x2) / width;
		ty1 = (float)(ss_img->frame.y2) / height;

		px0 = ss_img->spriteSourceSize.x1 - ss_img->sourceSize.x * 0.5f + sprite->offset.x;
		py0 = (ss_img->sourceSize.y - ss_img->spriteSourceSize.y2) - ss_img->sourceSize.y * 0.5f + sprite->offset.y;
		px1 = px0 + rect_width(ss_img->spriteSourceSize);
		py1 = py0 + rect_height(ss_img->spriteSourceSize);
	} else {
		tx0 = 0.0f;
		ty0 = 0.0f;
		tx1 = 1.0f;
		ty1 = 1.0f;
		float w = (float)width;
		float h = (float)height;
		px0 = -w * 0.5f;
		py0 = -h * 0.5f;
		px1 = w * 0.5f;
		py1 = h * 0.5f;
	}

	backend_color4f(color.r, color.g, color.b, color.a);
	if (gfx_stan_active) {
		stan_begin(color);
		stan_vertex(px0, py0, tx0, ty1);
		stan_vertex(px1, py0, tx1, ty1);
		stan_vertex(px1, py1, tx1, ty0);
		stan_vertex(px0, py1, tx0, ty0);
		stan_end();
		return;
	}
	if (gfx_deform && gfx_deform->kind != DEFORM_NONE) {
		// split the quad so that the vertex shader has inner vertices to move
		const float bounds[4] = {px0, py0, px1 - px0, py1 - py0};
		deform_begin(gfx_deform, bounds);
		int cols, rows;
		deform_grid(gfx_deform, bounds, &cols, &rows);
		for (int j = 0; j <= rows; j++) {
			float fy = (float)j / rows;
			for (int i = 0; i <= cols; i++) {
				float fx = (float)i / cols;
				deform_vertex(px0 + (px1 - px0) * fx, py0 + (py1 - py0) * fy,
							  tx0 + (tx1 - tx0) * fx, ty1 + (ty0 - ty1) * fy);
			}
		}
		for (int j = 0; j < rows; j++) {
			for (int i = 0; i < cols; i++) {
				unsigned a = (unsigned)(j * (cols + 1) + i), b = a + 1, c = a + (unsigned)(cols + 1), d = c + 1;
				deform_index(a); deform_index(b); deform_index(d);
				deform_index(a); deform_index(d); deform_index(c);
			}
		}
		deform_end();
		return;
	}
	backend_begin_quads();
	backend_vertex2f_uv2f(px0, py0, tx0, ty1);
	backend_vertex2f_uv2f(px1, py0, tx1, ty1);
	backend_vertex2f_uv2f(px1, py1, tx1, ty0);
	backend_vertex2f_uv2f(px0, py1, tx0, ty0);
	backend_end();
}

static void gfx_draw_fill_rect(float x, float y, float w, float h, color_t color) {
	backend_disable_texture();
	backend_color4f(color.r, color.g, color.b, color.a);
	backend_begin_triangle_strip();
	_draw_rect(x, y, w, h);
	backend_end();
	backend_enable_texture();
}

static void gfx_draw_anim_layer(ng_anim_sprite_t *sprite, ng_animation_layer_t *layer, color_t color) {
	if (layer->hidden)
		return;

	int32_t frame_index = layer->force_frame;
	if (frame_index == -1) {
		frame_index = layer->total_time > 0.f
						  ? (int32_t)(layer->current_time / layer->total_time * layer->frame_count)
						  : 0;
		if (frame_index < 0)
			frame_index = 0;
		else if (frame_index > (int32_t)layer->frame_count - 1)
			frame_index = (int32_t)layer->frame_count - 1;
	}

	if (frame_index >= 0 && frame_index < (int32_t)layer->frame_count) {
		ng_animation_frame_t *frame = &layer->frames[frame_index];
		if (frame->image) {
			backend_push_matrix();
			backend_translate(frame->offset.x, frame->offset.y, 0.f);
			gfx_draw_sprite(frame->image, color);
			backend_pop_matrix();
		}

		if (frame_index != layer->last_frame && frame->trigger.size && layer->force_frame == -1)
			sprite->trigger = frame->trigger;
	}

	layer->last_frame = frame_index;
}

static void gfx_draw_anim_sprite(ng_anim_sprite_t *sprite, color_t color) {
	ng_animation_t *cur = sprite->current_animation;
	if (!cur)
		return;

	backend_translate(cur->offset.x, cur->offset.y, 0.f);
	for (uint32_t i = 0; i < cur->layer_count; i++)
		gfx_draw_anim_layer(sprite, &cur->layers[i], color);
}

static void gfx_draw_image(ng_game_image_t* img, ng_point_t ro, uint8_t flip_x, color_t parent_color) {
    if(img->hidden || img->deleted) return;

	ng_point_t t = {
		img->offset.x + img->pos.x + /*img->motor_offset.x*/ +ro.x,
		img->pos.y + img->offset.y + /*img->motor_offset.y*/ +ro.y,
	};
	// float sx = /*img->motor_scale **/ img->scale.x;
	// float sy = /*img->motor_scale **/ img->scale.y;
	float sx = img->scale.x ? img->scale.x : 1.f;
	float sy = img->scale.y ? img->scale.y : 1.f;

	// if(img->scissor) {
	//     gfx_scissor((int)img->scissor_rect.p1.x, (int)img->scissor_rect.p1.y,
	//                 (int)img->scissor_rect.p2.x, (int)img->scissor_rect.p2.y);
	//     backend_push_matrix();
	//     backend_translate(t.x, t.y, 0);
	//     backend_scale(sx, sy, 1.f);
	//     if(img->rotation != 0.f) backend_rotate(backend_radians(-img->rotation), 0, 0, 1);
	// } else
	{
		backend_push_matrix();
		backend_translate(t.x, t.y, 0);
		if (img->rotation != 0.f)
			backend_rotate(backend_radians(-img->rotation), 0, 0, 1);
		backend_scale(sx, sy, 1.f);
		ng_point_t align_offset = img_align_offset(img);
		if (align_offset.x != 0.f || align_offset.y != 0.f)
			backend_translate(align_offset.x, align_offset.y, 0);
	}

	color_t color = color_mix(parent_color, img->color);
	if (img->type == IMG_TEXT) {
		font_render_text(img->text, color);
	} else if (img->type == IMG_SHAPE) {
		backend_color4f(color.r, color.g, color.b, color.a);
		backend_disable_texture();
		backend_begin_triangle_strip();
		_draw_rect_radius(img->shape.rect.x1, img->shape.rect.y1, rect_width(img->shape.rect), rect_height(img->shape.rect), img->shape.radius);
		backend_end();
		backend_enable_texture();
	} else if (img->type == IMG_LINE) {
		const float line_width = NG_MAX(img->line.width, 1.f);
		ng_point_t p1 = img->line.p1;
		ng_point_t p2 = img->line.p2;
		ng_point_t d = (ng_point_t){p2.x - p1.x, p2.y - p1.y}; // distance
		float len = sqrt(d.x * d.x + d.y * d.y);
		if (len <= 0.0f) {
			len = 1.0f;
		}
		ng_point_t n = (ng_point_t){-d.y / len * (line_width * 0.5f), d.x / len * (line_width * 0.5f)}; // normal vector
		backend_color4f(color.r, color.g, color.b, color.a);
		backend_disable_texture();
		backend_begin_quads();
		backend_vertex2f(p1.x + n.x, p1.y + n.y);
		backend_vertex2f(p2.x + n.x, p2.y + n.y);
		backend_vertex2f(p2.x - n.x, p2.y - n.y);
		backend_vertex2f(p1.x - n.x, p1.y - n.y);
		backend_end();
	} else if (img->type == IMG_IMAGE) {
		if (img->image) {
			gfx_draw_sprite(img->image, color);
		}
	} else if (img->type == IMG_ANIM_SPRITE) {
		gfx_draw_anim_sprite(&img->anim_sprite, color);
	} else if (img->type == IMG_SPINE) {
		ng_spine_t *skeleton = &img->spine;
		spSkeleton *sp_skeleton = skeleton->sp_skel;
		sp_skeleton->color.r = color.r;
		sp_skeleton->color.g = color.g;
		sp_skeleton->color.b = color.b;
		sp_skeleton->color.a = color.a;
		// Scale down the spine skeleton to match the 1.5x reduction applied to spritesheet images
		backend_scale(1.f / 1.5f, 1.f / 1.5f, 1.f);
		if (img->spine.world_dirty) {
			spSkeleton_updateWorldTransform(img->spine.sp_skel);
			img->spine.world_dirty = 0;
		}
		spine_draw_layer(&img->spine);
	} else {
		NG_ASSERT(0 && "Invalid image type");
	}

	uint32_t child_order = 0;
	for (ng_game_image_t *next_child = img->first_child; next_child; next_child = next_child->next_sibling) {
		// same rule as before: only the first child of each child_order is drawn
		if (next_child->child_order <= child_order)
			continue;
		child_order = next_child->child_order;
		gfx_draw_image(next_child, (ng_point_t){0, 0}, flip_x, parent_color);
	}

	backend_pop_matrix();

	// if(img->scissor) {
	//     ng_point_t scr = screen_size(LAYOUT_POINTS);
	//     gfx_scissor(0, 0, (int)scr.x, (int)scr.y);
	// }
}

// ---------------------------------------------------------------------------
// Image geometry and texture loading (moved from button.h and room.h)
// ---------------------------------------------------------------------------

static ng_point_t img_pos(ng_game_image_t *img) {
	ng_point_t pos = (ng_point_t){0, 0};
	while (img) {
		pos = ng_add(pos, img->pos);
		img = img->parent;
	}
	return pos;
}

static void img_bounds_only(ng_game_image_t *img, float bounds[4]) {
	if (!img || img->type == IMG_SPINE) {
		// TODO: implement bounds for spine images
		bounds[0] = 0.0f;
		bounds[1] = 0.0f;
		bounds[2] = 0.0f;
		bounds[3] = 0.0f;
	} else if (img->type == IMG_TEXT) {
		ng_text_t *t = img->text;
		float w = t->bounds_w, h = t->bounds_h;
		bool left = (t->flags & 0x10000000) != 0;
		bounds[0] = left ? 0.0f : -w * 0.5f;
		bounds[2] = left ? w : w * 0.5f;
		if (t->flags & 0x02000000) {
			bounds[1] = -h * 0.5f;
			bounds[3] = h * 0.5f;
		} else {
			bounds[3] = t->ascender;
			bounds[1] = bounds[3] - h;
		}
	} else if (img->type == IMG_LINE) {
		bounds[0] = img->line.p1.x;
		bounds[1] = img->line.p1.y;
		bounds[2] = img->line.p2.x;
		bounds[3] = img->line.p2.y;
	} else if (img->type == IMG_SHAPE) {
		bounds[0] = img->shape.rect.x1;
		bounds[1] = img->shape.rect.y1;
		bounds[2] = img->shape.rect.x2;
		bounds[3] = img->shape.rect.y2;
	} else if (img->type == IMG_IMAGE) {
		if (img->image && img->image->ss_img) {
			ng_spritesheet_image_t *ss_img = img->image->ss_img;
			bounds[0] = ss_img->spriteSourceSize.x1 - ss_img->sourceSize.x * 0.5f;
			bounds[1] = ss_img->spriteSourceSize.y1 - ss_img->sourceSize.y * 0.5f;
			bounds[2] = bounds[0] + rect_width(ss_img->spriteSourceSize);
			bounds[3] = bounds[1] + rect_height(ss_img->spriteSourceSize);
		} else {
			bounds[0] = 0.0f;
			bounds[1] = 0.0f;
			bounds[2] = 0.0f;
			bounds[3] = 0.0f;
		}
	} else if (img->type == IMG_ANIM_SPRITE) {
		bounds[0] = bounds[1] = bounds[2] = bounds[3] = 0.0f;
		ng_animation_t *anim = img->anim_sprite.current_animation;
		if (anim) {
			int has_bounds = 0;
			for (int i = 0; i < anim->layer_count; i++) {
				ng_animation_layer_t *layer = &anim->layers[i];
				if (layer->hidden || layer->frame_count == 0)
					continue;
				int32_t fi = layer->force_frame;
				if (fi == -1) {
					fi = layer->total_time > 0.f
							 ? (int32_t)(layer->current_time / layer->total_time * layer->frame_count)
							 : 0;
					if (fi < 0)
						fi = 0;
					else if (fi > (int32_t)layer->frame_count - 1)
						fi = (int32_t)layer->frame_count - 1;
				}
				ng_animation_frame_t *frame = &layer->frames[fi];
				if (!frame->image || !frame->image->ss_img)
					continue;
				ng_spritesheet_image_t *ss_img = frame->image->ss_img;
				float x1 = ss_img->spriteSourceSize.x1 - ss_img->sourceSize.x * 0.5f + frame->offset.x + anim->offset.x;
				float y1 = ss_img->spriteSourceSize.y1 - ss_img->sourceSize.y * 0.5f + frame->offset.y + anim->offset.y;
				float x2 = x1 + rect_width(ss_img->spriteSourceSize);
				float y2 = y1 + rect_height(ss_img->spriteSourceSize);
				if (!has_bounds) {
					bounds[0] = x1;
					bounds[1] = y1;
					bounds[2] = x2;
					bounds[3] = y2;
					has_bounds = 1;
				} else {
					if (x1 < bounds[0])
						bounds[0] = x1;
					if (y1 < bounds[1])
						bounds[1] = y1;
					if (x2 > bounds[2])
						bounds[2] = x2;
					if (y2 > bounds[3])
						bounds[3] = y2;
				}
			}
		}
	} else {
		NG_ASSERT(0 && "Invalid image type");
	}
}

static ng_point_t img_align_offset(ng_game_image_t *img) {
	ng_point_t offset = {0, 0};
	if (!img || (!img->align_h && !img->align_v))
		return offset;
	float bounds[4];
	img_bounds_only(img, bounds);
	if (img->align_h == 1)
		offset.x = -bounds[0];
	else if (img->align_h == 2)
		offset.x = -bounds[2];
	if (img->align_v == 1)
		offset.y = -bounds[1];
	else if (img->align_v == 2)
		offset.y = -bounds[3];
	return offset;
}

static void image_align(ng_game_image_t *img, int32_t align) {
	if (img->type == IMG_TEXT && img->text) {
		font_align_text(img->text, (uint32_t)align);
		return;
	}
	if (align < 0) { // ALIGN_TOP
		img->align_v = 1;
	}
	if (align & ALIGN_RIGHT) {
		img->align_h = 2;
	}
	if (align & ALIGN_CENTER) {
		img->align_h = 0;
		img->align_v = 0;
	}
}

static void img_bounds(ng_game_image_t *img, float r[4]) {
	img_bounds_only(img, r);
	if (!img)
		return;
	float minx = r[0], miny = r[1], maxx = r[2], maxy = r[3];
	for (ng_game_image_t *c = img->first_child; c; c = c->next_sibling) {
		if (c->deleted || c->untouchable || c->hidden)
			continue;
		float cr[4];
		img_bounds(c, cr);
		maxx = fmaxf(maxx, c->pos.x + cr[2]);
		maxy = fmaxf(maxy, c->pos.y + cr[3]);
		minx = fminf(minx, c->pos.x + cr[0]);
		miny = fminf(miny, c->pos.y + cr[1]);
	}
	ng_point_t align_offset = img_align_offset(img);
	minx += align_offset.x;
	maxx += align_offset.x;
	miny += align_offset.y;
	maxy += align_offset.y;
	r[0] = minx * (img->scale.x == 0.f ? 1.f : img->scale.x);
	r[1] = miny * (img->scale.y == 0.f ? 1.f : img->scale.y);
	r[2] = maxx * (img->scale.x == 0.f ? 1.f : img->scale.x);
	r[3] = maxy * (img->scale.y == 0.f ? 1.f : img->scale.y);
}

static void img_absolute_bounds(ng_game_image_t *img, float *bounds) {
	if (!img) {
		bounds[0] = 0.0f;
		bounds[1] = 0.0f;
		bounds[2] = 0.0f;
		bounds[3] = 0.0f;
		return;
	}
	img_bounds(img, bounds);
	ng_point_t pos = img_pos(img);
	bounds[0] += pos.x;
	bounds[1] += pos.y;
	bounds[2] += pos.x;
	bounds[3] += pos.y;
}

static ng_point_t img_size(ng_game_image_t *img) {
	float bounds[4];
	img_bounds(img, bounds);
	return (ng_point_t){fabs(bounds[2] - bounds[0]), fabs(bounds[3] - bounds[1])};
}

static backend_texture_t gfx_load_ktx_data(ng_pack_data_t data, ng_string_t label) {
	const uint8_t ktx1Identifier[12] = {
		0xAB, 0x4B, 0x54, 0x58, 0x20, 0x31,
		0x31, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};
	int size = 0;
	char *ptr = (char *)(data.data);
	char *decoded_ptr = NULL; /* only the zlib decoder allocates; pack data lives in an arena */
	if (!ptr) {
		fprintf(stderr, "Missing KTX image data: %.*s\n", (int)label.size, label.data);
		exit(1);
	}
	if (data.size < sizeof(ktx1Identifier) || memcmp(ktx1Identifier, ptr, sizeof(ktx1Identifier))) {
		if (data.size < 2) {
			fprintf(stderr, "Invalid KTX image data: %.*s\n", (int)label.size, label.data);
			exit(1);
		}
		ptr = stbi_zlib_decode_noheader_malloc(ptr + 2, (int)(data.size - 2), &size);
		decoded_ptr = ptr;
		if (!ptr) {
			fprintf(stderr, "Failed to decompress KTX image: %.*s\n", (int)label.size, label.data);
			exit(1);
		}
	} else {
		size = (int)data.size;
	}
	if (size < (int)sizeof(ktx_texture_header_t)) {
		free(decoded_ptr);
		fprintf(stderr, "Truncated KTX image: %.*s\n", (int)label.size, label.data);
		exit(1);
	}
	uint8_t *end = (uint8_t *)ptr + size;
	ktx_texture_header_t *header = (ktx_texture_header_t *)ptr;
	ptr = (char *)ptr + sizeof(ktx_texture_header_t);
	bool isKTX1 = memcmp(ktx1Identifier, header->identifier, sizeof(ktx1Identifier)) == 0;
	if (isKTX1) {
		NG_ASSERT(header->glInternalFormat == 0x8E8C);
		size_t kvBytesRead = 0;
		while (kvBytesRead < header->bytesOfKeyValueData) {
			if ((uint8_t *)ptr + 4 > end) {
				break;
			}
			uint32_t kvCount = *(uint32_t *)ptr;
			ptr += 4;
			if ((uint8_t *)ptr + kvCount > end) {
				break;
			}
			ptr += kvCount;
			kvBytesRead += 4 + kvCount;
			// Align to 4 bytes boundary.
			uint32_t pad = (uint32_t)((4 - (kvCount & 3)) & 3);
			if ((uint8_t *)ptr + pad > end) {
				break;
			}
			ptr += pad;
			kvBytesRead += pad;
		}

		backend_mip_t mips[BACKEND_MAX_MIP_LEVELS] = {0};
		if (!header->numberOfMipmapLevels || header->numberOfMipmapLevels > BACKEND_MAX_MIP_LEVELS) {
			fprintf(stderr, "Invalid mip count for KTX image: %.*s\n", (int)label.size, label.data);
			exit(1);
		}
		for (uint32_t mip_index = 0; mip_index < header->numberOfMipmapLevels; mip_index++) {
			// The first four bytes of each mipmap level holds the size of the level
			// image data.
			if ((uint8_t *)ptr + 4 > end) {
				free(decoded_ptr);
				fprintf(stderr, "Truncated KTX mip data: %.*s\n", (int)label.size, label.data);
				exit(1);
			}
			uint32_t levelSizeInBytes = *(uint32_t *)ptr;
			ptr += 4;
			// But this size must also align to a four byte boundary.
			uint32_t alignedSizeInBytes = (levelSizeInBytes + 3u) & ~3u;
			if ((uint8_t *)ptr + alignedSizeInBytes > end) {
				free(decoded_ptr);
				fprintf(stderr, "Truncated KTX mip data: %.*s\n", (int)label.size, label.data);
				exit(1);
			}

			mips[mip_index] = (backend_mip_t){.data = ptr, .size = (size_t)(levelSizeInBytes)};
			ptr += alignedSizeInBytes;
		}

		char c_label[256];
		snprintf(c_label, sizeof(c_label), "%.*s", (int)label.size, label.data);
		backend_texture_t texture = backend_texture_create((int)header->pixelWidth, (int)header->pixelHeight,
														   (int)header->numberOfMipmapLevels,
														   BACKEND_PIXELFORMAT_BC7, mips, c_label);
		if (decoded_ptr)
			free(decoded_ptr);
		return texture;
	}
	free(decoded_ptr);
	fprintf(stderr, "Invalid KTX image: %.*s\n", (int)label.size, label.data);
	exit(1);
}

static backend_texture_t gfx_load_png_data(ng_pack_data_t data, ng_string_t label) {
	int x, y, comp;
	uint8_t *pixels = stbi_load_from_memory(data.data, data.size, &x, &y, &comp, 4);
	if (!pixels) {
		fprintf(stderr, "Failed to decode PNG image: %.*s: %s\n", (int)label.size, label.data, stbi_failure_reason());
		exit(1);
	}
	backend_mip_t mip = {.data = pixels, .size = 4 * x * y};
	char c_label[256];
	snprintf(c_label, sizeof(c_label), "%.*s", (int)label.size, label.data);
	backend_texture_t texture = backend_texture_create(x, y, 1, BACKEND_PIXELFORMAT_RGBA8, &mip, c_label);
	free(pixels);
	return texture;
}

// The map keeps its key by reference: cached images own a copy, freed when the entry is evicted.
static void gfx_image_cache_put(ng_string_t name, ng_image_entry_value_t value) {
	value.access_time = state->game.game_time;
	value.generation = state->cache.generation;
	ng_image_entry_t *existing = ng_shgetp_null(state->cache.images, name);
	if (existing) {
		backend_texture_destroy(existing->value.texture);
		state->cache.texture_gen++;
		existing->value = value;
		return;
	}
	uint8_t *copy = (uint8_t *)malloc(name.size + 1);
	memcpy(copy, name.data, name.size);
	copy[name.size] = 0;
	name.data = copy;
	ng_shput(state->cache.images, name, value);
}

static void gfx_cache_expire(int32_t keep_generations, float keep_seconds) {
	uint32_t current_gen = state->cache.generation;
	for (uint32_t i = 0; i < ng_shlenu(state->cache.images);) {
		ng_image_entry_t *entry = &state->cache.images[i];
		ng_string_t name = entry->key;
		float age = state->game.game_time - entry->value.access_time;
		uint8_t keep_by_generation = keep_generations > 0 &&
			(uint32_t)(current_gen - entry->value.generation) < (uint32_t)keep_generations;
		uint8_t keep_by_time = keep_seconds > 0.0f && age <= keep_seconds;
		if (keep_by_generation || keep_by_time) {
			i++;
			continue;
		}
		backend_texture_destroy(entry->value.texture);
		state->cache.texture_gen++;
		ng_shdel(state->cache.images, name);
		free(name.data);
	}
}

static backend_texture_t gfx_load_png(ng_string_t name) {
	ng_image_entry_t *entry = ng_shgetp_null(state->cache.images, name);
	backend_texture_t texture;
	if (!entry) {
		uint64_t temp_arena_pos = arena_pos(state->temp_arena);
		ng_pack_data_t data = ng_packs_read(state->temp_arena, name);
		texture = gfx_load_png_data(data, name);
		arena_restore(state->temp_arena, temp_arena_pos);
		uint64_t bytes = (uint64_t)backend_texture_width(texture) * backend_texture_height(texture) * 4; // RGBA8
		ng_image_entry_value_t value = (ng_image_entry_value_t){texture, state->game.game_time, bytes, state->cache.generation};
		gfx_image_cache_put(name, value);
	} else {
		texture = entry->value.texture;
		entry->value.access_time = state->game.game_time;
		entry->value.generation = state->cache.generation;
	}
	return texture;
}

static backend_texture_t gfx_load_ktx(ng_string_t name) {
	ng_image_entry_t *entry = ng_shgetp_null(state->cache.images, name);
	backend_texture_t texture;
	if (!entry) {
		uint64_t temp_arena_pos = arena_pos(state->temp_arena);
		ng_pack_data_t data = ng_packs_read(state->temp_arena, name);

		texture = gfx_load_ktx_data(data, name);
		arena_restore(state->temp_arena, temp_arena_pos);
		uint64_t bytes = (uint64_t)backend_texture_width(texture) * backend_texture_height(texture); // BC7: one byte per pixel
		ng_image_entry_value_t value = (ng_image_entry_value_t){texture, state->game.game_time, bytes, state->cache.generation};
		gfx_image_cache_put(name, value);
	} else {
		texture = entry->value.texture;
		entry->value.access_time = state->game.game_time;
		entry->value.generation = state->cache.generation;
	}
	return texture;
}

static backend_texture_t gfx_load_texture_cached(ng_string_t name, ng_image_type_t type, gfx_texture_cache_t *cache) {
	if (cache->gen == state->cache.texture_gen && cache->frame == state->cache.touch_frame &&
		backend_texture_valid(cache->texture)) {
		ng_image_entry_t *entry = ng_shgetp_null(state->cache.images, name);
		if (entry) {
			entry->value.access_time = state->game.game_time;
			entry->value.generation = state->cache.generation;
		}
		return cache->texture;
	}
	backend_texture_t texture = type == NG_IMAGE_TYPE_KTX ? gfx_load_ktx(name) : gfx_load_png(name);
	*cache = (gfx_texture_cache_t){texture, state->cache.texture_gen, state->cache.touch_frame};
	return texture;
}

static backend_texture_t gfx_load_image(ng_image_t *sprite) {
	return gfx_load_texture_cached(sprite->image_name, sprite->type, &sprite->cached_texture);
}

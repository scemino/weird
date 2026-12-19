#define SCREEN_WIDTH (1280.f)
#define SCREEN_HEIGHT (960.f)

static void _img_bounds(ng_game_image *img, float *bounds);
static backend_texture_t ng_load_image(ng_image *sprite);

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

static void draw_circle(circle_t circle) {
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

static void gfx_draw_sprite(ng_image *sprite, color_t color) {
	if (!sprite || !sprite->image_name.size)
		return;
	backend_enable_texture();
	backend_texture_t texture = ng_load_image(sprite);
	backend_texture_bind(texture);
	int width = backend_texture_width(texture);
	int height = backend_texture_height(texture);
	ng_spritesheet_image *ss_img = sprite->ss_img;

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

static void gfx_draw_anim_layer(ng_anim_sprite *sprite, ng_animation_layer_t *layer, color_t color) {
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

static void gfx_draw_anim_sprite(ng_anim_sprite *sprite, color_t color) {
	ng_animation_t *cur = sprite->current_animation;
	if (!cur)
		return;

	backend_translate(cur->offset.x, cur->offset.y, 0.f);
	for (uint32_t i = 0; i < cur->layer_count; i++)
		gfx_draw_anim_layer(sprite, &cur->layers[i], color);
}

static void gfx_draw_image(ng_game_image* img, ng_point_t ro, uint8_t flip_x, color_t parent_color) {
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
	for (uint32_t child_index = 0; child_index < state->gfx.images.count; child_index++) {
		ng_game_image *next_child = 0;
		for (uint32_t i = 0; i < state->gfx.images.count; i++) {
			ng_game_image *img_child = state->gfx.images.data[i];
			if (img_child->parent == img && img_child->child_order > child_order &&
				(!next_child || img_child->child_order < next_child->child_order)) {
				next_child = img_child;
			}
		}
		if (!next_child)
			break;
		child_order = next_child->child_order;
		gfx_draw_image(next_child, (ng_point_t){0, 0}, flip_x, parent_color);
	}

	backend_pop_matrix();

	// if(img->scissor) {
	//     ng_point_t scr = screen_size(LAYOUT_POINTS);
	//     gfx_scissor(0, 0, (int)scr.x, (int)scr.y);
	// }
}

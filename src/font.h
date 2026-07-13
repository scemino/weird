static void gfx_draw_sprite(ng_image* sprite, color_t color);
static ng_image* room_image_from_id(arena_t *arena, ng_string_t id);

// round to next power of 2 (see bit-twiddling-hacks)
static int round_pow2(float v) {
	uint32_t vi = ((uint32_t) v) - 1;
	for (uint32_t i = 0; i < 5; i++) {
		vi |= (vi >> (1<<i));
	}
	return (int) (vi + 1);
}

static void font_init(float dpi_scale) {
	state.font.dpi_scale = dpi_scale;
	// make sure the fontstash atlas width/height is pow-2
	const int atlas_dim = round_pow2(512.0f * dpi_scale);
	FONScontext* fons_context = sfons_create(&(sfons_desc_t){
		.width = atlas_dim,
		.height = atlas_dim,
		.mode = SFONS_ZERO_BOTTOMLEFT,
	});
	state.font.fons = fons_context;
}

static ng_font* font_create(arena_t* arena, const char* name, float size) {
	NG_ASSERT(strlen(name)<64);
	ng_pack_data font_data = ng_packs_read(name);
	// int font_normal = fonsAddFontSdfMem(font_state.fons, name, (void*)font_data.data, (int)font_data.size, 0, (FONSsdfSettings){1, 180, 5.0f, 36.0f});
	int font_normal = fonsAddFontMem(state.font.fons, name, (void*)font_data.data, (int)font_data.size, 0);
	NG_ASSERT(state.fonts.count < MAX_FONTS);
	ng_font* font = &state.fonts.data[state.fonts.count++];
	font->font = font_normal;
	font->size = size;
	font->name = name;
	return font;
}

static void font_add_image(arena_t* arena, ng_font* font, ng_string_t code, ng_string_t img_name, ng_point_t offset, int advance) {
  uint32_t codepoint = 0;
  uint32_t utf8state = 0;
  for(uint8_t i=0; i<code.size; i++) {
	fons__decutf8(&utf8state, &codepoint, code.data[i]);
  }
  
  ng_image *img = room_image_from_id(arena, img_name);
  ng_font_image_t entry = (ng_font_image_t){img, offset, advance};
  stbds_hmput(font->images, codepoint, entry);
}

static void font_clear_state() {
	fonsClearState(state.font.fons);
}

static void font_flush() {
	sfons_flush(state.font.fons);
}

static int _font_to_align(uint32_t flags) {
	int align = 0;
	switch(flags & 0x70000000) {
		case ALIGN_LEFT:
			align |= FONS_ALIGN_LEFT;
			break;
		case ALIGN_CENTER:
			align |= FONS_ALIGN_CENTER;
			break;
		case ALIGN_RIGHT:
			align |= FONS_ALIGN_RIGHT;
			break;
		default:
			align |= FONS_ALIGN_CENTER;
			break;
	}
	switch(flags & 0x0F000000) {
		case ALIGN_TOP:
			align |= FONS_ALIGN_TOP;
			break;
		case ALIGN_VCENTER:
			align |= FONS_ALIGN_MIDDLE;
			break;
		case ALIGN_BOTTOM:
			align |= FONS_ALIGN_BOTTOM;
			break;
		default:
			align |= FONS_ALIGN_MIDDLE;
			break;
	}
	return align;
}

static void font_text_size(ng_font* font, ng_string_t text, uint32_t flags, float* bounds) {
	if(text.size == 0 || font->font == FONS_INVALID) {
		bounds[0] = 0.0f;
		bounds[1] = 0.0f;
		bounds[2] = 0.0f;
		bounds[3] = 0.0f;
		return;
	}
	FONScontext* fs = state.font.fons;
	int align = _font_to_align(flags);
	const float dpis = state.font.dpi_scale;
	fonsPushState(fs);
	fonsSetAlign(fs, align);
	fonsSetFont(fs, font->font);
	fonsSetSize(fs, font->size*dpis);
	fonsTextBounds(fs, 0, 0, (char*)text.data, (char*)text.data + text.size, bounds);
	fonsPopState(fs);
}

static void font_render(ng_font* font, ng_string_t text, color_t color, uint32_t flags) {
	int max_width = flags & 0xFFFFFF;
	// TODO: use max_width
	
	if (font->font != FONS_INVALID && text.size) {
		int align = _font_to_align(flags);
		const float dpis = state.font.dpi_scale;
		FONScontext* fs = state.font.fons;
		fonsSetAlign(fs, align);
		fonsSetFont(fs, font->font);
		fonsSetSize(fs, font->size*dpis);
		fonsSetColor(fs, sfons_rgba(color.r*255, color.g*255, color.b*255, color.a*255));
		fonsDrawText(fs, 0, 0, (char*)text.data, (char*)text.data + text.size);
	}
}

static void font_render_text(ng_render_text_t* render_text, color_t color) {
	if(render_text && render_text->char_count) {
        sgl_translate(0, render_text->bounds_h, 0);
        sgl_enable_texture();
        _sfons_t* sfons = (_sfons_t*) state.font.fons->params.userPtr;
        sgl_texture(sfons->tex_view, sfons->smp);
        sgl_push_pipeline();
        sgl_load_pipeline(sfons->pip);
        sgl_begin_triangles();
        for(int i = 0; i < render_text->char_count*6; i++) {
			color_t c = color_mix(color, to_color(render_text->colors[i/6]));
            sgl_v2f_t2f_c4f(
                render_text->verts[2*i+0],
                render_text->verts[2*i+1],
                render_text->tcoords[2*i+0],
                render_text->tcoords[2*i+1],
                c.r, c.g, c.b, c.a);
        }
        sgl_end();
        sgl_pop_pipeline();
        sgl_disable_texture();
    }
}

static ng_render_text_t* font_text(arena_t* arena, ng_font* font, ng_string_t str, float max_width) {
	static float verts_buf[FONS_VERTEX_COUNT*2];
	static float tcoords_buf[FONS_VERTEX_COUNT*2];
	static uint32_t colors_buf[FONS_VERTEX_COUNT];

	// split text into runs based on color and max witdth
	FONScontext* fs = state.font.fons;
	FONSstate* fons_state = fons__getState(fs);
	fonsSetFont(fs, font->font);
	fons_state->size = font->size * state.font.dpi_scale;
	FONSglyph* glyph = 0;
	FONSquad q;
	FONSfont* fons_font = fs->fonts[font->font];
	
	uint32_t colors[10];
	int num_col = 0;
	colors[num_col] = 0xFFFFFFFF; // default color
	uint8_t mode = 0; // 0: normal, 1: escaped
	float bounds_w = 0;
	unsigned int codepoint;
	unsigned int utf8state = 0;
	int prev_glyph_index = -1;
	short isize = (short)(fons_state->size*10.0f);
	float lineh = fons_font->lineh*isize/10.0f;
	short iblur = (short)fons_state->blur;
	float scale = fons__tt_getPixelHeightScale(fons_font, (float)isize/10.0f);

	float* v = verts_buf;
	float* t = tcoords_buf;
	uint32_t* c = colors_buf;
	int char_count = 0;
	float x = 0;
	float y = -lineh;
	uint32_t last_word_count = 0;
	uint32_t last_word_index = 0;
	uint32_t last_word_index_saved = 0;
	uint32_t last_num_col = 0;
	float last_x = 0;
	float last_word_width = 0;

	for (uint32_t i = 0; i < str.size; i++) {
		if(str.data[i]=='#') {
			// enter escaped mode
			mode = 1;
			continue;
		} else if(mode == 1 && str.data[i]=='{') {
			// exit escaped mode: parse color
			mode = 0;
			if((i+1) < str.size && str.data[i+1] == '}') {
				NG_ASSERT(num_col > 0);
				num_col--;
				i++;
			} else if((i + 7) < str.size) {
				NG_ASSERT(num_col < 9);
				num_col++;
				char* end = (char*)&str.data[i+7];
				colors[num_col] = (uint32_t)strtoul((char*)&str.data[i+1], &end, 16);
				i += 7;
				continue;
			}
			mode = 0;
		} else if(mode == 0) {
			// normal mode: get codepoint
			while (fons__decutf8(&utf8state, &codepoint, str.data[i])) {
				i++;
			}
			glyph = fons__getGlyph(fs, fons_font, codepoint, isize, iblur);
			if (glyph != NULL) {
				float y_saved = y;
				fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &x, &y, &q);
				
				if(max_width > 0 && x > max_width && last_word_index_saved != last_word_index) {
					// wrap to next line
					x = 0;
					y = y_saved - lineh;
					prev_glyph_index = -1;
					// reset to last word break
					char_count = last_word_count;
					num_col = last_num_col;
					i = last_word_index;
					last_word_index_saved = last_word_index;
					last_word_width = 0;
					continue;
				}

				if(codepoint == ' ' || codepoint == '\t' || codepoint == '\n') {
					last_num_col = num_col;
					last_word_count = char_count;
					last_word_index = i;
					bounds_w = MAX(bounds_w, x);
					last_word_width = 0;
					if(codepoint == '\n') {
						x = 0;
						y -= lineh;
						prev_glyph_index = -1;
						continue;
					}
				} else {
					last_word_width = x;
				}

				// add vertices for the glyph quad
				uint32_t color = colors[num_col];
				uint32_t j = char_count*12;
				v[j+0] = q.x0;
				v[j+1] = q.y0;
				v[j+2] = q.x1;
				v[j+3] = q.y0;
				v[j+4] = q.x1;
				v[j+5] = q.y1;
				v[j+6] = q.x0;
				v[j+7] = q.y0;
				v[j+8] = q.x1;
				v[j+9] = q.y1;
				v[j+10] = q.x0;
				v[j+11] = q.y1;

				t[j+0] = q.s0;
				t[j+1] = q.t0;
				t[j+2] = q.s1;
				t[j+3] = q.t0;
				t[j+4] = q.s1;
				t[j+5] = q.t1;
				t[j+6] = q.s0;
				t[j+7] = q.t0;
				t[j+8] = q.s1;
				t[j+9] = q.t1;
				t[j+10] = q.s0;
				t[j+11] = q.t1;

				c[char_count] = color | 0xFF000000;

				char_count++;
			}
			prev_glyph_index = glyph != NULL ? glyph->index : -1;
		}
	}
	bounds_w = MAX(bounds_w, x);

	_sfons_t* sfons = (_sfons_t*) state.font.fons->params.userPtr;
	sfons->img_dirty = true;

	ng_render_text_t* result = ARENA_ALLOC(arena, ng_render_text_t);
	result->arena = arena;
	result->font = font;
	result->char_count = char_count;
	result->bounds_w = bounds_w;
	result->bounds_h = - y;
	result->verts = ARENA_ALLOC_ARRAY(arena, float, char_count*6*2);
	result->tcoords = ARENA_ALLOC_ARRAY(arena, float, char_count*6*2);
	result->colors = ARENA_ALLOC_ARRAY(arena, uint32_t, char_count*6);
	memcpy(result->verts, verts_buf, char_count*6*2*sizeof(float));
	memcpy(result->tcoords, tcoords_buf, char_count*6*2*sizeof(float));
	memcpy(result->colors, colors_buf, char_count*6*sizeof(uint32_t));
	return result;
}
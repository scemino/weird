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

static void font_render_text(ng_text_t* render_text, color_t color) {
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
		for(int i = 0; i < render_text->icon_count; i++) {
			ng_text_icon_t*	icon = &render_text->icons[i];
			sgl_push_matrix();
			sgl_translate(icon->pos.x, icon->image->ss_img->frame.size.y + icon->pos.y, 0);
			sgl_scale(1, -1, 1);
			ng_image* img = icon->image;
			gfx_draw_sprite(img, to_color(icon->color));
			sgl_pop_matrix();
		}
        sgl_disable_texture();
    }
}

static ng_text_t* font_text(arena_t* arena, ng_font* font, ng_string_t str, uint32_t flags) {
	uint32_t max_width = flags & 0x000FFFFF;
	int align = _font_to_align(flags);

	static float verts_buf[FONS_VERTEX_COUNT*2];
	static float tcoords_buf[FONS_VERTEX_COUNT*2];
	static uint32_t colors_buf[FONS_VERTEX_COUNT];
	static ng_text_icon_t icons_buf[128];
	uint32_t icon_count = 0;

	typedef struct {
		ng_string_t text;
		uint32_t color;
		float width;
	} word_t;
	word_t words[256];
	uint16_t word_count = 0;

	FONScontext* fs = state.font.fons;
	FONSstate* fons_state = fons__getState(fs);
	fonsSetAlign(fs, align);
	fonsSetFont(fs, font->font);
	fonsSetSize(fs, font->size * state.font.dpi_scale);
	FONSglyph* glyph = 0;
	FONSquad q;
	FONSfont* fons_font = fs->fonts[font->font];
	
	uint32_t colors[10];
	int num_col = 0;
	colors[num_col] = 0xFFFFFFFF; // default color
	uint8_t escaped = 0; // 0: normal, 1: escaped
	unsigned int codepoint;
	unsigned int utf8state = 0;
	int prev_glyph_index = -1;
	short isize = (short)(fons_state->size*10.0f);
	float lineh = fons_font->lineh*isize/10.0f;
	short iblur = (short)fons_state->blur;
	float scale = fons__tt_getPixelHeightScale(fons_font, (float)isize/10.0f);

	float x = 0;
	float y = 0;
	uint32_t last_word_index = 0;
	uint32_t last_num_col = 0;
	uint32_t char_count = 0;

	// parse the text and split into words, while also handling color codes
	for (uint32_t i = 0; i < str.size; i++) {
		if(str.data[i]=='#') {
			// enter escaped mode
			escaped = 1;
			continue;
		} else if(escaped == 1 && str.data[i]=='{') {
			// exit escaped mode: parse color
			escaped = 0;
			if((i+1) < str.size && str.data[i+1] == '}') {
				uint32_t word_size = i - last_word_index - 1; // exclude the '#{}'
				if(word_size) {
					words[word_count].text.data = &str.data[last_word_index];
					words[word_count].text.size = word_size;
					words[word_count].color = colors[num_col];
					words[word_count].width = x;
					word_count++;
				}
				x = 0;
				prev_glyph_index = -1;
				last_word_index = i + 2; // start of the next word
				// revert to previous color
				NG_ASSERT(num_col > 0);
				num_col--;
				i++;
			} else if((i + 7) < str.size) {
				// save the current word before changing color
				last_word_index = i + 8; // start of the next word
				
				// parse hex color code
				NG_ASSERT(num_col < 9);
				num_col++;
				char* end = (char*)&str.data[i+7];
				// TODO: create a function to parse hex color from string
				colors[num_col] = (uint32_t)strtoul((char*)&str.data[i+1], &end, 16);
				i += 7;
				continue;
			}
			escaped = 0;
		} else if(escaped == 0) {
			// normal mode: get codepoint
			while (fons__decutf8(&utf8state, &codepoint, str.data[i])) {
				i++;
			}
			// check if the codepoint is an icon
			ng_font_image_entry_t* entry = stbds_hmgetp_null(font->images, codepoint);
			if(entry) {
				// save the current word before adding icon
				x += entry->value.image->ss_img->frame.size.x;
				uint32_t word_size = i - last_word_index;
				if(word_size) {
					words[word_count].text.data = &str.data[last_word_index];
					words[word_count].text.size = word_size;
					words[word_count].color = colors[num_col];
					words[word_count].width = x;
					word_count++;
				}
				x += entry->value.advance;
				last_word_index = i + 1; // start of the next word
				prev_glyph_index = -1;
				continue;
			}
			// get glyph for codepoint
			glyph = fons__getGlyph(fs, fons_font, codepoint, isize, iblur);
			if (glyph != NULL) {
				fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &x, &y, &q);
				
				if(codepoint == ' ' || codepoint == '\t' || codepoint == '\n') {
					// save the current word
					uint32_t word_size = i - last_word_index;
					if(word_size) {
						words[word_count].text.data = &str.data[last_word_index];
						words[word_count].text.size = i - last_word_index;
						words[word_count].color = colors[num_col];
						words[word_count].width = x;
						word_count++;
					}
					x = 0;
					glyph = NULL;
					last_num_col = num_col;
					last_word_index = i + 1; // start of the next word
				}
				char_count++;
			}
			prev_glyph_index = glyph != NULL ? glyph->index : -1;
		}
	}
	
	// save the last word
	words[word_count].text.data = &str.data[last_word_index];
	words[word_count].text.size = str.size - last_word_index;
	words[word_count].color = colors[num_col];
	words[word_count].width = x;
	word_count++;

	// dump the words for debugging
	for (size_t i = 0; i < word_count; i++) {
		ng_string_t word_str = words[i].text;
		char* word_cstr = ARENA_ALLOC_ARRAY(arena, char, word_str.size + 1);
		memcpy(word_cstr, word_str.data, word_str.size);
		word_cstr[word_str.size] = '\0';
		printf("word[%zu]: '%s' color: 0x%08X width: %f\n", i, word_cstr, words[i].color, words[i].width);
	}

	// split the words into lines based on max_width
	typedef struct line_t {
		uint32_t index;
		float width;
	} line_t;
	
	line_t lines[32];
	uint16_t line_count = 0;
	uint16_t last_word_count = 0;
	x = 0;

	for (size_t i = 0; i < word_count; i++) {
		if((max_width > 0) && ((x + words[i].width) > max_width) && (last_word_count != i)) {
			NG_ASSERT(line_count < 32);
			// wrap to next line
			lines[line_count].index = i - 1;
			lines[line_count].width = x;
			last_word_count = i;
			line_count++;
			x = 0;
		}
		x += words[i].width;
	}
	NG_ASSERT(line_count < 32);
	lines[line_count].index = word_count - 1;
	lines[line_count++].width = x;

	// render the words into the vertex buffers
	float bounds_w = 0;
	float* v = verts_buf;
	float* t = tcoords_buf;
	uint32_t* c = colors_buf;
	y = -lineh;
	last_word_index = 0;
	utf8state = 0;
	codepoint = 0;
	char_count = 0;

	for (size_t i = 0; i < line_count; i++) {
		// add a space for the next line
		if(align & FONS_ALIGN_CENTER) {
			x = (max_width - lines[i].width) * 0.5f;
		} else if(align & FONS_ALIGN_RIGHT) {
			x = (max_width - lines[i].width);
		} else {
			x = 0;
		}

		for (size_t j = last_word_index; j <= lines[i].index; j++) {
			word_t* w = &words[j];
			prev_glyph_index = -1;
			for(uint32_t k = 0; k <= w->text.size; k++) {
				if(k >= w->text.size) {
					// end of word, add space
					codepoint = ' ';
				} else {
					while (fons__decutf8(&utf8state, &codepoint, w->text.data[k])) {
						k++;
					}
				}
				glyph = fons__getGlyph(fs, fons_font, codepoint, isize, iblur);
				ng_font_image_entry_t* entry = stbds_hmgetp_null(font->images, codepoint);
				if(entry) {
					// save the current word before adding icon
					uint32_t word_size = i - last_word_index;
					if(word_size) {
						words[word_count].text.data = &str.data[last_word_index];
						words[word_count].text.size = word_size;
						words[word_count].color = colors[num_col];
						words[word_count].width = x;
						word_count++;
					}
					x += entry->value.image->ss_img->frame.size.x;
					last_word_index = i + 1; // start of the next word
					icons_buf[icon_count++] = (ng_text_icon_t){
						.pos = (ng_point_t){x + entry->value.offset.x, y - entry->value.image->ss_img->frame.size.y * 0.5f + entry->value.offset.y},
						.image = entry->value.image,
						.color = colors[num_col]
					};
					x += entry->value.advance;
					prev_glyph_index = -1;
					continue;
				}
				if (glyph != NULL) {
					fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &x, &y, &q);
					prev_glyph_index = glyph->index;
				}
				
				uint32_t k = char_count*12;
				NG_ASSERT(k + 12 <= FONS_VERTEX_COUNT*2);
				v[k+0] = q.x0;
				v[k+1] = q.y0;
				v[k+2] = q.x1;
				v[k+3] = q.y0;
				v[k+4] = q.x1;
				v[k+5] = q.y1;
				v[k+6] = q.x0;
				v[k+7] = q.y0;
				v[k+8] = q.x1;
				v[k+9] = q.y1;
				v[k+10] = q.x0;
				v[k+11] = q.y1;

				t[k+0] = q.s0;
				t[k+1] = q.t0;
				t[k+2] = q.s1;
				t[k+3] = q.t0;
				t[k+4] = q.s1;
				t[k+5] = q.t1;
				t[k+6] = q.s0;
				t[k+7] = q.t0;
				t[k+8] = q.s1;
				t[k+9] = q.t1;
				t[k+10] = q.s0;
				t[k+11] = q.t1;

				c[char_count] = w->color | 0xFF000000;
				char_count++;
			}
		}

		last_word_index = lines[i].index + 1;
		y -= lineh;
		bounds_w = NG_MAX(bounds_w, lines[i].width);
	}

	_sfons_t* sfons = (_sfons_t*) state.font.fons->params.userPtr;
	sfons->img_dirty = true;

	ng_text_t* result = ARENA_ALLOC(arena, ng_text_t);
	result->arena = arena;
	result->text = str;
	result->font = font;
	result->char_count = char_count;
	result->icon_count = icon_count;
	result->bounds_w = bounds_w;
	result->bounds_h = - y;
	result->verts = ARENA_ALLOC_ARRAY(arena, float, char_count*6*2);
	result->tcoords = ARENA_ALLOC_ARRAY(arena, float, char_count*6*2);
	result->colors = ARENA_ALLOC_ARRAY(arena, uint32_t, char_count*6);
	result->icons = ARENA_ALLOC_ARRAY(arena, ng_text_icon_t, icon_count);
	memcpy(result->verts, verts_buf, char_count*6*2*sizeof(float));
	memcpy(result->tcoords, tcoords_buf, char_count*6*2*sizeof(float));
	memcpy(result->colors, colors_buf, char_count*6*sizeof(uint32_t));
	memcpy(result->icons, icons_buf, icon_count*sizeof(ng_text_icon_t));
	return result;
}
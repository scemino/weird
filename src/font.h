static void gfx_draw_sprite(ng_image *sprite, color_t color);
static ng_image *room_image_from_id(arena_t *arena, ng_string_t id);
static void font_update_text(arena_t *arena, ng_text_t *text, ng_string_t str);

// round to next power of 2 (see bit-twiddling-hacks)
static int round_pow2(float v) {
	uint32_t vi = ((uint32_t)v) - 1;
	for (uint32_t i = 0; i < 5; i++) {
		vi |= (vi >> (1 << i));
	}
	return (int)(vi + 1);
}

static void font_on_error(void *user, int error, int val) {
	(void)user;
	(void)val;
	if (error == FONS_ATLAS_FULL) {
		state->font.atlas_full = true;
	}
}

static void font_atlas_reset(void) {
	int w = 0, h = 0;
	fonsGetAtlasSize(state->font.fons, &w, &h);
	fonsResetAtlas(state->font.fons, w, h);
	state->font.atlas_gen++;
}

static void font_init(float dpi_scale) {
	state->font.dpi_scale = dpi_scale;
	// make sure the fontstash atlas width/height is pow-2
	const int atlas_dim = round_pow2(512.0f * dpi_scale);
	FONScontext *fons_context = sfons_create(&(sfons_desc_t){
		.width = atlas_dim,
		.height = atlas_dim,
		.mode = SFONS_ZERO_BOTTOMLEFT,
	});
	fonsSetErrorCallback(fons_context, font_on_error, NULL);
	state->font.fons = fons_context;
}

static ng_font *font_create(ng_string_t name, float size) {
	NG_ASSERT(name.size < 64);
	char name_buf[64];
	strncpy(name_buf, (char *)name.data, name.size);
	name_buf[name.size] = '\0';
	// one FONSfont per TTF (each one owns its own glyph cache in the atlas)
	int font_normal = fonsGetFontByName(state->font.fons, name_buf);
	if (font_normal == FONS_INVALID) {
		ng_pack_data font_data = ng_packs_read(state->arena, name);
		font_normal = fonsAddFontMem(state->font.fons, name_buf, (void *)font_data.data, (int)font_data.size, 0);
	}
	// one ng_font per (font, size)
	for (int i = 0; i < state->fonts.count; i++) {
		ng_font *f = &state->fonts.data[i];
		if (f->font == font_normal && f->size == size) {
			return f;
		}
	}
	NG_ASSERT(state->fonts.count < MAX_FONTS);
	ng_font *font = &state->fonts.data[state->fonts.count++];
	font->font = font_normal;
	font->size = size;
	font->name = name;
	return font;
}

static void font_add_image(arena_t *arena, ng_font *font, ng_string_t code, ng_string_t img_name, ng_point_t offset, int advance) {
	uint32_t codepoint = 0;
	uint32_t utf8state = 0;
	for (uint8_t i = 0; i < code.size; i++) {
		fons__decutf8(&utf8state, &codepoint, code.data[i]);
	}

	ng_image *img = room_image_from_id(arena, img_name);
	ng_font_image_t entry = (ng_font_image_t){img, offset, advance};
	ng_hmput(font->images, codepoint, entry);
}

static void font_clear_state(void) {
	fonsClearState(state->font.fons);
}

static void font_flush(void) {
	sfons_flush(state->font.fons);
}

static int _font_to_align(uint32_t flags) {
	int align = 0;
	switch (flags & 0x70000000) {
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
	switch (flags & 0x0F000000) {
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

static void font_render_text(ng_text_t *render_text, color_t color) {
	if (render_text && render_text->atlas_gen != state->font.atlas_gen) {
		font_update_text(render_text->arena, render_text, render_text->text);
	}
	if (render_text && render_text->char_count) {
		sgl_enable_texture();
		_sfons_t *sfons = (_sfons_t *)state->font.fons->params.userPtr;
		sgl_texture(sfons->tex_view, sfons->smp);
		sgl_push_pipeline();
		sgl_load_pipeline(sfons->pip);
		sgl_begin_triangles();
		for (int i = 0; i < render_text->char_count * 6; i++) {
			color_t c = color_mix(color, to_color(render_text->colors[i / 6]));
			sgl_v2f_t2f_c4f(
				render_text->verts[2 * i + 0],
				render_text->verts[2 * i + 1],
				render_text->tcoords[2 * i + 0],
				render_text->tcoords[2 * i + 1],
				c.r, c.g, c.b, c.a);
		}
		sgl_end();
		sgl_pop_pipeline();
		for (int i = 0; i < render_text->icon_count; i++) {
			ng_text_icon_t *icon = &render_text->icons[i];
			sgl_push_matrix();
			sgl_translate(icon->pos.x, icon->pos.y, 0);
			sgl_scale(1, 1, 1);
			ng_image *img = icon->image;
			color_t c = icon->force ? to_color(icon->color) : color_mix(color, to_color(icon->color));
			gfx_draw_sprite(img, c);
			sgl_pop_matrix();
		}
		sgl_disable_texture();
	}
}

static uint32_t font_max_width(uint32_t flags) {
	return flags & 0x000FFFFF;
}

static unsigned int _map_special_codepoint(FONScontext *fs, FONSfont *fons_font, short isize, short iblur, unsigned int cp) {
	if (cp == 0xFE0E) return 0;
	if (cp == 0x2B05 || cp == 0x23CE) return '\n';
	if (cp == '\t' || cp == ' ' || cp == '\n' || cp == 0x2423 || cp == 0x25AB || cp == 0x25A1) return cp;
	if (cp == 212) return 'O'; // TODO: replace this workaround, this character makes stbtt crash U+00D4 (212) (0xC394)
	if (fons__getGlyph(fs, fons_font, cp, isize, iblur) != NULL) return cp;

	if (cp == 0x2018 || cp == 0x2019) return '\'';
	if (cp == 0x201C || cp == 0x201D) return '"';
	if (cp == 0x2026) return '.';

	fprintf(stderr, "Illegal character 0x%x\n", cp);
	return '?';
}

static void font_update_text_once(arena_t *arena, ng_text_t *text, ng_string_t str) {
	uint32_t max_width = font_max_width(text->flags);
	int align = _font_to_align(text->flags);

	static float verts_buf[FONS_VERTEX_COUNT * 2];
	static float tcoords_buf[FONS_VERTEX_COUNT * 2];
	static uint32_t colors_buf[FONS_VERTEX_COUNT];
	static ng_text_icon_t icons_buf[128];
	uint32_t icon_count = 0;

	typedef struct {
		ng_string_t text;
		uint32_t color;
		float width;
		uint8_t force;
		uint8_t newline;
	} word_t;
	word_t words[256];
	uint16_t word_count = 0;

	FONScontext *fs = state->font.fons;
	FONSstate *fons_state = fons__getState(fs);
	FONSfont *fons_font = fs->fonts[text->font->font];
	float em_k = stbtt_ScaleForMappingEmToPixels(&fons_font->font.font, 1.0f) / fons__tt_getPixelHeightScale(&fons_font->font, 1.0f);
	fonsSetAlign(fs, align);
	fonsSetFont(fs, text->font->font);
	fonsSetSize(fs, text->font->size * state->font.dpi_scale * em_k);

	int a, d, gap;
	stbtt_GetFontVMetrics(&fons_font->font.font, &a, &d, &gap);
	float px   = stbtt_ScaleForMappingEmToPixels(&fons_font->font.font, text->font->size * state->font.dpi_scale);
	float asc  = ceilf(a * px);
	float desc = floorf(d * px);
	float line_sp = asc - desc;

	FONSglyph *glyph = 0;
	FONSquad q;

	uint32_t color = 0xFFFFFFFF; // default color
	uint8_t escaped = 0;         // 0: normal, 1: escaped
	unsigned int codepoint = 0;
	unsigned int utf8state = 0;
	int prev_glyph_index = -1;
	short isize = (short)(fons_state->size * 10.0f);
	short iblur = (short)fons_state->blur;
	float scale = fons__tt_getPixelHeightScale(&fons_font->font, (float)isize / 10.0f);

	float x = 0;
	float y = 0;
	uint32_t last_word_index = 0;
	uint32_t char_count = 0;
	uint8_t force = 0;

	// parse the text and split into words, while also handling color codes
	for (uint32_t i = 0; i < str.size; i++) {
		if (str.data[i] == '#') {
			escaped = 1;
			continue;
		} else if (escaped == 1 && str.data[i] == '{') {
			escaped = 0;
			if ((i + 1) < str.size && str.data[i + 1] == '}') {
				uint32_t word_size = i - last_word_index - 1; // exclude the '#{}'
				if (word_size) {
					NG_ASSERT(word_count < 256);
					words[word_count].text.data = &str.data[last_word_index];
					words[word_count].text.size = word_size;
					words[word_count].color = color;
					words[word_count].width = x;
					words[word_count].force = force;
					words[word_count].newline = 0;
					word_count++;
				}
				x = 0;
				prev_glyph_index = -1;
				last_word_index = i + 2;
				color = 0xFFFFFFFF;
				i++;
			} else if ((i + 7) < str.size) {
				last_word_index = i + 8;
				char *end = (char *)&str.data[i + 7];
				// TODO: create a function to parse hex color from string
				color = (uint32_t)strtoul((char *)&str.data[i + 1], &end, 16);
				force = 1;
				i += 7;
				continue;
			}
			escaped = 0;
		} else if (escaped == 0) {
			uint32_t cp_start = i;
			codepoint = 0;
			utf8state = 0;
			while (i < str.size && fons__decutf8(&utf8state, &codepoint, (uint8_t)str.data[i])) {
				i++;
			}
			ng_font_image_entry_t *entry = ng_hmgetp_null(text->font->images, codepoint);
			if (entry) {
				x += entry->value.image->ss_img->sourceSize.x + entry->value.advance;
				uint32_t word_size = i - last_word_index + 1;
				if (word_size) {
					NG_ASSERT(word_count < 256);
					words[word_count].text.data = &str.data[last_word_index];
					words[word_count].text.size = word_size;
					words[word_count].color = color;
					words[word_count].width = x;
					words[word_count].force = force;
					words[word_count].newline = 0;
					word_count++;
					x = 0;
				}
				last_word_index = i + 1;
				prev_glyph_index = -1;
				continue;
			}

			codepoint = _map_special_codepoint(fs, fons_font, isize, iblur, codepoint);
			if (codepoint == 0 || codepoint == 0x2423) {
				if (codepoint == 0) {
					uint32_t seg_size = cp_start - last_word_index;
					if (seg_size > 0) {
						NG_ASSERT(word_count < 256);
						words[word_count].text.data = &str.data[last_word_index];
						words[word_count].text.size = seg_size;
						words[word_count].color = color;
						words[word_count].width = x;
						words[word_count].force = force;
						words[word_count].newline = 0;
						word_count++;
						x = 0;
					}
					last_word_index = i + 1;
				}
				prev_glyph_index = -1;
				continue;
			}

			glyph = fons__getGlyph(fs, fons_font, codepoint, isize, iblur);
			if (glyph != NULL || codepoint == '\n') {
				if (codepoint == 0x25AB || codepoint == 0x25A1) {
					if (glyph != NULL) {
						fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &x, &y, &q);
						prev_glyph_index = glyph->index;
					}
					continue;
				}

				if (glyph != NULL) {
					fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &x, &y, &q);
				}

				if (codepoint == ' ' || codepoint == '\t' || codepoint == '\n') {
					uint32_t seg_size = cp_start - last_word_index;
					if (seg_size > 0 || codepoint != '\n') {
						NG_ASSERT(word_count < 256);
						words[word_count].text.data = &str.data[last_word_index];
						words[word_count].text.size = seg_size;
						words[word_count].color = color;
						words[word_count].width = x;
						words[word_count].force = force;
						words[word_count].newline = (codepoint == '\n') ? 1 : 0;
						word_count++;
					} else if (word_count > 0) {
						words[word_count - 1].newline = 1;
					}
					x = 0;
					glyph = NULL;
					last_word_index = i + 1;
				}
				if (glyph != NULL) {
					char_count++;
				}
			}
			prev_glyph_index = glyph != NULL ? glyph->index : -1;
		}
	}

	// save the last word
	if (str.size > last_word_index) {
		NG_ASSERT(word_count < 256);
		words[word_count].text.data = &str.data[last_word_index];
		words[word_count].text.size = str.size - last_word_index;
		words[word_count].color = color;
		words[word_count].width = x;
		words[word_count].force = force;
		words[word_count].newline = 0;
		word_count++;
	}

	// split the words into lines based on max_width or explicit newlines
	typedef struct line_t {
		uint32_t index;
		float width;
	} line_t;

	line_t lines[32];
	uint16_t line_count = 0;
	uint16_t last_word_count = 0;
	x = 0;

	for (uint32_t i = 0; i < word_count; i++) {
		if (((max_width > 0) && ((x + words[i].width) > max_width) && (last_word_count != i))) {
			NG_ASSERT(line_count < 32);
			lines[line_count].index = i - 1;
			lines[line_count].width = x;
			last_word_count = i;
			line_count++;
			x = 0;
		}
		x += words[i].width;
		if (words[i].newline && (i + 1 < word_count)) {
			NG_ASSERT(line_count < 32);
			lines[line_count].index = i;
			lines[line_count].width = x;
			last_word_count = i + 1;
			line_count++;
			x = 0;
		}
	}
	if (word_count > 0) {
		NG_ASSERT(line_count < 32);
		lines[line_count].index = word_count - 1;
		lines[line_count++].width = x;
	}

	// render the words into the vertex buffers
	float bounds_w = 0;
	float *v = verts_buf;
	float *t = tcoords_buf;
	uint32_t *c = colors_buf;
	y = 0;
	last_word_index = 0;
	utf8state = 0;
	char_count = 0;

	for (uint32_t i = 0; i < line_count; i++) {
		if (align & FONS_ALIGN_CENTER) {
			x = -(float)(int)(lines[i].width * 0.5f);
		} else if (align & FONS_ALIGN_RIGHT) {
			x = -lines[i].width;
		} else {
			x = 0;
		}

		for (uint32_t j = last_word_index; j <= lines[i].index; j++) {
			word_t *w = &words[j];
			prev_glyph_index = -1;
			for (uint32_t k = 0; k <= w->text.size; k++) {
				if (k >= w->text.size) {
					if (w->newline) break;
					codepoint = ' ';
				} else {
					codepoint = 0;
					utf8state = 0;
					while (k < w->text.size && fons__decutf8(&utf8state, &codepoint, (uint8_t)w->text.data[k])) {
						k++;
					}
					codepoint = _map_special_codepoint(fs, fons_font, isize, iblur, codepoint);
				}
				if (codepoint == '\n') {
					continue;
				}
				if (codepoint == 0 || codepoint == 0x2423) {
					prev_glyph_index = -1;
					continue;
				}

				glyph = fons__getGlyph(fs, fons_font, codepoint, isize, iblur);
				if (codepoint == 0x25AB || codepoint == 0x25A1) {
					if (glyph != NULL) {
						fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &x, &y, &q);
						prev_glyph_index = glyph->index;
					}
					continue;
				}

				ng_font_image_entry_t *entry = ng_hmgetp_null(text->font->images, codepoint);
				if (entry) {
					NG_ASSERT(icon_count < 128);
					float iw = entry->value.image->ss_img->sourceSize.x;
					float ih = entry->value.image->ss_img->sourceSize.y;
					icons_buf[icon_count++] = (ng_text_icon_t){
						.pos = (ng_point_t){
							x + iw * 0.5f + entry->value.offset.x,
							y + ih * 0.5f + entry->value.offset.y},
						.image = entry->value.image,
						.force = w->force,
						.color = w->color | 0xFF000000};
					x += iw + entry->value.advance;
					prev_glyph_index = -1;
					continue;
				}
				if (glyph == NULL) {
					// missing glyph: emit no quad (q would be stale/uninitialized)
					prev_glyph_index = -1;
					continue;
				}
				fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &x, &y, &q);
				prev_glyph_index = glyph->index;

				uint32_t o = char_count * 12;
				NG_ASSERT(o + 12 <= FONS_VERTEX_COUNT * 2);
				v[o + 0] = q.x0;
				v[o + 1] = q.y0;
				v[o + 2] = q.x1;
				v[o + 3] = q.y0;
				v[o + 4] = q.x1;
				v[o + 5] = q.y1;
				v[o + 6] = q.x0;
				v[o + 7] = q.y0;
				v[o + 8] = q.x1;
				v[o + 9] = q.y1;
				v[o + 10] = q.x0;
				v[o + 11] = q.y1;

				t[o + 0] = q.s0;
				t[o + 1] = q.t0;
				t[o + 2] = q.s1;
				t[o + 3] = q.t0;
				t[o + 4] = q.s1;
				t[o + 5] = q.t1;
				t[o + 6] = q.s0;
				t[o + 7] = q.t0;
				t[o + 8] = q.s1;
				t[o + 9] = q.t1;
				t[o + 10] = q.s0;
				t[o + 11] = q.t1;

				c[char_count] = w->color | 0xFF000000;
				char_count++;
			}
		}

		last_word_index = lines[i].index + 1;
		y -= line_sp;
		bounds_w = NG_MAX(bounds_w, lines[i].width);
	}

	float block_h = line_sp * (line_count - 1) + (asc - desc);
	if (text->flags & 0x02000000) {
		float dy = block_h * 0.5f - asc;
		for (uint32_t i = 0; i < char_count * 6; i++) verts_buf[i * 2 + 1] += dy;
		for (uint32_t i = 0; i < icon_count; i++) icons_buf[i].pos.y += dy;
	}

	_sfons_t *sfons = (_sfons_t *)state->font.fons->params.userPtr;
	sfons->img_dirty = true;

	// re-layout of an existing text: reuse buffers when sizes match
	bool same_quads = text->verts && text->char_count == char_count;
	bool same_icons = text->icons && text->icon_count == icon_count;
	text->char_count = char_count;
	text->icon_count = icon_count;
	text->bounds_w = bounds_w;
	text->bounds_h = block_h;
	text->ascender = asc;
	if (!same_quads) {
		text->verts = ARENA_ALLOC_ARRAY(arena, float, char_count * 6 * 2);
		text->tcoords = ARENA_ALLOC_ARRAY(arena, float, char_count * 6 * 2);
		text->colors = ARENA_ALLOC_ARRAY(arena, uint32_t, char_count);
	}
	if (!same_icons) {
		text->icons = ARENA_ALLOC_ARRAY(arena, ng_text_icon_t, icon_count);
	}
	memcpy(text->verts, verts_buf, char_count * 6 * 2 * sizeof(float));
	memcpy(text->tcoords, tcoords_buf, char_count * 6 * 2 * sizeof(float));
	memcpy(text->colors, colors_buf, char_count * sizeof(uint32_t));
	memcpy(text->icons, icons_buf, icon_count * sizeof(ng_text_icon_t));
}

// layout; if the atlas filled up during the pass, reset it and redo once.
// text->atlas_gen is the generation the geometry was built against: if it no
// longer matches state->font.atlas_gen, font_render_text re-lays it out.
static void font_update_text(arena_t *arena, ng_text_t *text, ng_string_t str) {
	for (int attempt = 0; attempt < 2; attempt++) {
		state->font.atlas_full = false;
		uint32_t gen = state->font.atlas_gen;
		font_update_text_once(arena, text, str);
		text->atlas_gen = gen;
		if (!state->font.atlas_full) {
			return;
		}
		font_atlas_reset();
	}
}

static ng_text_t *font_text(arena_t *arena, ng_font *font, ng_string_t str, uint32_t flags) {
	ng_text_t *result = ARENA_ALLOC(arena, ng_text_t);
	result->arena = arena;
	// own the string: it is needed again to re-layout after an atlas reset
	void *copy = ARENA_ALLOC_ARRAY(arena, uint8_t, str.size ? str.size : 1);
	memcpy(copy, str.data, str.size);
	result->text = str;
	result->text.data = copy;
	result->flags = flags;
	result->font = font;
	result->verts = NULL;
	result->tcoords = NULL;
	result->colors = NULL;
	result->icons = NULL;
	result->char_count = 0;
	result->icon_count = 0;
	font_update_text(arena, result, result->text);
	return result;
}
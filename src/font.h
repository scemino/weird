#define VT_COLOR_STACK_MAX 0x26
#define VT_SPAN_MAX        64
#define VT_ICON_MAX        128
#define VT_GLYPH_MAX       (FONS_VERTEX_COUNT / 6 + VT_ICON_MAX)

typedef struct {
	ng_text_icon_t icon;
	FONSquad q;
	FONSquad outline_q;
	uint32_t color;
	uint8_t is_icon;
	uint8_t force;
} vt_glyph_t;

typedef struct {
	uint32_t start;
	uint32_t count;
	float width;
} vt_span_t;

typedef struct {
	uint32_t color;
	uint32_t depth;
	uint32_t stack[VT_COLOR_STACK_MAX];
} vt_color_t;

static void gfx_draw_sprite(ng_image_t *sprite, color_t color);
static ng_image_t *room_image_from_id(arena_t *arena, ng_string_t id);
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
	FONScontext *fons_context = backend_font_create(atlas_dim, atlas_dim);
	fonsSetErrorCallback(fons_context, font_on_error, NULL);
	state->font.fons = fons_context;
}

static void font_validate_outline(float width) {
	int w, h;
	fonsGetAtlasSize(state->font.fons, &w, &h);
	float pixels = width * state->font.dpi_scale;
	NG_ASSERT(isfinite(width) && isfinite(pixels) && width >= 0 &&
			  pixels <= (SHRT_MAX - 5) / 10.0f && pixels <= (NG_MIN(w, h) - 4) / 2.0f);
}

static ng_font_t *font_create(ng_string_t name, float size, float outline_width) {
	font_validate_outline(outline_width);
	NG_ASSERT(name.size < 64);
	char name_buf[64];
	strncpy(name_buf, (char *)name.data, name.size);
	name_buf[name.size] = '\0';
	// one FONSfont per TTF (each one owns its own glyph cache in the atlas)
	int font_normal = fonsGetFontByName(state->font.fons, name_buf);
	if (font_normal == FONS_INVALID) {
		ng_pack_data_t font_data = ng_packs_read(state->arena, name);
		font_normal = fonsAddFontMem(state->font.fons, name_buf, (void *)font_data.data, (int)font_data.size, 0);
	}
	// one ng_font_t per (font, size, outline width)
	for (int i = 0; i < state->fonts.count; i++) {
		ng_font_t *f = &state->fonts.data[i];
		if (f->font == font_normal && f->size == size && f->outline_width == outline_width && f->outline_color == 0xFF000000) {
			return f;
		}
	}
	NG_ASSERT(state->fonts.count < MAX_FONTS);
	ng_font_t *font = &state->fonts.data[state->fonts.count++];
	font->font = font_normal;
	font->size = size;
	font->outline_width = outline_width;
	font->outline_color = 0xFF000000;
	font->spacing = 0;
	font->line_spacing = 0;
	font->baseline = 0;
	font->indent = 0;
	font->has_line_spacing = 0;
	font->props_gen = 0;
	font->name = name;
	return font;
}

static void font_add_image(arena_t *arena, ng_font_t *font, ng_string_t code, ng_string_t img_name, ng_point_t offset, int advance) {
	uint32_t codepoint = 0;
	uint32_t utf8state = 0;
	for (uint8_t i = 0; i < code.size; i++) {
		fons__decutf8(&utf8state, &codepoint, code.data[i]);
	}

	ng_image_t *img = room_image_from_id(arena, img_name);
	if (!img) {
		return;
	}
	// the font map is malloc'd (not scanned by the GC): keep a copy in the arena
	ng_image_t *copy = ARENA_ALLOC(arena, ng_image_t);
	*copy = *img;
	img = copy;
	ng_font_image_t entry = (ng_font_image_t){img, offset, advance};
	ng_hmput(font->images, codepoint, entry);
}

static void font_clear_state(void) {
	fonsClearState(state->font.fons);
}

static void font_flush(void) {
	backend_font_flush(state->font.fons);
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
	if (render_text && (render_text->atlas_gen != state->font.atlas_gen ||
						render_text->outline_width != render_text->font->outline_width ||
						render_text->font_props_gen != render_text->font->props_gen)) {
		font_update_text(render_text->arena, render_text, render_text->text);
	}
	if (render_text && (render_text->char_count || render_text->icon_count)) {
		backend_enable_texture();
		if (render_text->char_count) {
			backend_font_begin(state->font.fons);
			if (render_text->outline_verts) {
				color_t outline = color_from_argb(render_text->font->outline_color);
				outline.a *= color.a;
				backend_begin_triangles();
				for (int i = 0; i < render_text->char_count * 6; i++) {
					backend_vertex2f_uv2f_color4f(
						render_text->outline_verts[2 * i], render_text->outline_verts[2 * i + 1],
						render_text->outline_tcoords[2 * i], render_text->outline_tcoords[2 * i + 1],
						outline.r, outline.g, outline.b, outline.a);
				}
				backend_end();
			}
			backend_begin_triangles();
			for (int i = 0; i < render_text->char_count * 6; i++) {
				color_t c = color_mix(color, color_from_rgb(render_text->colors[i / 6]));
				backend_vertex2f_uv2f_color4f(
					render_text->verts[2 * i + 0],
					render_text->verts[2 * i + 1],
					render_text->tcoords[2 * i + 0],
					render_text->tcoords[2 * i + 1],
					c.r, c.g, c.b, c.a);
			}
			backend_end();
			backend_font_end();
		}

		for (int i = 0; i < render_text->icon_count; i++) {
			ng_text_icon_t *icon = &render_text->icons[i];
			backend_push_matrix();
			backend_translate(icon->pos.x, icon->pos.y, 0);
			backend_scale(1, 1, 1);
			ng_image_t *img = icon->image;
			color_t c = icon->force ? color_from_rgb(icon->color) : color_mix(color, color_from_rgb(icon->color));
			gfx_draw_sprite(img, c);
			backend_pop_matrix();
		}
		backend_disable_texture();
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

static bool _next_cp(ng_string_t str, uint32_t *pos, uint32_t *cp) {
	unsigned int st = 0, c = 0;
	while (*pos < str.size) {
		if (!fons__decutf8(&st, &c, (uint8_t)str.data[(*pos)++])) {
			*cp = c;
			return true;
		}
	}
	return false;
}

static int _hex_val(uint8_t c) {
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	return -1;
}

static uint32_t _parse_color_tag(ng_string_t str, uint32_t p, uint32_t *rgb) {
	if (p >= str.size || (uint8_t)str.data[p] != '{') return 0;
	if (p + 1 < str.size && (uint8_t)str.data[p + 1] == '}') return 2;
	if (p + 7 >= str.size || (uint8_t)str.data[p + 7] != '}') return 0;
	uint32_t v = 0;
	for (uint32_t k = 1; k <= 6; k++) {
		int h = _hex_val((uint8_t)str.data[p + k]);
		if (h < 0) return 0;
		v = (v << 4) | (uint32_t)h;
	}
	*rgb = v;
	return 8;
}

static bool _is_space_cp(uint32_t c) {
	return c == ' ' || (c >= 9 && c <= 13);
}

static void font_update_text_once(arena_t *arena, ng_text_t *text, ng_string_t str) {
	uint32_t max_width = font_max_width(text->flags);
	int align = _font_to_align(text->flags);

	static float verts_buf[FONS_VERTEX_COUNT * 2];
	static float tcoords_buf[FONS_VERTEX_COUNT * 2];
	static float outline_verts_buf[FONS_VERTEX_COUNT * 2];
	static float outline_tcoords_buf[FONS_VERTEX_COUNT * 2];
	static uint32_t colors_buf[FONS_VERTEX_COUNT];
	static ng_text_icon_t icons_buf[VT_ICON_MAX];
	static vt_glyph_t glyphs[VT_GLYPH_MAX];
	static vt_span_t spans[VT_SPAN_MAX];

	FONScontext *fs = state->font.fons;
	FONSstate *fons_state = fons__getState(fs);
	FONSfont *fons_font = fs->fonts[text->font->font];
	float em_k = stbtt_ScaleForMappingEmToPixels(&fons_font->font.font, 1.0f) / fons__tt_getPixelHeightScale(&fons_font->font, 1.0f);
	fonsSetAlign(fs, align);
	fonsSetFont(fs, text->font->font);
	fonsSetSize(fs, text->font->size * state->font.dpi_scale * em_k);
	fonsSetSpacing(fs, text->font->spacing * state->font.dpi_scale);

	int a, d, gap;
	stbtt_GetFontVMetrics(&fons_font->font.font, &a, &d, &gap);
	float px   = stbtt_ScaleForMappingEmToPixels(&fons_font->font.font, text->font->size * state->font.dpi_scale);
	float asc  = ceilf(a * px);
	float desc = floorf(d * px);
	float line_sp = asc - desc;
	if (text->font->has_line_spacing)
		line_sp = text->font->line_spacing * state->font.dpi_scale;
	float blank_sp = line_sp;
	bool character_wrap = false;

	short isize = (short)(fons_state->size * 10.0f);
	short iblur = (short)fons_state->blur;
	short ioutline = (short)roundf(text->font->outline_width * state->font.dpi_scale * 10.0f);
	float scale = fons__tt_getPixelHeightScale(&fons_font->font, (float)isize / 10.0f);

	uint32_t glyph_count = 0;
	uint32_t span_count = 0;
	vt_span_t span = {0, 0, 0};

	vt_color_t cs = {0xFFFFFFFF, 0, {0}};
	vt_color_t brk_cs = cs;

	const float indent = (float)text->font->indent * state->font.dpi_scale;
	float x = indent;
	float y = text->font->baseline * state->font.dpi_scale;
	uint32_t pos = 0;
	uint32_t prev_cp = 0xFFFF;
	int prev_glyph_index = -1;
	bool pending_wrap = false;

	uint32_t brk_glyph = 0;
	uint32_t brk_pos = 0;
	float brk_x = 0;
	float brk_y = 0;

	while (pos < str.size) {
		uint32_t cur_start = pos;
		uint32_t cp;
		if (!_next_cp(str, &pos, &cp)) break;

		if (cp >= 0xFE00 && cp <= 0xFE0F) continue;
		if (cp == 0x23CE || cp == 0x2B05) cp = '\n';

		if (cp == '#') {
			uint32_t rgb = 0;
			uint32_t n = _parse_color_tag(str, pos, &rgb);
			if (n == 8) {
				if (cs.depth < VT_COLOR_STACK_MAX) cs.stack[cs.depth++] = cs.color;
				cs.color = rgb;
				pos += 8;
				continue;
			} else if (n == 2) {
				if (cs.depth > 0) cs.color = cs.stack[--cs.depth];
				pos += 2;
				continue;
			}
		}

		if (cp == '\n' || pending_wrap) {
			NG_ASSERT(span_count < VT_SPAN_MAX);
			span.count = glyph_count - span.start;
			span.width = x;
			spans[span_count++] = span;

			span.start = glyph_count;
			span.count = 0;
			span.width = 0;
			brk_glyph = glyph_count;
			y -= (cp == '\n' && prev_cp == '\n') ? blank_sp : line_sp;
			x = indent;
			brk_x = x;
			brk_y = y;
			prev_glyph_index = -1;
			pending_wrap = false;
			if (!_is_space_cp(cp)) pos = cur_start;
			prev_cp = cp;
			continue;
		}

		if (cp == '\t') {
			prev_glyph_index = -1;
		} else if (cp == ' ') {
			if (prev_cp != ' ') {
				brk_glyph = glyph_count;
				brk_pos = pos;
				brk_x = x;
				brk_y = y;
				brk_cs = cs;
			}
			FONSglyph *sg = fons__getGlyph(fs, fons_font, ' ', isize, iblur);
			if (sg) {
				FONSquad tq;
				fons__getQuad(fs, fons_font, prev_glyph_index, sg, scale, fons_state->spacing, &x, &y, &tq);
			}
			prev_glyph_index = sg ? sg->index : -1;
		} else if (cp == 0x2423) {
			brk_glyph = glyph_count;
			brk_pos = pos;
			brk_x = x;
			brk_y = y;
			brk_cs = cs;
			prev_glyph_index = -1;
		} else {
			ng_font_image_entry_t *entry = ng_hmgetp_null(text->font->images, cp);
			FONSglyph *glyph = NULL;
			FONSquad q;
			FONSquad outline_q;
			memset(&q, 0, sizeof q);
			bool draw = true;
			float nx = x;
			float iw = 0, ih = 0;

			if (entry) {
				iw = entry->value.image->ss_img->sourceSize.x;
				ih = entry->value.image->ss_img->sourceSize.y;
				nx = x + iw + entry->value.advance;
			} else {
				uint32_t gcp = cp;
				if (gcp == 0x25AB || gcp == 0x25A1) {
					gcp = ' ';
					draw = false;
				} else {
					gcp = _map_special_codepoint(fs, fons_font, isize, iblur, gcp);
					if (gcp == 0) gcp = '?';
				}
				glyph = fons__getGlyph(fs, fons_font, gcp, isize, iblur);
				if (glyph) {
					fons__getQuad(fs, fons_font, prev_glyph_index, glyph, scale, fons_state->spacing, &nx, &y, &q);
					if (ioutline > 0) {
						FONSglyph *outline_glyph = fons__getGlyphOutline(fs, fons_font, gcp, isize, iblur, ioutline);
						if (outline_glyph) {
							float outline_x = x, outline_y = y;
							fons__getQuad(fs, fons_font, prev_glyph_index, outline_glyph, scale, fons_state->spacing, &outline_x, &outline_y, &outline_q);
						} else {
							outline_q = q;
						}
						// Allocating the outline glyph may move the font's glyph array.
						glyph = fons__getGlyph(fs, fons_font, gcp, isize, iblur);
					}
				}
			}

			if (!entry && !glyph) {
				prev_glyph_index = -1;
			} else if (max_width == 0 || nx <= (float)max_width) {
				if (draw) {
					NG_ASSERT(glyph_count < VT_GLYPH_MAX);
					vt_glyph_t *g = &glyphs[glyph_count++];
					g->color = cs.color;
					g->force = cs.depth > 0;
					if (entry) {
						g->is_icon = 1;
						g->icon = (ng_text_icon_t){
							.pos = (ng_point_t){
								x + iw * 0.5f + entry->value.offset.x,
								y + ih * 0.5f + entry->value.offset.y},
							.image = entry->value.image,
						};
					} else {
						g->is_icon = 0;
						g->q = q;
						if (ioutline > 0) g->outline_q = outline_q;
					}
				}
				x = nx;
				prev_glyph_index = (entry || !glyph) ? -1 : glyph->index;
			} else if (brk_glyph > span.start) {
				glyph_count = brk_glyph;
				pos = brk_pos;
				x = brk_x;
				y = brk_y;
				cs = brk_cs;
				prev_glyph_index = -1;
				pending_wrap = true;
			} else if (character_wrap && glyph_count > span.start) {
				// infinite-loop guard
				pos = cur_start;
				prev_glyph_index = -1;
				pending_wrap = true;
			}
		}
		prev_cp = cp;
	}

	// last span
	NG_ASSERT(span_count < VT_SPAN_MAX);
	span.count = glyph_count - span.start;
	span.width = x;
	spans[span_count++] = span;

	float bounds_w = 0;
	float *v = verts_buf;
	float *t = tcoords_buf;
	uint32_t *c = colors_buf;
	uint32_t char_count = 0;
	uint32_t icon_count = 0;

	for (uint32_t s = 0; s < span_count; s++) {
		float w = spans[s].width;
		float dx = 0;
		if (align & FONS_ALIGN_CENTER) {
			dx = -(float)(int)(w * 0.5f);
		} else if (align & FONS_ALIGN_RIGHT) {
			dx = -w;
		}
		bounds_w = NG_MAX(bounds_w, w);

		for (uint32_t j = 0; j < spans[s].count; j++) {
			vt_glyph_t *g = &glyphs[spans[s].start + j];
			if (g->is_icon) {
				NG_ASSERT(icon_count < VT_ICON_MAX);
				ng_text_icon_t ic = g->icon;
				ic.pos.x += dx;
				ic.force = g->force;
				ic.color = g->color | 0xFF000000;
				icons_buf[icon_count++] = ic;
			} else {
				FONSquad q = g->q;
				q.x0 += dx;
				q.x1 += dx;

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

				c[char_count] = g->color | 0xFF000000;
				if (ioutline > 0) {
					FONSquad oq = g->outline_q;
					oq.x0 += dx;
					oq.x1 += dx;
					float ov[12] = {oq.x0, oq.y0, oq.x1, oq.y0, oq.x1, oq.y1,
									oq.x0, oq.y0, oq.x1, oq.y1, oq.x0, oq.y1};
					float ot[12] = {oq.s0, oq.t0, oq.s1, oq.t0, oq.s1, oq.t1,
									oq.s0, oq.t0, oq.s1, oq.t1, oq.s0, oq.t1};
					memcpy(outline_verts_buf + o, ov, sizeof ov);
					memcpy(outline_tcoords_buf + o, ot, sizeof ot);
				}
				char_count++;
			}
		}
	}

	float block_h = line_sp * (float)((int)span_count - 1) + (asc - desc);
	if (text->flags & 0x02000000) {
		float dy = block_h * 0.5f - asc;
		for (uint32_t i = 0; i < char_count * 6; i++) verts_buf[i * 2 + 1] += dy;
		if (ioutline > 0)
			for (uint32_t i = 0; i < char_count * 6; i++) outline_verts_buf[i * 2 + 1] += dy;
		for (uint32_t i = 0; i < icon_count; i++) icons_buf[i].pos.y += dy;
	}

	backend_font_atlas_dirty(state->font.fons);

	// text buffers are GC-allocated: they die with the image or object holding the text
	// re-layout of an existing text: reuse buffers when sizes match
	bool same_quads = text->verts && text->char_count == char_count;
	bool same_icons = text->icons && text->icon_count == icon_count;
	bool same_outline = text->outline_verts && text->char_count == char_count;
	text->char_count = char_count;
	text->icon_count = icon_count;
	text->bounds_w = bounds_w;
	text->bounds_h = block_h;
	text->ascender = asc;
	if (!same_quads) {
		text->verts = (float *)gc_alloc(GC_ATOMIC, sizeof(float) * char_count * 6 * 2);
		text->tcoords = (float *)gc_alloc(GC_ATOMIC, sizeof(float) * char_count * 6 * 2);
		text->colors = (uint32_t *)gc_alloc(GC_ATOMIC, sizeof(uint32_t) * char_count);
	}
	if (!same_icons) {
		text->icons = (ng_text_icon_t *)gc_alloc(GC_SCAN, sizeof(ng_text_icon_t) * icon_count);
	}
	if (ioutline > 0) {
		if (!same_outline) {
			text->outline_verts = (float *)gc_alloc(GC_ATOMIC, sizeof(float) * char_count * 6 * 2);
			text->outline_tcoords = (float *)gc_alloc(GC_ATOMIC, sizeof(float) * char_count * 6 * 2);
		}
		memcpy(text->outline_verts, outline_verts_buf, char_count * 6 * 2 * sizeof(float));
		memcpy(text->outline_tcoords, outline_tcoords_buf, char_count * 6 * 2 * sizeof(float));
	} else {
		text->outline_verts = NULL;
		text->outline_tcoords = NULL;
	}
	text->outline_width = text->font->outline_width;
	text->font_props_gen = text->font->props_gen;
	memcpy(text->verts, verts_buf, char_count * 6 * 2 * sizeof(float));
	memcpy(text->tcoords, tcoords_buf, char_count * 6 * 2 * sizeof(float));
	memcpy(text->colors, colors_buf, char_count * sizeof(uint32_t));
	memcpy(text->icons, icons_buf, icon_count * sizeof(ng_text_icon_t));
}

// layout; if the atlas filled up during the pass, reset it and redo once.
// text->atlas_gen is the generation the geometry was built against: if it no
// longer matches state->font.atlas_gen, font_render_text re-lays it out.
static void font_update_text(arena_t *arena, ng_text_t *text, ng_string_t str) {
	if (str.data != text->text.data || str.size != text->text.size) {
		void *copy = gc_alloc(GC_ATOMIC, str.size ? str.size : 1);
		if (str.size) memcpy(copy, str.data, str.size);
		text->text = str;
		text->text.data = copy;
	}
	for (int attempt = 0; attempt < 2; attempt++) {
		state->font.atlas_full = false;
		uint32_t gen = state->font.atlas_gen;
		font_update_text_once(arena, text, text->text);
		text->atlas_gen = gen;
		if (!state->font.atlas_full) {
			return;
		}
		font_atlas_reset();
	}
	fprintf(stderr, "Font atlas is too small to lay out text\n");
}

static void font_align_text(ng_text_t *text, uint32_t align) {
	const uint32_t mask = 0x70000000 | 0x0F000000;
	text->flags = (text->flags & ~mask) | (align & mask);
	font_update_text(text->arena, text, text->text);
}

static ng_text_t *font_text(arena_t *arena, ng_font_t *font, ng_string_t str, uint32_t flags) {
	ng_text_t *result = (ng_text_t *)gc_alloc(GC_SCAN, sizeof(ng_text_t));
	result->arena = arena;
	// own the string: it is needed again to re-layout after an atlas reset
	void *copy = gc_alloc(GC_ATOMIC, str.size ? str.size : 1);
	if (str.size) memcpy(copy, str.data, str.size);
	result->text = str;
	result->text.data = copy;
	result->flags = flags;
	result->font = font;
	result->verts = NULL;
	result->tcoords = NULL;
	result->outline_verts = NULL;
	result->outline_tcoords = NULL;
	result->colors = NULL;
	result->icons = NULL;
	result->char_count = 0;
	result->icon_count = 0;
	font_update_text(arena, result, result->text);
	return result;
}

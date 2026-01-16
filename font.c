typedef struct ng_font {
    int font;
    float size;
    uint32_t color;
} ng_font;

static struct {
    FONScontext* fons;
    float dpi_scale;
} font_state = {0, 0.0f};

// round to next power of 2 (see bit-twiddling-hacks)
static int round_pow2(float v) {
    uint32_t vi = ((uint32_t) v) - 1;
    for (uint32_t i = 0; i < 5; i++) {
        vi |= (vi >> (1<<i));
    }
    return (int) (vi + 1);
}

void font_init(float dpi_scale) {
    font_state.dpi_scale = dpi_scale;
    // make sure the fontstash atlas width/height is pow-2
    const int atlas_dim = round_pow2(512.0f * dpi_scale);
    FONScontext* fons_context = sfons_create(&(sfons_desc_t){
        .width = atlas_dim,
        .height = atlas_dim,
    });
    font_state.fons = fons_context;
}

ng_font* font_create(arena_t* arena, const char* name, float size) {
    NG_ASSERT(strlen(name)<64);
    ng_pack_data font_data = ng_packs_read(arena, name);
    int font_normal = fonsAddFontMem(font_state.fons, name, (void*)font_data.data, (int)font_data.size, 0);
    ng_font* font = ARENA_ALLOC(arena, ng_font);
    font->font = font_normal;
    font->size = size;
    font->color = 0xffffffff;
    return font;
}

void font_clear_state() {
    fonsClearState(font_state.fons);
}

void font_flush() {
    // flush fontstash's font atlas to sokol-gfx texture
    sfons_flush(font_state.fons);
}

void font_render(ng_font* font, float x, float y, ng_string_t text) {
    sgl_matrix_mode_projection();
    sgl_ortho(0.0f, sapp_widthf(), sapp_heightf(), 0.0f, -1.0f, +1.0f);

    const float dpis = font_state.dpi_scale;
    FONScontext* fs = font_state.fons;

    float sx = 50*dpis; float sy = 50*dpis;
    float dx = sx; float dy = sy;
    float lh;
    if (font->font != FONS_INVALID) {
        fonsSetFont(fs, font->font);
        fonsSetSize(fs, font->size*dpis);
        fonsVertMetrics(fs, 0, 0, &lh);
        fonsSetColor(fs, font->color);
        dx = fonsDrawText(fs, dx+sx, dy+sy, (char*)text.data, (char*)text.data + text.size);
    }
}
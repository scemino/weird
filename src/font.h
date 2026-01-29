typedef struct ng_font {
    int font;
    float size;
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
    ng_pack_data font_data = ng_packs_read(name);
    // int font_normal = fonsAddFontSdfMem(font_state.fons, name, (void*)font_data.data, (int)font_data.size, 0, (FONSsdfSettings){1, 180, 5.0f, 36.0f});
    int font_normal = fonsAddFontMem(font_state.fons, name, (void*)font_data.data, (int)font_data.size, 0);
    ng_font* font = ARENA_ALLOC(arena, ng_font);
    font->font = font_normal;
    font->size = size;
    return font;
}

void font_clear_state() {
    fonsClearState(font_state.fons);
}

void font_flush() {
    sfons_flush(font_state.fons);
}

void font_text_size(ng_font* font, ng_string_t text, uint32_t flags, float* bounds) {
    if(text.size == 0) {
        bounds[0] = 0.0f;
        bounds[1] = 0.0f;
        bounds[2] = 0.0f;
        bounds[3] = 0.0f;
        return;
    }
    FONScontext* fs = font_state.fons;
    fonsTextBounds(fs, 0, 0, (char*)text.data, (char*)text.data + text.size, bounds);
    float w = bounds[2] - bounds[0];
    float h = bounds[3] - bounds[1];
    switch(flags & 0x70000000) {
        case ALIGN_CENTER:
            bounds[0] = -w*0.5f;
            bounds[2] = w*0.5f;
            break;
        case ALIGN_RIGHT:
            bounds[0] = -w;
            bounds[2] = 0;
            break;
        default:
            break;
    }
    switch(flags & 0x0F000000) {
        case ALIGN_TOP:
            bounds[1] = -h*0.5f;
            bounds[3] = h*0.5f;
            break;
        case ALIGN_BOTTOM:
            bounds[1] = -h*0.5f;
            bounds[3] = h*0.5f;
            break;
        default:
            break;
    }
}

int _font_to_align(uint32_t flags) {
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
            align |= FONS_ALIGN_LEFT;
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
            align |= FONS_ALIGN_BASELINE;
            break;
    }
    return align;
}

void font_render(ng_font* font, float x, float y, float scalex, ng_string_t text, color_t color, uint32_t flags) {
    const float dpis = font_state.dpi_scale;
    FONScontext* fs = font_state.fons;
    int max_width = flags & 0xFFFFFF;
    // TODO: use max_width
    int align = _font_to_align(flags);
    fonsSetAlign(fs, align);
    
    float lh;
    if (font->font != FONS_INVALID && text.size) {
        fonsSetFont(fs, font->font);
        fonsSetSize(fs, font->size*dpis*scalex);
        fonsVertMetrics(fs, 0, 0, &lh);
        fonsSetColor(fs, sfons_rgba(color.r*255, color.g*255, color.b*255, color.a*255));
        fonsDrawText(fs, x*dpis, y*dpis, (char*)text.data, (char*)text.data + text.size);
    }
}
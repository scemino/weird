static FONScontext *backend_font_create(int width, int height) {
	return sfons_create(&(sfons_desc_t){
		.width = width,
		.height = height,
		.mode = SFONS_ZERO_BOTTOMLEFT,
	});
}

static void backend_font_flush(FONScontext *font) {
	sfons_flush(font);
}

static void backend_font_atlas_dirty(FONScontext *font) {
	_sfons_t *sfons = (_sfons_t *)font->params.userPtr;
	sfons->img_dirty = true;
}

static void backend_font_begin(FONScontext *font) {
	_sfons_t *sfons = (_sfons_t *)font->params.userPtr;
	sgl_texture(sfons->tex_view, sfons->smp);
	sgl_push_pipeline();
	sgl_load_pipeline(sfons->pip);
}

static void backend_font_end(void) {
	sgl_pop_pipeline();
}

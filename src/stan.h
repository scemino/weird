static bool gfx_stan_active;

static backend_texture_t gfx_load_image(ng_image_t *sprite);

static void stan_begin(color_t color) {
	float scale = state->scene.stan_overlay_scale.x != 0.0f ? state->scene.stan_overlay_scale.x : 1.0f;

	backend_stan_params_t params = {0};
	for (int i = 0; i < 16; i++) {
		params.model_view_proj[i] = (i % 5 == 0) ? 1.0f : 0.0f;
		params.texture_matrix[i] = (i % 5 == 0) ? 1.0f : 0.0f;
		params.overlay_matrix[i] = (i % 5 == 0) ? 1.0f : 0.0f;
	}
	params.overlay_matrix[0] = scale;
	params.overlay_matrix[5] = scale;

	float anchor[2];
	backend_stan_anchor(anchor);
	params.overlay_matrix[12] = 0.5f - 0.5f * scale * anchor[0];
	params.overlay_matrix[13] = 0.5f - 0.5f * scale * anchor[1];
	params.color[0] = color.r;
	params.color[1] = color.g;
	params.color[2] = color.b;
	params.color[3] = color.a;
	params.screen_pitch[0] = params.screen_pitch[1] = 0.5f;

	backend_stan_configure(gfx_load_image(state->scene.stan_overlay_image), &params);
	backend_stan_begin();
}

static void stan_vertex(float x, float y, float u, float v) {
	backend_stan_vertex(x, y, u, v);
}

static void stan_end(void) {
	backend_stan_end();
}

// Object "Foliage" and "Writhing" shaders: presets parsing and shader constants.

// grid spacing in pixels (_gridSpacingX/Y of GGFoliageShader)
#define DEFORM_GRID_SPACING 16.0f
// _shearPower and _shearBias of GGFoliageShader
#define DEFORM_SHEAR_POWER 2.5f
#define DEFORM_SHEAR_BIAS 120.0f

// deformation applied by gfx_draw_sprite and spine_draw_layer, set by entity_render
static const deform_t *gfx_deform;

static deform_t deform_parse(ng_dictionary_t *preset) {
	deform_t d = {0};
	ng_string_t name = ng_dict_str(preset, NG_STRING("shader"));
	if (str_cequals(name, "Foliage")) {
		d.kind = DEFORM_FOLIAGE;
	} else if (str_cequals(name, "Writhing")) {
		d.kind = DEFORM_WRITHING;
	} else {
		return d;
	}
	// defaults of the GGFoliageShader and GGWrithingShader constructors
	bool foliage = d.kind == DEFORM_FOLIAGE;
	d.anchor = ng_dict_point_or(preset, NG_STRING("anchor"), (ng_point_t){0.5f, 0.0f});
	d.shear = ng_dict_point_or(preset, NG_STRING("shear"), (ng_point_t){0.0f, 0.0f});
	d.speed = ng_dict_point_or(preset, NG_STRING("speed"), (ng_point_t){10.0f, 10.0f});
	d.sway = ng_dict_point_or(preset, NG_STRING("sway"), (ng_point_t){30.0f, 30.0f});
	d.amplitude = ng_dict_point_or(preset, NG_STRING("amplitude"), (ng_point_t){1.0f, 1.0f});
	d.frequency = ng_dict_point_or(preset, NG_STRING("frequency"), foliage ? (ng_point_t){0.0f, 0.0f} : (ng_point_t){8.0f, 8.0f});
	color_t w = ng_dict_color_or(preset, NG_STRING("weight"), (color_t){0.6f, 0.2f, 0.15f, 0.05f});
	d.weight[0] = w.r;
	d.weight[1] = w.g;
	d.weight[2] = w.b;
	d.weight[3] = w.a;
	return d;
}

// The vertex shaders themselves run on the GPU (FoliageVertex and WrithingVertex of the original game).
// Constants follow GGFoliageShader/GGWrithingShader::prepareDrawable (random draws use a hash instead of g_seed); the time variable follows addTime.
static double ps_perlin_noise_ex(double x, double persistence);
static float deform_bounds_[4];
static const deform_t *deform_current_;
static float deform_fx_[6]; // origin x/y, attenuation, shear scale, shear slope, spare

// bounds: x, y, width, height of the drawn geometry, used to place the anchor and the warp center
// GGFoliageShader::addTime and GGWrithingShader::addTime, evaluated once per frame from the total time
static void deform_update_time(double dt) {
	const double two_pi = 6.283185307179586;
	state->scene.deform_time += dt;
	const double total = state->scene.deform_time;
	const float noise = (float)sin(3.141592653589793 * ps_perlin_noise_ex(total * 0.15, 0.5));
	float *f = state->scene.deform_foliage_time, *w = state->scene.deform_writhing_time;
	f[0] = (float)(two_pi * fmod(total, 600.0) / 600.0);
	f[1] = (float)(two_pi * fmod(total, 233.0) / 233.0);
	f[2] = (float)(two_pi * fmod(total, 89.0) / 89.0);
	f[3] = noise;
	w[0] = (float)(two_pi * fmod(total, 600.0) / 600.0);
	w[1] = (float)(two_pi * fmod(total * 1.01, 600.0) / 600.0);
	w[2] = noise;
}

static void deform_begin(const deform_t *d, const float *bounds) {
	float data[20] = {0};
	memcpy(deform_bounds_, bounds, sizeof(deform_bounds_));
	deform_current_ = d;
	if (d->kind == DEFORM_FOLIAGE) {
		// GGFoliageShader::writeQuad: origin, attenuation and shear factors are shared by every vertex
		const float *b = bounds;
		float ox = b[0] + NG_CLAMP(d->anchor.x, 0.0f, 1.0f) * b[2];
		float oy = b[1] + NG_CLAMP(d->anchor.y, 0.0f, 1.0f) * b[3];
		float height = fabsf(b[3]);
		float dx = NG_MAX(ox - b[0], b[0] + b[2] - ox), dy = NG_MAX(oy - b[1], b[1] + b[3] - oy);
		float max_dist = dx * dx + dy * dy;
		deform_fx_[0] = ox;
		deform_fx_[1] = oy;
		deform_fx_[2] = max_dist > 0.f ? 1.0f / max_dist : 0.f;
		deform_fx_[3] = height > 0.f ? 1.0f / height : 0.f;
		deform_fx_[4] = height >= DEFORM_SHEAR_BIAS ? 1.0f : height / DEFORM_SHEAR_BIAS;
	}
	if (d->kind == DEFORM_FOLIAGE) {
		// GGFoliageShader::prepareDrawable: each object draws its own random values in the (min, max) ranges
		float r[6];
		for (int i = 0; i < 6; i++) {
			float h = sinf(d->phase * 12.9898f + (float)i * 78.233f) * 43758.5453f;
			r[i] = h - floorf(h);
		}
		memcpy(data, state->scene.deform_foliage_time, sizeof(state->scene.deform_foliage_time));
		for (int i = 0; i < 3; i++)
			data[4 + i] = floorf((d->speed.x + (d->speed.y - d->speed.x) * r[i]) * 10.0f);
		data[7] = 1.0f;
		memcpy(&data[8], d->weight, sizeof(d->weight));
		data[12] = r[3] * 6.2831853f;
		data[13] = r[4] * 6.2831853f;
		data[14] = r[5] * 6.2831853f;
		data[16] = (d->sway.x + (d->sway.y - d->sway.x) * fabsf(sinf(d->phase * 3.7f))) * 0.0174532924f;
		data[17] = d->shear.x + (d->shear.y - d->shear.x) * fabsf(cosf(d->phase * 5.3f));
		backend_deform_begin(BACKEND_DEFORM_FOLIAGE, data);
	} else {
		// GGWrithingShader::writeQuad
		float fx = ceilf(d->frequency.x), fy = ceilf(d->frequency.y);
		float w = fabsf(bounds[2]), h = fabsf(bounds[3]);
		memcpy(data, state->scene.deform_writhing_time, sizeof(state->scene.deform_writhing_time));
		data[8] = bounds[0] + bounds[2] * 0.5f;
		data[9] = bounds[1] + bounds[3] * 0.5f;
		data[10] = w > 0.f ? 6.28318548f / w : 0.f;
		data[11] = h > 0.f ? 6.28318548f / h : 0.f;
		data[12] = fx;
		data[13] = fy;
		data[14] = fx > 0.f ? d->amplitude.x * 0.1f * w / fx : 0.f;
		data[15] = fy > 0.f ? d->amplitude.y * 0.1f * h / fy : 0.f;
		data[16] = floorf(d->speed.x * 10.0f);
		data[17] = floorf(d->speed.y * 10.0f);
		// GGWrithingShader::prepareDrawable: random timeOffset in [0, 2pi)
		for (int i = 0; i < 2; i++) {
			float h = sinf(d->phase * 12.9898f + (float)i * 78.233f) * 43758.5453f;
			data[4 + i] = (h - floorf(h)) * 6.2831853f;
		}
		backend_deform_begin(BACKEND_DEFORM_WRITHING, data);
	}
}

// number of grid cells used to subdivide a quad
static void deform_grid(const deform_t *d, const float *bounds, int *cols, int *rows) {
	if (d->kind == DEFORM_WRITHING) {
		// writeGridWithSize(ceil(frequency) << 3)
		*cols = NG_MAX(1, (int)ceilf(d->frequency.x) << 3);
		*rows = NG_MAX(1, (int)ceilf(d->frequency.y) << 3);
	} else {
		*cols = NG_MAX(1, (int)ceilf(fabsf(bounds[2]) / DEFORM_GRID_SPACING));
		*rows = NG_MAX(1, (int)ceilf(fabsf(bounds[3]) / DEFORM_GRID_SPACING));
	}
}

static void deform_vertex(float x, float y, float u, float v) {
	float fx1[4] = {0};
	if (deform_current_->kind == DEFORM_FOLIAGE) {
		// the fx1 lambda
		float ox = deform_fx_[0], oy = deform_fx_[1];
		float s = fabsf(y - oy) * deform_fx_[3];
		fx1[0] = ox;
		fx1[1] = oy;
		fx1[2] = ((ox - x) * (ox - x) + (oy - y) * (oy - y)) * deform_fx_[2];
		fx1[3] = (DEFORM_SHEAR_POWER == 2.5f ? s * s * sqrtf(s) : powf(s, DEFORM_SHEAR_POWER)) * deform_fx_[4];
	}
	backend_deform_vertex(x, y, u, v, fx1);
}

static void deform_index(unsigned index) {
	backend_deform_index(index);
}

static void deform_end(void) {
	backend_deform_end();
}

static void deform_resolve(entity_t *e) {
	e->deform_resolved = 1;
	e->deform = (deform_t){0};
	ng_value_t shader = ng_dict_get(ng_dict(e->j_dict), NG_STRING("shader"));
	if (shader.type == NGDictionary) {
		e->deform = deform_parse(ng_dict(shader));
	} else if (shader.type == NGString && e->room && e->room->j_room.type == NGDictionary) {
		ng_array_t *presets = ng_dict_arr(ng_dict(e->room->j_room), NG_STRING("shaders"));
		uint32_t count = presets ? ng_arr_count(presets) : 0;
		for (uint32_t i = 0; i < count; i++) {
			ng_value_t preset = ng_arr_v(presets, i);
			if (preset.type == NGDictionary && str_equals(ng_dict_str(ng_dict(preset), NG_STRING("preset")), *shader.value.string)) {
				e->deform = deform_parse(ng_dict(preset));
				break;
			}
		}
	}
	// desynchronize objects sharing the same preset
	e->deform.phase = (e->pos.x + e->pos.y) * 0.01f;
}

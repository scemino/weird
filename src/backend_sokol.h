#include "backend_sokol_deform.glsl.h"
#include "backend_sokol_stan.glsl.h"

typedef struct backend_texture_t {
	sg_view view;
	sg_image image;
} backend_texture_t;

#define backend_projection sgl_matrix_mode_projection
#define backend_modelview sgl_matrix_mode_modelview
#define backend_identity sgl_load_identity
#define backend_load_matrix sgl_load_matrix
#define backend_get_matrix sgl_get_matrix
#define backend_mult_matrix sgl_mult_matrix
#define backend_ortho sgl_ortho
#define backend_push_matrix sgl_push_matrix
#define backend_pop_matrix sgl_pop_matrix
#define backend_translate sgl_translate
#define backend_rotate sgl_rotate
#define backend_scale sgl_scale
#define backend_radians sgl_rad
#define backend_enable_texture sgl_enable_texture
#define backend_disable_texture sgl_disable_texture
#define backend_begin_triangles sgl_begin_triangles
#define backend_begin_triangle_strip sgl_begin_triangle_strip
#define backend_begin_quads sgl_begin_quads
#define backend_begin_line_strip sgl_begin_line_strip
#define backend_end sgl_end
#define backend_vertex2f sgl_v2f
#define backend_vertex2f_uv2f sgl_v2f_t2f
#define backend_vertex2f_uv2f_color4f sgl_v2f_t2f_c4f
#define backend_vertex2f_uv2f_color4b sgl_v2f_t2f_c4b

static sg_sampler backend_sampler;
static sgl_pipeline backend_blend_pipelines[4];

// sokol-gl cannot use custom vertex shaders. Deformed geometry (Foliage, Writhing) is recorded as batches
// drawn with sokol-gfx between sokol-gl layers: a logical layer is a list of segments, each one being
// either a sokol-gl layer or a batch, so that the drawing order is preserved.
#define BACKEND_LAYER_OFFSET 2
#define BACKEND_LAYER_COUNT 32
#define BACKEND_SUBLAYER_FIRST 1000
#define BACKEND_DEFORM_UNIFORM_FLOATS (16 + 16 + 4 + BACKEND_DEFORM_DATA_FLOATS)
#define BACKEND_DEFORM_VERTEX_FLOATS 8
#define BACKEND_DEFORM_BUFFER_SIZE (8 * 1024 * 1024)

typedef struct backend_segment_t {
	int sgl_layer;
	int batch;
} backend_segment_t;

typedef struct backend_layer_t {
	backend_segment_t *segments;
	int count, capacity;
	float viewport[4];
	bool has_viewport;
} backend_layer_t;

typedef struct backend_batch_t {
	backend_deform_kind_t kind;
	backend_blend_t blend;
	sg_view view;
	sg_view overlay_view;
	float viewport[4];
	bool has_viewport;
	float uniforms[BACKEND_DEFORM_UNIFORM_FLOATS];
	size_t first, count;
	size_t first_index, index_count;
	bool stan;
} backend_batch_t;

static struct {
	backend_layer_t layers[BACKEND_LAYER_COUNT];
	int current;
	int next_sublayer;
	backend_batch_t *batches;
	int batch_count, batch_capacity;
	float *vertices;
	size_t vertex_floats, vertex_capacity;
	uint32_t *indices;
	size_t index_count, index_capacity;
	sg_buffer index_buffer;
	float color[4];
	backend_blend_t blend, blend_stack[32];
	int blend_top;
	sg_view view;
	sg_pipeline pipelines[2][4];
	sg_pipeline stan_pipelines[4];
	sg_buffer buffer;
	float cur[BACKEND_DEFORM_UNIFORM_FLOATS];
	backend_deform_kind_t kind;
	float stan_uniforms[sizeof(backend_stan_params_t) / sizeof(float)];
	sg_view stan_overlay_view;
} backend_sokol;

static bool backend_light_pass_active;

static backend_layer_t *backend_sokol_layer(int layer) {
	int index = layer + BACKEND_LAYER_OFFSET;
	if (index < 0)
		index = 0;
	if (index >= BACKEND_LAYER_COUNT)
		index = BACKEND_LAYER_COUNT - 1;
	backend_layer_t *result = &backend_sokol.layers[index];
	if (!result->count) {
		if (!result->segments) {
			result->segments = malloc(16 * sizeof(*result->segments));
			result->capacity = 16;
		}
		/* Light pass content must not append to the scene's sokol-gl layers. */
		int sgl_layer_index = backend_light_pass_active ? backend_sokol.next_sublayer++ : layer;
		result->segments[result->count++] = (backend_segment_t){.sgl_layer = sgl_layer_index, .batch = -1};
	}
	return result;
}

static void backend_sokol_push_segment(backend_layer_t *layer, backend_segment_t segment) {
	if (layer->count == layer->capacity) {
		layer->capacity *= 2;
		layer->segments = realloc(layer->segments, layer->capacity * sizeof(*layer->segments));
	}
	layer->segments[layer->count++] = segment;
}

static void backend_defaults(void) {
	sgl_defaults();

	for (int i = 0; i < BACKEND_LAYER_COUNT; i++) {
		backend_sokol.layers[i].count = 0;
		backend_sokol.layers[i].has_viewport = false;
	}
	backend_sokol.current = 0;
	backend_sokol.next_sublayer = BACKEND_SUBLAYER_FIRST;
	backend_sokol.batch_count = 0;
	backend_sokol.vertex_floats = 0;
	backend_sokol.index_count = 0;
	backend_sokol.blend = BACKEND_BLEND_NORMAL;
	backend_sokol.blend_top = 0;
	for (int i = 0; i < 4; i++)
		backend_sokol.color[i] = 1.0f;
}

static void backend_layer(int layer) {
	backend_layer_t *l = backend_sokol_layer(layer);
	backend_sokol.current = layer;
	sgl_layer(l->segments[l->count - 1].sgl_layer);
}

static void backend_viewport(float x, float y, float width, float height, bool origin_top_left) {
	backend_layer_t *l = backend_sokol_layer(backend_sokol.current);
	l->viewport[0] = x; l->viewport[1] = y; l->viewport[2] = width; l->viewport[3] = height;
	l->has_viewport = true;
	sgl_viewportf(x, y, width, height, origin_top_left);
}

static void backend_color4f(float r, float g, float b, float a) {
	backend_sokol.color[0] = r; backend_sokol.color[1] = g; backend_sokol.color[2] = b; backend_sokol.color[3] = a;
	sgl_c4f(r, g, b, a);
}
static void backend_color3f(float r, float g, float b) { backend_color4f(r, g, b, 1.0f); }
static void backend_color4b(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	backend_color4f(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}
static void backend_color3b(uint8_t r, uint8_t g, uint8_t b) { backend_color4b(r, g, b, 255); }

static void backend_matrix_multiply(float *out, const float *left, const float *right) {
	for (int col = 0; col < 4; col++)
		for (int row = 0; row < 4; row++) {
			out[col * 4 + row] = 0;
			for (int k = 0; k < 4; k++)
				out[col * 4 + row] += left[k * 4 + row] * right[col * 4 + k];
		}
}

static void backend_deform_begin(backend_deform_kind_t kind, const float *data) {
	float projection[16], model[16];
	sgl_matrix_mode_projection();
	sgl_get_matrix(projection);
	sgl_matrix_mode_modelview();
	sgl_get_matrix(model);
	float *u = backend_sokol.cur;
	backend_matrix_multiply(u, projection, model);
	memset(u + 16, 0, 16 * sizeof(float));
	u[16] = u[21] = u[26] = u[31] = 1.0f;
	memcpy(u + 32, backend_sokol.color, 4 * sizeof(float));
	memcpy(u + 36, data, BACKEND_DEFORM_DATA_FLOATS * sizeof(float));
	backend_sokol.kind = kind;
	backend_sokol.batch_count++;
	if (backend_sokol.batch_count > backend_sokol.batch_capacity) {
		backend_sokol.batch_capacity = backend_sokol.batch_capacity ? backend_sokol.batch_capacity * 2 : 64;
		backend_sokol.batches = realloc(backend_sokol.batches, backend_sokol.batch_capacity * sizeof(*backend_sokol.batches));
	}
	backend_batch_t *batch = &backend_sokol.batches[backend_sokol.batch_count - 1];
	*batch = (backend_batch_t){.kind = kind, .blend = backend_sokol.blend, .view = backend_sokol.view,
							   .first = backend_sokol.vertex_floats / BACKEND_DEFORM_VERTEX_FLOATS,
							   .first_index = backend_sokol.index_count};
	memcpy(batch->uniforms, u, sizeof(batch->uniforms));
}

static void backend_deform_vertex(float x, float y, float u, float v, const float *fx1) {
	if (backend_sokol.vertex_floats + BACKEND_DEFORM_VERTEX_FLOATS > backend_sokol.vertex_capacity) {
		backend_sokol.vertex_capacity = backend_sokol.vertex_capacity ? backend_sokol.vertex_capacity * 2 : 65536;
		backend_sokol.vertices = realloc(backend_sokol.vertices, backend_sokol.vertex_capacity * sizeof(float));
	}
	float *dst = backend_sokol.vertices + backend_sokol.vertex_floats;
	dst[0] = x; dst[1] = y; dst[2] = u; dst[3] = v;
	memcpy(dst + 4, fx1, 4 * sizeof(float));
	backend_sokol.vertex_floats += BACKEND_DEFORM_VERTEX_FLOATS;
}

static void backend_deform_index(unsigned index) {
	if (backend_sokol.index_count + 1 > backend_sokol.index_capacity) {
		backend_sokol.index_capacity = backend_sokol.index_capacity ? backend_sokol.index_capacity * 2 : 65536;
		backend_sokol.indices = realloc(backend_sokol.indices, backend_sokol.index_capacity * sizeof(uint32_t));
	}
	backend_sokol.indices[backend_sokol.index_count++] = index;
}

static void backend_deform_end(void) {
	backend_batch_t *batch = &backend_sokol.batches[backend_sokol.batch_count - 1];
	batch->count = backend_sokol.vertex_floats / BACKEND_DEFORM_VERTEX_FLOATS - batch->first;
	batch->index_count = backend_sokol.index_count - batch->first_index;
	backend_layer_t *layer = backend_sokol_layer(backend_sokol.current);
	batch->has_viewport = layer->has_viewport;
	memcpy(batch->viewport, layer->viewport, sizeof(batch->viewport));
	backend_sokol_push_segment(layer, (backend_segment_t){.sgl_layer = -1, .batch = backend_sokol.batch_count - 1});
	// what is drawn next goes into a new sokol-gl layer, after the batch
	int sublayer = backend_sokol.next_sublayer++;
	backend_sokol_push_segment(layer, (backend_segment_t){.sgl_layer = sublayer, .batch = -1});
	sgl_layer(sublayer);
	if (layer->has_viewport)
		sgl_viewportf(layer->viewport[0], layer->viewport[1], layer->viewport[2], layer->viewport[3], true);
}

/* NDC position of the current transform origin. The Stan pattern is anchored
 * there so it stays on the costume instead of swimming when the camera moves. */
static void backend_stan_anchor(float out[2]) {
	float projection[16], model[16], mvp[16];
	sgl_matrix_mode_projection();
	sgl_get_matrix(projection);
	sgl_matrix_mode_modelview();
	sgl_get_matrix(model);
	backend_matrix_multiply(mvp, projection, model);
	float w = mvp[15];
	out[0] = w != 0.0f ? mvp[12] / w : 0.0f;
	out[1] = w != 0.0f ? mvp[13] / w : 0.0f;
}

/* Stan overlay shader. Sokol-gl cannot use custom shaders, so Stan quads are
 * recorded as batches drawn with sokol-gfx between sokol-gl layers (same
 * approach as the deform batches). */
static void backend_stan_configure(backend_texture_t overlay, const backend_stan_params_t *params) {
	backend_sokol.stan_overlay_view = overlay.view;
	memcpy(backend_sokol.stan_uniforms, params, sizeof(backend_sokol.stan_uniforms));
}

static void backend_stan_begin(void) {
	float projection[16], model[16];
	sgl_matrix_mode_projection();
	sgl_get_matrix(projection);
	sgl_matrix_mode_modelview();
	sgl_get_matrix(model);
	float *u = backend_sokol.cur;
	backend_matrix_multiply(u, projection, model);
	memcpy(u + 16, backend_sokol.stan_uniforms + 16, sizeof(backend_sokol.stan_uniforms) - 16 * sizeof(float));
	backend_sokol.batch_count++;
	if (backend_sokol.batch_count > backend_sokol.batch_capacity) {
		backend_sokol.batch_capacity = backend_sokol.batch_capacity ? backend_sokol.batch_capacity * 2 : 64;
		backend_sokol.batches = realloc(backend_sokol.batches, backend_sokol.batch_capacity * sizeof(*backend_sokol.batches));
	}
	backend_batch_t *batch = &backend_sokol.batches[backend_sokol.batch_count - 1];
	*batch = (backend_batch_t){.blend = backend_sokol.blend, .view = backend_sokol.view,
							   .overlay_view = backend_sokol.stan_overlay_view,
							   .first = backend_sokol.vertex_floats / BACKEND_DEFORM_VERTEX_FLOATS,
							   .first_index = backend_sokol.index_count, .stan = true};
	memcpy(batch->uniforms, u, sizeof(batch->uniforms));
}

static void backend_stan_vertex(float x, float y, float u, float v) {
	if (backend_sokol.vertex_floats + BACKEND_DEFORM_VERTEX_FLOATS > backend_sokol.vertex_capacity) {
		backend_sokol.vertex_capacity = backend_sokol.vertex_capacity ? backend_sokol.vertex_capacity * 2 : 65536;
		backend_sokol.vertices = realloc(backend_sokol.vertices, backend_sokol.vertex_capacity * sizeof(float));
	}
	float *dst = backend_sokol.vertices + backend_sokol.vertex_floats;
	dst[0] = x; dst[1] = y; dst[2] = u; dst[3] = v;
	dst[4] = dst[5] = dst[6] = dst[7] = 0.0f;
	/* Indices are relative to the batch: each batch uploads only its own
	 * vertices and draws with its own vertex buffer offset. Deform callers
	 * pass local indices too; using a global index here made every Stan
	 * batch after the first fetch out-of-range vertices and vanish. */
	uint32_t index = (uint32_t)(backend_sokol.vertex_floats / BACKEND_DEFORM_VERTEX_FLOATS) -
					 (uint32_t)backend_sokol.batches[backend_sokol.batch_count - 1].first;
	backend_sokol.vertex_floats += BACKEND_DEFORM_VERTEX_FLOATS;
	backend_deform_index(index);
}

static void backend_stan_end(void) {
	backend_batch_t *batch = &backend_sokol.batches[backend_sokol.batch_count - 1];
	batch->count = backend_sokol.vertex_floats / BACKEND_DEFORM_VERTEX_FLOATS - batch->first;
	batch->index_count = backend_sokol.index_count - batch->first_index;
	backend_layer_t *layer = backend_sokol_layer(backend_sokol.current);
	batch->has_viewport = layer->has_viewport;
	memcpy(batch->viewport, layer->viewport, sizeof(batch->viewport));
	backend_sokol_push_segment(layer, (backend_segment_t){.sgl_layer = -1, .batch = (int)(backend_sokol.batch_count - 1)});
	int sublayer = backend_sokol.next_sublayer++;
	backend_sokol_push_segment(layer, (backend_segment_t){.sgl_layer = sublayer, .batch = -1});
	sgl_layer(sublayer);
	if (layer->has_viewport)
		sgl_viewportf(layer->viewport[0], layer->viewport[1], layer->viewport[2], layer->viewport[3], true);
}

static void backend_sokol_draw_batch(const backend_batch_t *batch) {
	if (!batch->count || !batch->index_count || !backend_sokol.buffer.id)
		return;
	if (batch->has_viewport)
		sg_apply_viewportf(batch->viewport[0], batch->viewport[1], batch->viewport[2], batch->viewport[3], true);
	sg_range vertices = {
		.ptr = backend_sokol.vertices + batch->first * BACKEND_DEFORM_VERTEX_FLOATS,
		.size = batch->count * BACKEND_DEFORM_VERTEX_FLOATS * sizeof(float),
	};
	int offset = sg_append_buffer(backend_sokol.buffer, &vertices);
	sg_range indices = {
		.ptr = backend_sokol.indices + batch->first_index,
		.size = batch->index_count * sizeof(uint32_t),
	};
	int index_offset = sg_append_buffer(backend_sokol.index_buffer, &indices);
	if (sg_query_buffer_overflow(backend_sokol.buffer) || sg_query_buffer_overflow(backend_sokol.index_buffer))
		return;
	sg_apply_pipeline(batch->stan ? backend_sokol.stan_pipelines[batch->blend]
								  : backend_sokol.pipelines[batch->kind][batch->blend]);
	sg_bindings bindings = {.vertex_buffers[0] = backend_sokol.buffer, .vertex_buffer_offsets[0] = offset,
						   .index_buffer = backend_sokol.index_buffer, .index_buffer_offset = index_offset};
	bindings.views[batch->stan ? VIEW_colorMap : VIEW_tex] = batch->view;
	bindings.samplers[SMP_smp] = backend_sampler;
	if (batch->stan) {
		bindings.views[VIEW_overlayMap] = batch->overlay_view;
		bindings.samplers[SMP_overlaySmp] = backend_sampler;
	}
	sg_apply_bindings(&bindings);
	sg_apply_uniforms(batch->stan ? UB_stan_params : UB_foliage_params,
					  &(sg_range){batch->uniforms, batch->stan ? sizeof(stan_params_t) : sizeof(foliage_params_t)});
	sg_draw(0, (int)batch->index_count, 1);
}

static void backend_render_layer(int layer) {
	backend_layer_t *l = backend_sokol_layer(layer);
	for (int i = 0; i < l->count; i++) {
		if (l->segments[i].batch < 0)
			sgl_draw_layer(l->segments[i].sgl_layer);
		else
			backend_sokol_draw_batch(&backend_sokol.batches[l->segments[i].batch]);
	}
}

static void backend_sokol_deform_init(void) {
	for (int kind = 0; kind < 2; kind++) {
		sg_pipeline_desc desc = {
			.shader = sg_make_shader(kind == BACKEND_DEFORM_FOLIAGE ? foliage_shader_desc(sg_query_backend())
																	 : writhing_shader_desc(sg_query_backend())),
			.index_type = SG_INDEXTYPE_UINT32,
			.layout.buffers[0].stride = BACKEND_DEFORM_VERTEX_FLOATS * sizeof(float),
			.layout.attrs[0] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 0},
			.layout.attrs[1] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 8},
			.label = kind == BACKEND_DEFORM_FOLIAGE ? "foliage" : "writhing",
		};
		if (kind == BACKEND_DEFORM_FOLIAGE)
			desc.layout.attrs[ATTR_foliage_fx1] = (sg_vertex_attr_state){.format = SG_VERTEXFORMAT_FLOAT4, .offset = 16};
		for (int blend = 0; blend < 4; blend++) {
			/* Only Add is special; Multiply and Screen keep normal alpha blending. */
			desc.colors[0].blend = (sg_blend_state){
				.enabled = true,
				.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
				.dst_factor_rgb = blend == BACKEND_BLEND_ADD ? SG_BLENDFACTOR_ONE : SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
				.src_factor_alpha = SG_BLENDFACTOR_ONE,
				.dst_factor_alpha = SG_BLENDFACTOR_ONE};
			backend_sokol.pipelines[kind][blend] = sg_make_pipeline(&desc);
		}
	}
	/* Stan shader: same vertex layout (pos.xy + uv), two textures + uniform block. */
	sg_shader stan_shader = sg_make_shader(stan_shader_desc(sg_query_backend()));
	for (int blend = 0; blend < 4; blend++) {
		sg_pipeline_desc desc = {
			.shader = stan_shader,
			.index_type = SG_INDEXTYPE_UINT32,
			.layout.buffers[0].stride = BACKEND_DEFORM_VERTEX_FLOATS * sizeof(float),
			.layout.attrs[ATTR_stan_position] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 0},
			.layout.attrs[ATTR_stan_texcoord] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 8},
			.label = "stan",
		};
		desc.colors[0].blend = (sg_blend_state){
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = blend == BACKEND_BLEND_ADD ? SG_BLENDFACTOR_ONE : SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.src_factor_alpha = SG_BLENDFACTOR_ONE,
			.dst_factor_alpha = SG_BLENDFACTOR_ONE};
		backend_sokol.stan_pipelines[blend] = sg_make_pipeline(&desc);
	}

	backend_sokol.buffer = sg_make_buffer(&(sg_buffer_desc){
		.size = BACKEND_DEFORM_BUFFER_SIZE,
		.usage = {.vertex_buffer = true, .stream_update = true},
		.label = "deform-vertices",
	});
	backend_sokol.index_buffer = sg_make_buffer(&(sg_buffer_desc){
		.size = BACKEND_DEFORM_BUFFER_SIZE / 2,
		.usage = {.index_buffer = true, .stream_update = true},
		.label = "deform-indices",
	});
}

static void backend_blend_init(void) {
	backend_sokol_deform_init();
	backend_blend_pipelines[BACKEND_BLEND_NORMAL] = sgl_make_pipeline(&(sg_pipeline_desc){
		.colors[0].blend = {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.src_factor_alpha = SG_BLENDFACTOR_ONE,
			.dst_factor_alpha = SG_BLENDFACTOR_ONE}});
	/* Only Add is special; Multiply and Screen keep normal alpha blending. */
	backend_blend_pipelines[BACKEND_BLEND_MULTIPLY] = sgl_make_pipeline(&(sg_pipeline_desc){
		.colors[0].blend = {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.src_factor_alpha = SG_BLENDFACTOR_ONE,
			.dst_factor_alpha = SG_BLENDFACTOR_ONE}});
	backend_blend_pipelines[BACKEND_BLEND_ADD] = sgl_make_pipeline(&(sg_pipeline_desc){
		.colors[0].blend = {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE,
			.src_factor_alpha = SG_BLENDFACTOR_ONE,
			.dst_factor_alpha = SG_BLENDFACTOR_ONE}});
	backend_blend_pipelines[BACKEND_BLEND_SCREEN] = sgl_make_pipeline(&(sg_pipeline_desc){
		.colors[0].blend = {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.src_factor_alpha = SG_BLENDFACTOR_ONE,
			.dst_factor_alpha = SG_BLENDFACTOR_ONE}});
}

static void backend_set_blend(backend_blend_t blend) {
	backend_sokol.blend = blend;
	sgl_load_pipeline(backend_blend_pipelines[blend]);
}

/* Light-buffer content is drawn in recording order on Sokol, nothing to tag. */
static void backend_mark_light_source(bool enabled) { (void)enabled; }

static void backend_push_blend(void) {
	backend_sokol.blend_stack[backend_sokol.blend_top++] = backend_sokol.blend;
	sgl_push_pipeline();
}

static void backend_pop_blend(void) {
	backend_sokol.blend = backend_sokol.blend_stack[--backend_sokol.blend_top];
	sgl_pop_pipeline();
}

static void backend_texture_init(void) {
	backend_sampler = sg_make_sampler(&(sg_sampler_desc){
		.min_filter = SG_FILTER_LINEAR,
		.mag_filter = SG_FILTER_LINEAR,
	});
}

static backend_texture_t backend_texture_create(int width, int height, int mip_count,
												backend_pixel_format_t format,
												const backend_mip_t *mips, const char *label) {
	if (mip_count <= 0 || mip_count > BACKEND_MAX_MIP_LEVELS || mip_count > SG_MAX_MIPMAPS) {
		fprintf(stderr, "Invalid mip count for texture %s: %d\n", label, mip_count);
		exit(1);
	}
	sg_image_desc desc = {
		.width = width,
		.height = height,
		.num_mipmaps = mip_count,
		.pixel_format = format == BACKEND_PIXELFORMAT_BC7 ? SG_PIXELFORMAT_BC7_RGBA : SG_PIXELFORMAT_RGBA8,
		.label = label,
	};
	for (int i = 0; i < mip_count; i++)
		desc.data.mip_levels[i] = (sg_range){.ptr = mips[i].data, .size = mips[i].size};
	sg_image image = sg_make_image(&desc);
	if (sg_query_image_state(image) != SG_RESOURCESTATE_VALID) {
		fprintf(stderr, "Failed to create texture image: %s\n", label);
		exit(1);
	}
	sg_view view = sg_make_view(&(sg_view_desc){.texture.image = image, .label = label});
	if (sg_query_view_state(view) != SG_RESOURCESTATE_VALID) {
		fprintf(stderr, "Failed to create texture view: %s\n", label);
		sg_destroy_image(image);
		exit(1);
	}
	return (backend_texture_t){.view = view, .image = image};
}

static void backend_texture_destroy(backend_texture_t texture) {
	sg_destroy_view(texture.view);
	sg_destroy_image(texture.image);
}

static int backend_texture_valid(backend_texture_t texture) {
	return texture.view.id != 0;
}

static int backend_texture_width(backend_texture_t texture) {
	return sg_query_image_width(texture.image);
}

static int backend_texture_height(backend_texture_t texture) {
	return sg_query_image_height(texture.image);
}

static void backend_texture_bind(backend_texture_t texture) {
	backend_sokol.view = texture.view;
	sgl_texture(texture.view, backend_sampler);
}

#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>

static int backend_max_display_resolution(int *out_w, int *out_h) {
	CGDirectDisplayID display = CGMainDisplayID();
    CFArrayRef modes = CGDisplayCopyAllDisplayModes(display, NULL);
    if (!modes) return -1;

    size_t max_w = 0, max_h = 0, max_area = 0;
    CFIndex count = CFArrayGetCount(modes);

    for (CFIndex i = 0; i < count; i++) {
        CGDisplayModeRef mode = (CGDisplayModeRef)CFArrayGetValueAtIndex(modes, i);
        size_t w = CGDisplayModeGetPixelWidth(mode);
        size_t h = CGDisplayModeGetPixelHeight(mode);
        size_t area = w * h;

        if (area > max_area || (area == max_area && (w > max_w || h > max_h))) {
            max_area = area;
            max_w = w;
            max_h = h;
        }
    }

    CFRelease(modes);
    *out_w = max_w;
    *out_h = max_h;
    return (max_area > 0) ? 0 : -1;
}

#elif defined(__linux__)
#include <X11/Xlib.h>
#ifndef Status
/* imgui.h #undefs the Status macro defined by Xlib.h, which
   Xrandr.h (via Xrender.h) needs; restore it for this include. */
#define Status int
#endif
#include <X11/extensions/Xrandr.h>
#undef Status
#include <stdio.h>

static int backend_max_display_resolution(int *out_w, int *out_h) {
    if (!out_w || !out_h) return -1;

    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) return -1;

    Window root = DefaultRootWindow(dpy);
    XRRScreenResources *res = XRRGetScreenResources(dpy, root);
    if (!res) {
        XCloseDisplay(dpy);
        return -1;
    }

    int max_w = 0, max_h = 0;
    unsigned long long max_area = 0;

    for (int i = 0; i < res->nmode; i++) {
        XRRModeInfo m = res->modes[i];
        int w = (int)m.width;
        int h = (int)m.height;
        unsigned long long area = (unsigned long long)w * (unsigned long long)h;

        if (area > max_area || (area == max_area && (w > max_w || h > max_h))) {
            max_area = area;
            max_w = w;
            max_h = h;
        }
    }

    *out_w = max_w;
    *out_h = max_h;

    XRRFreeScreenResources(res);
    XCloseDisplay(dpy);
    return (max_area > 0) ? 0 : -1;
}

#elif defined(_WIN32)

#include <windows.h>
#include <stdio.h>

static int backend_max_display_resolution(int *out_w, int *out_h) {
	const char *device_name = NULL;
    DEVMODE dm;
    ZeroMemory(&dm, sizeof(dm));
    dm.dmSize = sizeof(dm);

    int max_w = 0, max_h = 0;
    unsigned long long max_area = 0;
    DWORD mode_num = 0;

    while (EnumDisplaySettingsA(device_name, mode_num++, &dm) != 0) {
        int w = (int)dm.dmPelsWidth;
        int h = (int)dm.dmPelsHeight;
        unsigned long long area = (unsigned long long)w * (unsigned long long)h;

        if (area > max_area || (area == max_area && (w > max_w || h > max_h))) {
            max_area = area;
            max_w = w;
            max_h = h;
        }
    }

    *out_w = max_w;
    *out_h = max_h;
    return (max_area > 0) ? 0 : -1;
}

#endif

static int backend_max_texture_size(void) {
    sg_limits limits = sg_query_limits();
    return limits.max_image_size_2d;
}

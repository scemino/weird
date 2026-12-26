#include <math.h>
#include "backend_sdl3_shaders.h"

// modelViewProj, textureMatrix, color, then BACKEND_DEFORM_DATA_FLOATS shader constants
#define BACKEND_DEFORM_UNIFORM_FLOATS (16 + 16 + 4 + BACKEND_DEFORM_DATA_FLOATS)

typedef struct backend_vertex_t {
	float position[4];
	float uv[2];
	float color[4];
} backend_vertex_t;

typedef struct backend_lighting_vertex_t {
	float position[2];
	float uv[2];
} backend_lighting_vertex_t;

typedef struct backend_lighting_uniforms_t {
	float ambient_factor[4];
	float dynamic_factor[4];
	float shadow_color[4];
	float midtone_color[4];
	float highlight_color[4];
	float highlight_intensity;
	float highlight_power;
	float _pad[2];
} backend_lighting_uniforms_t;

typedef struct backend_spyglass_vertex_uniforms_t {
	float model_view_proj[16];
	float aspect_ratio[2];
	float iris_origin[2];
	float iris_radius[2];
	float _pad[2];
} backend_spyglass_vertex_uniforms_t;

typedef struct backend_spyglass_fragment_uniforms_t {
	float distortion;
	float _pad[3];
	float iris_color[4];
	float overlay_color[4];
} backend_spyglass_fragment_uniforms_t;

typedef struct backend_draw_command_t {
	int layer;
	Uint32 first, count;
	Uint32 index_first;
	bool indexed;
	SDL_GPUViewport viewport;
	SDL_GPUTexture *texture;
	SDL_GPUSampler *sampler;
	backend_blend_t blend;
	bool lines;
	bool light_source;
	int deform;
	float deform_uniforms[BACKEND_DEFORM_UNIFORM_FLOATS];
	bool stan;
	SDL_GPUTexture *stan_overlay;
	float stan_uniforms[sizeof(backend_stan_params_t) / sizeof(float)];
} backend_draw_command_t;

typedef struct backend_layer_viewport_t {
	int layer;
	SDL_GPUViewport viewport;
} backend_layer_viewport_t;

typedef enum backend_primitive_t {
	BACKEND_TRIANGLES,
	BACKEND_TRIANGLE_STRIP,
	BACKEND_QUADS,
	BACKEND_LINE_STRIP,
} backend_primitive_t;

static struct {
	backend_vertex_t *vertices, *pending;
	Uint32 *indices, *pending_indices;
	size_t index_count, index_capacity, pending_index_count, pending_index_capacity;
	SDL_GPUBuffer *index_buffer;
	SDL_GPUTransferBuffer *index_transfer;
	Uint32 index_buffer_capacity;
	size_t vertex_count, vertex_capacity, pending_count, pending_capacity;
	backend_draw_command_t *commands;
	size_t command_count, command_capacity;
	backend_layer_viewport_t *viewports;
	size_t viewport_count, viewport_capacity;
	SDL_GPUTexture **retired_textures;
	size_t retired_count, retired_capacity;
	float matrices[2][32][16];
	int matrix_top[2], matrix_mode;
	float color[4];
	backend_blend_t blend, blend_stack[32];
	int blend_top, layer;
	bool texturing, in_begin;
	bool light_source_draw; /* current draw is a spine "#light" slot */
	int light_draw_filter;  /* light pass ordering: 0 all, 1 room content, 2 light sources */
	backend_primitive_t primitive;
	SDL_GPUBuffer *vertex_buffer;
	SDL_GPUTransferBuffer *transfer;
	Uint32 buffer_capacity;
	SDL_GPUGraphicsPipeline *pipelines[4][2];
	SDL_GPUGraphicsPipeline *pipelines_1x[4][2]; /* single-sample variants for effect/final targets */
	bool single_sample_draw; /* current draw_layer playback targets a single-sample texture */
	SDL_GPUGraphicsPipeline *deform_pipelines[2][4];
	SDL_GPUGraphicsPipeline *light_pipelines[4][2];
	SDL_GPUGraphicsPipeline *light_deform_pipelines[2][4];
	bool light_pass_draw;
	SDL_GPUGraphicsPipeline *lighting_pipeline;
	SDL_GPUSampler *postprocess_sampler;
	SDL_GPUSampler *spyglass_sampler;
	SDL_GPUBuffer *lighting_vertex_buffer;
	bool lighting_enabled;
	backend_lighting_uniforms_t lighting_uniforms;
	SDL_GPUGraphicsPipeline *overlay_pipeline;
	bool overlay_enabled;
	SDL_GPUGraphicsPipeline *spyglass_pipeline;
	bool spyglass_enabled;
	backend_spyglass_params_t spyglass_params;
	SDL_GPUTexture *spyglass_normal;
	SDL_GPUTexture *spyglass_overlay;
	int deform;
	float deform_uniforms[BACKEND_DEFORM_UNIFORM_FLOATS];
	bool stan;
	SDL_GPUTexture *stan_overlay;
	float stan_uniforms[sizeof(backend_stan_params_t) / sizeof(float)];
	SDL_GPUGraphicsPipeline *stan_pipelines[4];
	SDL_GPUTexture *white;
} backend_draw;
static SDL_GPUTextureFormat backend_render_format;
static SDL_GPUTextureFormat backend_light_format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
static bool backend_light_format_supported;
static SDL_GPUSampleCount backend_sample_count;

static void *backend_grow(void *data, size_t *capacity, size_t count, size_t element_size) {
	if (count <= *capacity)
		return data;
	size_t new_capacity = *capacity ? *capacity : 64;
	while (new_capacity < count) {
		if (new_capacity > SIZE_MAX / 2) {
			fprintf(stderr, "Backend draw buffer is too large\n");
			exit(1);
		}
		new_capacity *= 2;
	}
	if (new_capacity > SIZE_MAX / element_size) {
		fprintf(stderr, "Backend draw buffer is too large\n");
		exit(1);
	}
	void *result = realloc(data, new_capacity * element_size);
	if (!result) {
		fprintf(stderr, "Failed to allocate backend draw buffer\n");
		exit(1);
	}
	*capacity = new_capacity;
	return result;
}

static void backend_matrix_identity(float *matrix) {
	memset(matrix, 0, 16 * sizeof(float));
	matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
}

static float *backend_matrix(void) {
	return backend_draw.matrices[backend_draw.matrix_mode][backend_draw.matrix_top[backend_draw.matrix_mode]];
}

static void backend_mult_matrix(const float *right) {
	float *left = backend_matrix();
	float result[16];
	for (int col = 0; col < 4; col++)
		for (int row = 0; row < 4; row++) {
			result[col * 4 + row] = 0;
			for (int k = 0; k < 4; k++)
				result[col * 4 + row] += left[k * 4 + row] * right[col * 4 + k];
		}
	memcpy(left, result, sizeof(result));
}

static void backend_draw_reset_commands(void) {
	backend_draw.vertex_count = backend_draw.pending_count = backend_draw.command_count = 0;
	backend_draw.index_count = backend_draw.pending_index_count = 0;
	backend_draw.in_begin = false;
	backend_draw.deform = 0;
	backend_draw.stan = false;
}

static void backend_defaults(void) {
	backend_draw_reset_commands();
	backend_draw.viewport_count = 0;
	backend_draw.matrix_mode = 0;
	backend_draw.matrix_top[0] = backend_draw.matrix_top[1] = 0;
	backend_matrix_identity(backend_draw.matrices[0][0]);
	backend_matrix_identity(backend_draw.matrices[1][0]);
	backend_draw.color[0] = backend_draw.color[1] = backend_draw.color[2] = backend_draw.color[3] = 1.0f;
	backend_draw.blend = BACKEND_BLEND_NORMAL;
	backend_draw.blend_top = 0;
	backend_draw.layer = 0;
	backend_draw.texturing = false;
	backend_draw.lighting_enabled = false;
	backend_draw.overlay_enabled = false;
	backend_draw.single_sample_draw = false;
	backend_draw.spyglass_enabled = false;
	backend_draw.light_pass_draw = false;
	backend_draw.light_source_draw = false;
	backend_draw.light_draw_filter = 0;
	memset(&backend_draw.lighting_uniforms, 0, sizeof(backend_draw.lighting_uniforms));
}

static void backend_layer(int layer) {
	backend_draw.layer = layer;
}

static void backend_viewport(float x, float y, float width, float height, bool origin_top_left) {
	if (!origin_top_left) {
		fprintf(stderr, "Bottom-left viewports are not supported by the SDL3 backend\n");
		exit(1);
	}
	size_t i;
	for (i = 0; i < backend_draw.viewport_count; i++)
		if (backend_draw.viewports[i].layer == backend_draw.layer)
			break;
	if (i == backend_draw.viewport_count) {
		backend_draw.viewports = backend_grow(backend_draw.viewports, &backend_draw.viewport_capacity,
											i + 1, sizeof(*backend_draw.viewports));
		backend_draw.viewport_count++;
	}
	backend_draw.viewports[i] = (backend_layer_viewport_t){
		.layer = backend_draw.layer,
		.viewport = {.x = x, .y = y, .w = width, .h = height, .min_depth = 0, .max_depth = 1},
	};
}

static void backend_projection(void) { backend_draw.matrix_mode = 1; }
static void backend_modelview(void) { backend_draw.matrix_mode = 0; }
static void backend_identity(void) { backend_matrix_identity(backend_matrix()); }
static void backend_load_matrix(const float *matrix) { memcpy(backend_matrix(), matrix, 16 * sizeof(float)); }
static void backend_get_matrix(float *matrix) { memcpy(matrix, backend_matrix(), 16 * sizeof(float)); }

static void backend_push_matrix(void) {
	int mode = backend_draw.matrix_mode;
	int top = backend_draw.matrix_top[mode];
	if (top == 31) {
		fprintf(stderr, "Backend matrix stack overflow\n");
		exit(1);
	}
	memcpy(backend_draw.matrices[mode][top + 1], backend_draw.matrices[mode][top], 16 * sizeof(float));
	backend_draw.matrix_top[mode]++;
}

static void backend_pop_matrix(void) {
	int mode = backend_draw.matrix_mode;
	if (!backend_draw.matrix_top[mode]) {
		fprintf(stderr, "Backend matrix stack underflow\n");
		exit(1);
	}
	backend_draw.matrix_top[mode]--;
}

static void backend_translate(float x, float y, float z) {
	float matrix[16];
	backend_matrix_identity(matrix);
	matrix[12] = x; matrix[13] = y; matrix[14] = z;
	backend_mult_matrix(matrix);
}

static void backend_scale(float x, float y, float z) {
	float matrix[16];
	backend_matrix_identity(matrix);
	matrix[0] = x; matrix[5] = y; matrix[10] = z;
	backend_mult_matrix(matrix);
}

static void backend_rotate(float angle, float x, float y, float z) {
	float length = sqrtf(x * x + y * y + z * z);
	if (length == 0)
		return;
	x /= length; y /= length; z /= length;
	float c = cosf(angle), s = sinf(angle), t = 1.0f - c;
	float matrix[16] = {
		t*x*x+c, t*x*y+s*z, t*x*z-s*y, 0,
		t*x*y-s*z, t*y*y+c, t*y*z+s*x, 0,
		t*x*z+s*y, t*y*z-s*x, t*z*z+c, 0,
		0, 0, 0, 1,
	};
	backend_mult_matrix(matrix);
}

static float backend_radians(float degrees) { return degrees * (3.14159265358979323846f / 180.0f); }

static void backend_ortho(float left, float right, float bottom, float top, float near_plane, float far_plane) {
	float matrix[16];
	backend_matrix_identity(matrix);
	matrix[0] = 2.0f / (right - left);
	matrix[5] = 2.0f / (top - bottom);
	matrix[10] = -2.0f / (far_plane - near_plane);
	matrix[12] = -(right + left) / (right - left);
	matrix[13] = -(top + bottom) / (top - bottom);
	matrix[14] = -(far_plane + near_plane) / (far_plane - near_plane);
	backend_mult_matrix(matrix);
}

static void backend_set_blend(backend_blend_t blend) { backend_draw.blend = blend; }

/* Stan overlay shader: 2 textures (colorMap + overlayMap), 1 vertex uniform block. */
static void backend_stan_configure(backend_texture_t overlay, const backend_stan_params_t *params) {
	backend_draw.stan_overlay = overlay.texture;
	memcpy(backend_draw.stan_uniforms, params, sizeof(backend_draw.stan_uniforms));
}

/* Tags the current draw as light-buffer content (drawn last, accumulated). */
static void backend_mark_light_source(bool enabled) { backend_draw.light_source_draw = enabled; }
static void backend_push_blend(void) {
	if (backend_draw.blend_top == 32) {
		fprintf(stderr, "Backend blend stack overflow\n");
		exit(1);
	}
	backend_draw.blend_stack[backend_draw.blend_top++] = backend_draw.blend;
}
static void backend_pop_blend(void) {
	if (!backend_draw.blend_top) {
		fprintf(stderr, "Backend blend stack underflow\n");
		exit(1);
	}
	backend_draw.blend = backend_draw.blend_stack[--backend_draw.blend_top];
}
static void backend_enable_texture(void) { backend_draw.texturing = true; }
static void backend_disable_texture(void) { backend_draw.texturing = false; }
static void backend_color4f(float r, float g, float b, float a) {
	backend_draw.color[0] = r; backend_draw.color[1] = g; backend_draw.color[2] = b; backend_draw.color[3] = a;
}
static void backend_color3f(float r, float g, float b) { backend_color4f(r, g, b, 1.0f); }
static void backend_color4b(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	backend_color4f(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}
static void backend_color3b(uint8_t r, uint8_t g, uint8_t b) { backend_color4b(r, g, b, 255); }

static void backend_begin(backend_primitive_t primitive) {
	if (backend_draw.in_begin) {
		fprintf(stderr, "Nested backend draw primitives\n");
		exit(1);
	}
	backend_draw.in_begin = true;
	backend_draw.primitive = primitive;
	backend_draw.pending_count = 0;
}
static void backend_begin_triangles(void) { backend_begin(BACKEND_TRIANGLES); }
static void backend_begin_triangle_strip(void) { backend_begin(BACKEND_TRIANGLE_STRIP); }
static void backend_begin_quads(void) { backend_begin(BACKEND_QUADS); }
static void backend_begin_line_strip(void) { backend_begin(BACKEND_LINE_STRIP); }

static void backend_vertex(float x, float y, float u, float v, const float *color) {
	if (!backend_draw.in_begin) {
		fprintf(stderr, "Backend vertex outside a primitive\n");
		exit(1);
	}
	backend_draw.pending = backend_grow(backend_draw.pending, &backend_draw.pending_capacity,
									   backend_draw.pending_count + 1, sizeof(*backend_draw.pending));
	backend_vertex_t *vertex = &backend_draw.pending[backend_draw.pending_count++];
	const float *model = backend_draw.matrices[0][backend_draw.matrix_top[0]];
	const float *projection = backend_draw.matrices[1][backend_draw.matrix_top[1]];
	float transformed[4];
	for (int i = 0; i < 4; i++)
		transformed[i] = model[i] * x + model[4 + i] * y + model[12 + i];
	for (int i = 0; i < 4; i++)
		vertex->position[i] = projection[i] * transformed[0] + projection[4+i] * transformed[1] +
							  projection[8+i] * transformed[2] + projection[12+i] * transformed[3];
	vertex->uv[0] = u; vertex->uv[1] = v;
	memcpy(vertex->color, color, sizeof(vertex->color));
}
static void backend_vertex2f(float x, float y) { backend_vertex(x, y, 0, 0, backend_draw.color); }
static void backend_vertex2f_uv2f(float x, float y, float u, float v) { backend_vertex(x, y, u, v, backend_draw.color); }
static void backend_vertex2f_uv2f_color4f(float x, float y, float u, float v, float r, float g, float b, float a) {
	float color[4] = {r, g, b, a};
	backend_vertex(x, y, u, v, color);
}
static void backend_vertex2f_uv2f_color4b(float x, float y, float u, float v, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	backend_vertex2f_uv2f_color4f(x, y, u, v, r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}
static void backend_stan_vertex(float x, float y, float u, float v) { backend_vertex2f_uv2f(x, y, u, v); }

/* The CPU already transforms positions into clip space, so the shader's
 * modelViewProj stays identity (set up by stan_begin). */
static void backend_stan_begin(void) {
	backend_begin(BACKEND_TRIANGLES);
	backend_draw.pending_index_count = 0;
	backend_draw.deform = 0;
	backend_draw.stan = true;
}

static void backend_end(void) {
	if (!backend_draw.in_begin) {
		fprintf(stderr, "Backend primitive ended without beginning\n");
		exit(1);
	}
	backend_draw.in_begin = false;
	size_t n = backend_draw.pending_count, count = 0;
	const bool indexed = backend_draw.deform && backend_draw.pending_index_count;
	switch (backend_draw.primitive) {
	case BACKEND_TRIANGLES: count = n - n % 3; break;
	case BACKEND_TRIANGLE_STRIP: count = n >= 3 ? (n - 2) * 3 : 0; break;
	case BACKEND_QUADS: count = (n / 4) * 6; break;
	case BACKEND_LINE_STRIP: count = n >= 2 ? (n - 1) * 2 : 0; break;
	}
	if (indexed)
		count = n;
	if (!count)
		return;
	if (backend_draw.vertex_count > UINT32_MAX || count > UINT32_MAX - backend_draw.vertex_count) {
		fprintf(stderr, "Too many backend vertices\n");
		exit(1);
	}
	backend_draw.vertices = backend_grow(backend_draw.vertices, &backend_draw.vertex_capacity,
										backend_draw.vertex_count + count, sizeof(*backend_draw.vertices));
	size_t first = backend_draw.vertex_count;
	backend_vertex_t *dst = backend_draw.vertices + first;
	backend_vertex_t *src = backend_draw.pending;
	if (backend_draw.primitive == BACKEND_TRIANGLES) {
		memcpy(dst, src, count * sizeof(*dst));
	} else if (backend_draw.primitive == BACKEND_TRIANGLE_STRIP) {
		for (size_t i = 0; i + 2 < n; i++) {
			*dst++ = src[i + (i & 1)];
			*dst++ = src[i + !(i & 1)];
			*dst++ = src[i + 2];
		}
	} else if (backend_draw.primitive == BACKEND_QUADS) {
		for (size_t i = 0; i + 3 < n; i += 4) {
			*dst++ = src[i]; *dst++ = src[i + 1]; *dst++ = src[i + 2];
			*dst++ = src[i]; *dst++ = src[i + 2]; *dst++ = src[i + 3];
		}
	} else {
		for (size_t i = 0; i + 1 < n; i++) {
			*dst++ = src[i]; *dst++ = src[i + 1];
		}
	}
	backend_draw.vertex_count += count;
	size_t index_first = backend_draw.index_count;
	if (indexed) {
		backend_draw.indices = backend_grow(backend_draw.indices, &backend_draw.index_capacity,
											backend_draw.index_count + backend_draw.pending_index_count, sizeof(*backend_draw.indices));
		memcpy(backend_draw.indices + backend_draw.index_count, backend_draw.pending_indices,
			   backend_draw.pending_index_count * sizeof(*backend_draw.indices));
		backend_draw.index_count += backend_draw.pending_index_count;
		count = backend_draw.pending_index_count;
	}
	SDL_GPUViewport viewport = {0};
	bool found = false;
	for (size_t i = 0; i < backend_draw.viewport_count; i++) {
		if (backend_draw.viewports[i].layer == backend_draw.layer) {
			viewport = backend_draw.viewports[i].viewport;
			found = true;
			break;
		}
	}
	if (!found) {
		fprintf(stderr, "No viewport set for backend layer %d\n", backend_draw.layer);
		exit(1);
	}
	SDL_GPUTexture *texture = backend_draw.texturing ? backend_bound_texture : backend_draw.white;
	SDL_GPUSampler *sampler = backend_draw.texturing ? backend_bound_sampler : backend_sampler;
	if (!texture || !sampler) {
		fprintf(stderr, "No texture or sampler bound for backend drawing\n");
		exit(1);
	}
	bool lines = backend_draw.primitive == BACKEND_LINE_STRIP;
	if (backend_draw.command_count && !backend_draw.deform && !backend_draw.stan) {
		backend_draw_command_t *previous = &backend_draw.commands[backend_draw.command_count - 1];
		if (previous->layer == backend_draw.layer && previous->first + previous->count == first &&
			previous->texture == texture && previous->sampler == sampler &&
			previous->blend == backend_draw.blend && previous->lines == lines && !previous->deform &&
			previous->stan == backend_draw.stan &&
			(!backend_draw.stan || previous->stan_overlay == backend_draw.stan_overlay) &&
			previous->light_source == backend_draw.light_source_draw &&
			previous->viewport.x == viewport.x && previous->viewport.y == viewport.y &&
			previous->viewport.w == viewport.w && previous->viewport.h == viewport.h) {
			previous->count += (Uint32)count;
			return;
		}
	}
	backend_draw.commands = backend_grow(backend_draw.commands, &backend_draw.command_capacity,
										backend_draw.command_count + 1, sizeof(*backend_draw.commands));
	backend_draw.commands[backend_draw.command_count++] = (backend_draw_command_t){
		.layer = backend_draw.layer, .first = (Uint32)first, .count = (Uint32)count,
		.index_first = (Uint32)index_first, .indexed = indexed,
		.viewport = viewport, .texture = texture, .sampler = sampler,
		.blend = backend_draw.blend, .lines = lines, .light_source = backend_draw.light_source_draw,
		.deform = backend_draw.deform, .stan = backend_draw.stan,
		.stan_overlay = backend_draw.stan_overlay,
	};
	if (backend_draw.deform)
		memcpy(backend_draw.commands[backend_draw.command_count - 1].deform_uniforms,
			   backend_draw.deform_uniforms, sizeof(backend_draw.deform_uniforms));
	if (backend_draw.stan)
		memcpy(backend_draw.commands[backend_draw.command_count - 1].stan_uniforms,
			   backend_draw.stan_uniforms, sizeof(backend_draw.stan_uniforms));
}

static void backend_stan_end(void) {
	backend_end();
	backend_draw.stan = false;
}

static void backend_matrix_multiply(float *out, const float *left, const float *right) {
	for (int col = 0; col < 4; col++)
		for (int row = 0; row < 4; row++) {
			out[col * 4 + row] = 0;
			for (int k = 0; k < 4; k++)
				out[col * 4 + row] += left[k * 4 + row] * right[col * 4 + k];
		}
}

/* NDC position of the current transform origin. The Stan pattern is anchored
 * there so it stays on the costume instead of swimming when the camera moves.
 * Vertices are already in clip space on this backend, but the anchor must use
 * the real model/projection matrices, matching the sokol backend. */
static void backend_stan_anchor(float out[2]) {
	const float *model = backend_draw.matrices[0][backend_draw.matrix_top[0]];
	const float *projection = backend_draw.matrices[1][backend_draw.matrix_top[1]];
	float mvp[16];
	backend_matrix_multiply(mvp, projection, model);
	float w = mvp[15];
	out[0] = w != 0.0f ? mvp[12] / w : 0.0f;
	out[1] = w != 0.0f ? mvp[13] / w : 0.0f;
}

// Deformed geometry keeps its model-space positions: the vertex shader applies the matrices.
// The vertex color slot carries the extra Foliage vertex attribute (fx1).
static void backend_deform_begin(backend_deform_kind_t kind, const float *data) {
	backend_begin(BACKEND_TRIANGLES);
	backend_draw.pending_index_count = 0;
	backend_draw.deform = 1 + kind;
	float *u = backend_draw.deform_uniforms;
	backend_matrix_multiply(u, backend_draw.matrices[1][backend_draw.matrix_top[1]],
							backend_draw.matrices[0][backend_draw.matrix_top[0]]);
	backend_matrix_identity(u + 16);
	memcpy(u + 32, backend_draw.color, 4 * sizeof(float));
	memcpy(u + 36, data, BACKEND_DEFORM_DATA_FLOATS * sizeof(float));
}

static void backend_deform_vertex(float x, float y, float u, float v, const float *fx1) {
	backend_draw.pending = backend_grow(backend_draw.pending, &backend_draw.pending_capacity,
									   backend_draw.pending_count + 1, sizeof(*backend_draw.pending));
	backend_vertex_t *vertex = &backend_draw.pending[backend_draw.pending_count++];
	*vertex = (backend_vertex_t){.position = {x, y, 0, 1}, .uv = {u, v}};
	memcpy(vertex->color, fx1, sizeof(vertex->color));
}

static void backend_deform_index(unsigned index) {
	backend_draw.pending_indices = backend_grow(backend_draw.pending_indices, &backend_draw.pending_index_capacity,
												backend_draw.pending_index_count + 1, sizeof(*backend_draw.pending_indices));
	backend_draw.pending_indices[backend_draw.pending_index_count++] = index;
}

static void backend_deform_end(void) {
	backend_end();
	backend_draw.deform = 0;
}

static SDL_GPUShader *backend_sdl3_make_shader_code(bool vertex, int kind) {
	SDL_GPUShaderFormat supported = SDL_GetGPUShaderFormats(backend_device);
	SDL_GPUShaderFormat format;
	const unsigned char *code;
	size_t size;
	const char *entrypoint = "main";
#define BACKEND_SHADER_CHOICE(kind_, suffix) \
	(kind_ == 1 ? (code = backend_foliage_vert_##suffix.data, size = sizeof(backend_foliage_vert_##suffix.data)) : \
	 kind_ == 2 ? (code = backend_writhing_vert_##suffix.data, size = sizeof(backend_writhing_vert_##suffix.data)) : \
	 kind_ == 3 ? (code = backend_lighting_vert_##suffix.data, size = sizeof(backend_lighting_vert_##suffix.data)) : \
	 kind_ == 4 ? (code = backend_lighting_frag_##suffix.data, size = sizeof(backend_lighting_frag_##suffix.data)) : \
	 kind_ == 5 ? (code = backend_stan_vert_##suffix.data, size = sizeof(backend_stan_vert_##suffix.data)) : \
	 kind_ == 6 ? (code = backend_stan_frag_##suffix.data, size = sizeof(backend_stan_frag_##suffix.data)) : \
	 kind_ == 7 ? (code = backend_spyglass_vert_##suffix.data, size = sizeof(backend_spyglass_vert_##suffix.data)) : \
	 kind_ == 8 ? (code = backend_spyglass_frag_##suffix.data, size = sizeof(backend_spyglass_frag_##suffix.data)) : \
	 kind_ == 9 ? (code = backend_overlay_vert_##suffix.data, size = sizeof(backend_overlay_vert_##suffix.data)) : \
	 kind_ == 10 ? (code = backend_overlay_frag_##suffix.data, size = sizeof(backend_overlay_frag_##suffix.data)) : \
	 vertex ? (code = backend_vert_##suffix.data, size = sizeof(backend_vert_##suffix.data)) : \
			  (code = backend_frag_##suffix.data, size = sizeof(backend_frag_##suffix.data)))
	if (supported & SDL_GPU_SHADERFORMAT_MSL) {
		format = SDL_GPU_SHADERFORMAT_MSL;
		BACKEND_SHADER_CHOICE(kind, msl);
		entrypoint = "main0";
	} else if (supported & SDL_GPU_SHADERFORMAT_SPIRV) {
		format = SDL_GPU_SHADERFORMAT_SPIRV;
		BACKEND_SHADER_CHOICE(kind, spirv);
	} else if (supported & SDL_GPU_SHADERFORMAT_DXIL) {
		format = SDL_GPU_SHADERFORMAT_DXIL;
		BACKEND_SHADER_CHOICE(kind, dxil);
	} else {
		fprintf(stderr, "SDL GPU device does not support an available shader format\n");
		exit(1);
	}
#undef BACKEND_SHADER_CHOICE
	SDL_GPUShader *shader = SDL_CreateGPUShader(backend_device, &(SDL_GPUShaderCreateInfo){
		.code = code, .code_size = size, .entrypoint = entrypoint, .format = format,
		.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT,
		.num_samplers = kind == 8 ? 3 : (kind == 4 || kind == 6 || kind == 10) ? 2 : (vertex ? 0 : 1),
		.num_uniform_buffers = (kind == 3 || kind == 4 || kind == 1 || kind == 2 || kind == 5 ||
							    kind == 7 || kind == 8 || kind == 9) ? 1 : 0,
	});
	if (!shader)
		backend_sdl_fail("Failed to create SDL GPU shader", NULL);
	return shader;
}

static SDL_GPUShader *backend_sdl3_make_shader(bool vertex) {
	return backend_sdl3_make_shader_code(vertex, 0);
}

static SDL_GPUColorTargetBlendState backend_make_blend_state(backend_blend_t blend) {
	/* Only Add is special: Multiply and Screen use normal alpha blending, matching
	 * the established rendering behavior of the game. */
	if (blend == BACKEND_BLEND_ADD) {
		return (SDL_GPUColorTargetBlendState){
			.enable_blend = true,
			.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
			.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
			.color_blend_op = SDL_GPU_BLENDOP_ADD,
			.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
			.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
			.alpha_blend_op = SDL_GPU_BLENDOP_ADD,
		};
	}
	return (SDL_GPUColorTargetBlendState){
		.enable_blend = true,
		.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
		.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
		.color_blend_op = SDL_GPU_BLENDOP_ADD,
		.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
		.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
		.alpha_blend_op = SDL_GPU_BLENDOP_ADD,
	};
}

static void backend_blend_init(void) {
	SDL_GPUShader *vertex = backend_sdl3_make_shader(true);
	SDL_GPUShader *fragment = backend_sdl3_make_shader(false);
	SDL_GPUVertexBufferDescription buffer = {
		.slot = 0, .pitch = sizeof(backend_vertex_t), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
	};
	SDL_GPUVertexAttribute attributes[] = {
		{.location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, .offset = offsetof(backend_vertex_t, position)},
		{.location = 1, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(backend_vertex_t, uv)},
		{.location = 2, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, .offset = offsetof(backend_vertex_t, color)},
	};
	for (int blend = 0; blend < 4; blend++) {
		SDL_GPUColorTargetDescription target = {
			.format = backend_render_format,
			.blend_state = backend_make_blend_state((backend_blend_t)blend),
		};
		for (int lines = 0; lines < 2; lines++) {
			SDL_GPUGraphicsPipelineCreateInfo info = {
				.vertex_shader = vertex, .fragment_shader = fragment,
				.vertex_input_state = {.vertex_buffer_descriptions = &buffer, .num_vertex_buffers = 1,
									   .vertex_attributes = attributes, .num_vertex_attributes = 3},
				.primitive_type = lines ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
				.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
									 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
				.multisample_state = {.sample_count = backend_sample_count},
				.target_info = {.color_target_descriptions = &target, .num_color_targets = 1},
			};
			backend_draw.pipelines[blend][lines] = SDL_CreateGPUGraphicsPipeline(backend_device, &info);
			if (!backend_draw.pipelines[blend][lines])
				backend_sdl_fail("Failed to create SDL GPU draw pipeline", NULL);
			info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
			backend_draw.pipelines_1x[blend][lines] = SDL_CreateGPUGraphicsPipeline(backend_device, &info);
			if (!backend_draw.pipelines_1x[blend][lines])
				backend_sdl_fail("Failed to create SDL GPU single-sample draw pipeline", NULL);
		}
		for (int deform = 0; deform < 2; deform++) {
			SDL_GPUShader *deform_vertex = backend_sdl3_make_shader_code(true, 1 + deform);
			SDL_GPUGraphicsPipelineCreateInfo info = {
				.vertex_shader = deform_vertex, .fragment_shader = fragment,
				.vertex_input_state = {.vertex_buffer_descriptions = &buffer, .num_vertex_buffers = 1,
									   .vertex_attributes = attributes, .num_vertex_attributes = 3},
				.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
				.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
									 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
				.multisample_state = {.sample_count = backend_sample_count},
				.target_info = {.color_target_descriptions = &target, .num_color_targets = 1},
			};
			backend_draw.deform_pipelines[deform][blend] = SDL_CreateGPUGraphicsPipeline(backend_device, &info);
			SDL_ReleaseGPUShader(backend_device, deform_vertex);
			if (!backend_draw.deform_pipelines[deform][blend])
				backend_sdl_fail("Failed to create SDL GPU deform pipeline", NULL);
		}

		/* Stan shader: two fragment samplers (colorMap + overlayMap), vertex uniform block. */
		SDL_GPUShader *stan_vertex = backend_sdl3_make_shader_code(true, 5);
		SDL_GPUShader *stan_fragment = backend_sdl3_make_shader_code(false, 6);
		backend_draw.stan_pipelines[blend] = SDL_CreateGPUGraphicsPipeline(backend_device, &(SDL_GPUGraphicsPipelineCreateInfo){
			.vertex_shader = stan_vertex, .fragment_shader = stan_fragment,
			.vertex_input_state = {.vertex_buffer_descriptions = &buffer, .num_vertex_buffers = 1,
								   .vertex_attributes = attributes, .num_vertex_attributes = 3},
			.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
			.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
								 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
			.multisample_state = {.sample_count = backend_sample_count},
			.target_info = {.color_target_descriptions = &target, .num_color_targets = 1},
		});
		SDL_ReleaseGPUShader(backend_device, stan_vertex);
		SDL_ReleaseGPUShader(backend_device, stan_fragment);
		if (!backend_draw.stan_pipelines[blend])
			backend_sdl_fail("Failed to create SDL GPU Stan pipeline", NULL);
	}

	if (backend_light_format_supported) {
		/* Light pass renders into the (HDR) light target: pipelines must match its format. */
		for (int blend = 0; blend < 4; blend++) {
			SDL_GPUColorTargetDescription target = {
				.format = backend_light_format,
				.blend_state = backend_make_blend_state((backend_blend_t)blend),
			};
			for (int lines = 0; lines < 2; lines++) {
				backend_draw.light_pipelines[blend][lines] = SDL_CreateGPUGraphicsPipeline(backend_device, &(SDL_GPUGraphicsPipelineCreateInfo){
					.vertex_shader = vertex, .fragment_shader = fragment,
					.vertex_input_state = {.vertex_buffer_descriptions = &buffer, .num_vertex_buffers = 1,
										   .vertex_attributes = attributes, .num_vertex_attributes = 3},
					.primitive_type = lines ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
					.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
										 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
					.multisample_state = {.sample_count = SDL_GPU_SAMPLECOUNT_1},
					.target_info = {.color_target_descriptions = &target, .num_color_targets = 1},
				});
				if (!backend_draw.light_pipelines[blend][lines])
					backend_sdl_fail("Failed to create SDL GPU light pipeline", NULL);
			}
			for (int deform = 0; deform < 2; deform++) {
				SDL_GPUShader *deform_vertex = backend_sdl3_make_shader_code(true, 1 + deform);
				backend_draw.light_deform_pipelines[deform][blend] = SDL_CreateGPUGraphicsPipeline(backend_device, &(SDL_GPUGraphicsPipelineCreateInfo){
					.vertex_shader = deform_vertex, .fragment_shader = fragment,
					.vertex_input_state = {.vertex_buffer_descriptions = &buffer, .num_vertex_buffers = 1,
										   .vertex_attributes = attributes, .num_vertex_attributes = 3},
					.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
					.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
										 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
					.multisample_state = {.sample_count = SDL_GPU_SAMPLECOUNT_1},
					.target_info = {.color_target_descriptions = &target, .num_color_targets = 1},
				});
				SDL_ReleaseGPUShader(backend_device, deform_vertex);
				if (!backend_draw.light_deform_pipelines[deform][blend])
					backend_sdl_fail("Failed to create SDL GPU light deform pipeline", NULL);
			}
		}
	}

	/* Post-process lighting pipeline (fullscreen quad, 2 textures, no blending). */
	SDL_GPUShader *lighting_vert = backend_sdl3_make_shader_code(true, 3);
	SDL_GPUShader *lighting_frag = backend_sdl3_make_shader_code(false, 4);
	SDL_GPUVertexBufferDescription lighting_buffer = {
		.slot = 0, .pitch = sizeof(backend_lighting_vertex_t), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
	};
	SDL_GPUVertexAttribute lighting_attributes[] = {
		{.location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(backend_lighting_vertex_t, position)},
		{.location = 1, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(backend_lighting_vertex_t, uv)},
	};
	SDL_GPUColorTargetDescription lighting_target = {.format = backend_render_format};
	backend_draw.lighting_pipeline = SDL_CreateGPUGraphicsPipeline(backend_device, &(SDL_GPUGraphicsPipelineCreateInfo){
		.vertex_shader = lighting_vert,
		.fragment_shader = lighting_frag,
		.vertex_input_state = {.vertex_buffer_descriptions = &lighting_buffer, .num_vertex_buffers = 1,
							   .vertex_attributes = lighting_attributes, .num_vertex_attributes = 2},
		.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
							 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
		.multisample_state = {.sample_count = SDL_GPU_SAMPLECOUNT_1},
		.target_info = {.color_target_descriptions = &lighting_target, .num_color_targets = 1},
	});
	SDL_ReleaseGPUShader(backend_device, lighting_vert);
	SDL_ReleaseGPUShader(backend_device, lighting_frag);
	if (!backend_draw.lighting_pipeline)
		backend_sdl_fail("Failed to create SDL GPU lighting pipeline", NULL);

	/* Post-process overlay merge pipeline (fullscreen quad, 2 textures, no blending). */
	SDL_GPUShader *overlay_vert = backend_sdl3_make_shader_code(true, 9);
	SDL_GPUShader *overlay_frag = backend_sdl3_make_shader_code(false, 10);
	backend_draw.overlay_pipeline = SDL_CreateGPUGraphicsPipeline(backend_device, &(SDL_GPUGraphicsPipelineCreateInfo){
		.vertex_shader = overlay_vert,
		.fragment_shader = overlay_frag,
		.vertex_input_state = {.vertex_buffer_descriptions = &lighting_buffer, .num_vertex_buffers = 1,
							   .vertex_attributes = lighting_attributes, .num_vertex_attributes = 2},
		.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
							 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
		.multisample_state = {.sample_count = SDL_GPU_SAMPLECOUNT_1},
		.target_info = {.color_target_descriptions = &lighting_target, .num_color_targets = 1},
	});
	SDL_ReleaseGPUShader(backend_device, overlay_vert);
	SDL_ReleaseGPUShader(backend_device, overlay_frag);
	if (!backend_draw.overlay_pipeline)
		backend_sdl_fail("Failed to create SDL GPU overlay pipeline", NULL);

	SDL_GPUShader *spyglass_vert = backend_sdl3_make_shader_code(true, 7);
	SDL_GPUShader *spyglass_frag = backend_sdl3_make_shader_code(false, 8);
	backend_draw.spyglass_pipeline = SDL_CreateGPUGraphicsPipeline(backend_device, &(SDL_GPUGraphicsPipelineCreateInfo){
		.vertex_shader = spyglass_vert,
		.fragment_shader = spyglass_frag,
		.vertex_input_state = {.vertex_buffer_descriptions = &lighting_buffer, .num_vertex_buffers = 1,
							   .vertex_attributes = lighting_attributes, .num_vertex_attributes = 2},
		.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		.rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE,
							 .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE, .enable_depth_clip = true},
		.multisample_state = {.sample_count = SDL_GPU_SAMPLECOUNT_1},
		.target_info = {.color_target_descriptions = &lighting_target, .num_color_targets = 1},
	});
	SDL_ReleaseGPUShader(backend_device, spyglass_vert);
	SDL_ReleaseGPUShader(backend_device, spyglass_frag);
	if (!backend_draw.spyglass_pipeline)
		backend_sdl_fail("Failed to create SDL GPU spyglass pipeline", NULL);
	backend_draw.postprocess_sampler = SDL_CreateGPUSampler(backend_device, &(SDL_GPUSamplerCreateInfo){
		.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR,
		.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
		.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
	});
	if (!backend_draw.postprocess_sampler)
		backend_sdl_fail("Failed to create SDL GPU postprocess sampler", NULL);
	backend_draw.spyglass_sampler = SDL_CreateGPUSampler(backend_device, &(SDL_GPUSamplerCreateInfo){
		.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR,
		.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
		.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
		.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
		.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
	});
	if (!backend_draw.spyglass_sampler)
		backend_sdl_fail("Failed to create SDL GPU spyglass sampler", NULL);

	/* Static fullscreen quad for postprocess lighting (avoid copy pass during active render pass). */
	{
		backend_lighting_vertex_t vertices[6] = {
			{{-1.0f, -1.0f}, {0.0f, 1.0f}},
			{{ 1.0f, -1.0f}, {1.0f, 1.0f}},
			{{ 1.0f,  1.0f}, {1.0f, 0.0f}},
			{{-1.0f, -1.0f}, {0.0f, 1.0f}},
			{{ 1.0f,  1.0f}, {1.0f, 0.0f}},
			{{-1.0f,  1.0f}, {0.0f, 0.0f}},
		};
		SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
			.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (Uint32)sizeof(vertices),
		});
		backend_draw.lighting_vertex_buffer = SDL_CreateGPUBuffer(backend_device, &(SDL_GPUBufferCreateInfo){
			.usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = (Uint32)sizeof(vertices),
		});
		if (!transfer || !backend_draw.lighting_vertex_buffer)
			backend_sdl_fail("Failed to create SDL GPU lighting quad buffer", NULL);
		void *mapped = SDL_MapGPUTransferBuffer(backend_device, transfer, false);
		if (!mapped)
			backend_sdl_fail("Failed to map SDL GPU lighting quad buffer", NULL);
		memcpy(mapped, vertices, sizeof(vertices));
		SDL_UnmapGPUTransferBuffer(backend_device, transfer);
		SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(backend_device);
		SDL_GPUCopyPass *copy = commands ? SDL_BeginGPUCopyPass(commands) : NULL;
		if (!commands || !copy)
			backend_sdl_fail("Failed to upload SDL GPU lighting quad", NULL);
		SDL_UploadToGPUBuffer(copy, &(SDL_GPUTransferBufferLocation){.transfer_buffer = transfer},
							  &(SDL_GPUBufferRegion){.buffer = backend_draw.lighting_vertex_buffer, .size = (Uint32)sizeof(vertices)}, false);
		SDL_EndGPUCopyPass(copy);
		if (!SDL_SubmitGPUCommandBuffer(commands))
			backend_sdl_fail("Failed to submit SDL GPU lighting quad upload", NULL);
		SDL_ReleaseGPUTransferBuffer(backend_device, transfer);
	}

	SDL_ReleaseGPUShader(backend_device, vertex);
	SDL_ReleaseGPUShader(backend_device, fragment);
	uint8_t white[] = {255, 255, 255, 255};
	backend_mip_t pixels = {.data = white, .size = sizeof(white)};
	backend_draw.white = backend_texture_create(1, 1, 1, BACKEND_PIXELFORMAT_RGBA8, &pixels, "white").texture;
}

static void backend_sdl3_upload_buffer(SDL_GPUCommandBuffer *commands, SDL_GPUBufferUsageFlags usage,
									   SDL_GPUBuffer **buffer, SDL_GPUTransferBuffer **transfer, Uint32 *capacity_ptr,
									   const void *data, Uint32 size) {
	if (*capacity_ptr < size) {
		Uint32 capacity = *capacity_ptr ? *capacity_ptr : 4096;
		while (capacity < size) {
			if (capacity > UINT32_MAX / 2) {
				capacity = size;
				break;
			}
			capacity *= 2;
		}
		if (*buffer)
			SDL_ReleaseGPUBuffer(backend_device, *buffer);
		if (*transfer)
			SDL_ReleaseGPUTransferBuffer(backend_device, *transfer);
		*buffer = SDL_CreateGPUBuffer(backend_device, &(SDL_GPUBufferCreateInfo){.usage = usage, .size = capacity});
		*transfer = SDL_CreateGPUTransferBuffer(backend_device, &(SDL_GPUTransferBufferCreateInfo){
			.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = capacity,
		});
		if (!*buffer || !*transfer)
			backend_sdl_fail("Failed to create SDL GPU buffers", NULL);
		*capacity_ptr = capacity;
	}
	void *mapped = SDL_MapGPUTransferBuffer(backend_device, *transfer, true);
	if (!mapped)
		backend_sdl_fail("Failed to map SDL GPU buffer", NULL);
	memcpy(mapped, data, size);
	SDL_UnmapGPUTransferBuffer(backend_device, *transfer);
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
	if (!copy)
		backend_sdl_fail("Failed to begin SDL GPU upload", NULL);
	SDL_UploadToGPUBuffer(copy, &(SDL_GPUTransferBufferLocation){.transfer_buffer = *transfer},
						  &(SDL_GPUBufferRegion){.buffer = *buffer, .size = size}, true);
	SDL_EndGPUCopyPass(copy);
}

static void backend_sdl3_upload(SDL_GPUCommandBuffer *commands) {
	if (!backend_draw.vertex_count)
		return;
	if (backend_draw.vertex_count > UINT32_MAX / sizeof(backend_vertex_t)) {
		fprintf(stderr, "Backend vertex buffer is too large\n");
		exit(1);
	}
	backend_sdl3_upload_buffer(commands, SDL_GPU_BUFFERUSAGE_VERTEX, &backend_draw.vertex_buffer, &backend_draw.transfer,
							   &backend_draw.buffer_capacity, backend_draw.vertices,
							   (Uint32)(backend_draw.vertex_count * sizeof(backend_vertex_t)));
	if (backend_draw.index_count)
		backend_sdl3_upload_buffer(commands, SDL_GPU_BUFFERUSAGE_INDEX, &backend_draw.index_buffer, &backend_draw.index_transfer,
								   &backend_draw.index_buffer_capacity, backend_draw.indices,
								   (Uint32)(backend_draw.index_count * sizeof(Uint32)));
}

static void backend_sdl3_draw_layer(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, int layer) {
	if (!backend_draw.vertex_count)
		return;
	SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){.buffer = backend_draw.vertex_buffer}, 1);
	const bool light_pass = backend_draw.light_pass_draw && backend_draw.light_pipelines[0][0];
	for (size_t i = 0; i < backend_draw.command_count; i++) {
		const backend_draw_command_t *command = &backend_draw.commands[i];
		if (command->layer != layer)
			continue;
		if (light_pass) {
			/* Draw room light content first, then spine "#light" sources on top. */
			if (backend_draw.light_draw_filter == 1 && command->light_source)
				continue;
			if (backend_draw.light_draw_filter == 2 && !command->light_source)
				continue;
		}
		SDL_SetGPUViewport(pass, &command->viewport);
		/* Light sources accumulate additively over the room light content. */
		backend_blend_t blend = (light_pass && command->light_source) ? BACKEND_BLEND_ADD : command->blend;
		if (command->stan && backend_draw.stan_pipelines[blend]) {
			SDL_BindGPUGraphicsPipeline(pass, backend_draw.stan_pipelines[blend]);
			SDL_PushGPUVertexUniformData(commands, 0, command->stan_uniforms, sizeof(command->stan_uniforms));
			SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){
				{.texture = command->texture, .sampler = command->sampler},
				{.texture = command->stan_overlay ? command->stan_overlay : backend_draw.white,
				 .sampler = backend_sampler},
			}, 2);
		} else if (command->deform) {
			SDL_GPUGraphicsPipeline *pipeline = light_pass
				? backend_draw.light_deform_pipelines[command->deform - 1][blend]
				: backend_draw.deform_pipelines[command->deform - 1][blend];
			SDL_BindGPUGraphicsPipeline(pass, pipeline);
			SDL_PushGPUVertexUniformData(commands, 0, command->deform_uniforms, sizeof(command->deform_uniforms));
			SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){
				.texture = command->texture, .sampler = command->sampler,
			}, 1);
		} else {
			/* Effect/final targets are single-sample: use the 1x pipeline variants
			 * there (the distortion layer -2 quad is plain textured geometry). */
			SDL_GPUGraphicsPipeline *pipeline = light_pass
				? backend_draw.light_pipelines[blend][command->lines ? 1 : 0]
				: (backend_draw.single_sample_draw && backend_draw.pipelines_1x[blend][command->lines ? 1 : 0]
					   ? backend_draw.pipelines_1x[blend][command->lines ? 1 : 0]
					   : backend_draw.pipelines[blend][command->lines ? 1 : 0]);
			SDL_BindGPUGraphicsPipeline(pass, pipeline);
			SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){
				.texture = command->texture, .sampler = command->sampler,
			}, 1);
		}
		if (command->indexed) {
			SDL_BindGPUIndexBuffer(pass, &(SDL_GPUBufferBinding){.buffer = backend_draw.index_buffer}, SDL_GPU_INDEXELEMENTSIZE_32BIT);
			SDL_DrawGPUIndexedPrimitives(pass, command->count, 1, command->index_first, (Sint32)command->first, 0);
		} else {
			SDL_DrawGPUPrimitives(pass, command->count, 1, command->first, 0);
		}
	}
}

static void backend_sdl3_draw_spyglass(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass,
									   SDL_GPUTexture *color_map,
									   const backend_spyglass_params_t *params,
									   SDL_GPUTexture *normal_map, SDL_GPUTexture *overlay_map,
									   const SDL_GPUViewport *viewport) {
	if (!backend_draw.spyglass_pipeline || !color_map || !backend_draw.lighting_vertex_buffer)
		return;
	if (!normal_map)
		normal_map = backend_draw.white;
	if (!overlay_map)
		overlay_map = backend_draw.white;

	backend_spyglass_vertex_uniforms_t vertex = {0};
	vertex.model_view_proj[0] = vertex.model_view_proj[5] =
		vertex.model_view_proj[10] = vertex.model_view_proj[15] = 1.0f;
	vertex.aspect_ratio[0] = 16.0f / 9.0f;
	vertex.aspect_ratio[1] = 9.0f / 16.0f;
	vertex.iris_origin[0] = params->iris_origin[0];
	vertex.iris_origin[1] = params->iris_origin[1];
	float radius = params->iris_radius > 0.0f ? params->iris_radius : 0.0001f;
	vertex.iris_radius[0] = radius;
	vertex.iris_radius[1] = 1.0f / radius;
	backend_spyglass_fragment_uniforms_t fragment = {0};
	fragment.distortion = params->distortion;
	memcpy(fragment.iris_color, params->iris_color, sizeof(fragment.iris_color));
	memcpy(fragment.overlay_color, params->overlay_color, sizeof(fragment.overlay_color));

	SDL_SetGPUViewport(pass, viewport);
	SDL_BindGPUGraphicsPipeline(pass, backend_draw.spyglass_pipeline);
	SDL_PushGPUVertexUniformData(commands, 0, &vertex, sizeof(vertex));
	SDL_PushGPUFragmentUniformData(commands, 0, &fragment, sizeof(fragment));
	SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){.buffer = backend_draw.lighting_vertex_buffer}, 1);
	/* Slot order follows the shader bindings (normalMap, colorMap, overlayMap);
	 * see backend_sdl3_spyglass.frag.glsl. */
	SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){
		{.texture = normal_map, .sampler = backend_draw.spyglass_sampler},
		{.texture = color_map, .sampler = backend_draw.postprocess_sampler},
		{.texture = overlay_map, .sampler = backend_draw.spyglass_sampler},
	}, 3);
	SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
}

static void backend_sdl3_draw_lighting(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass,
									   SDL_GPUTexture *color_map, SDL_GPUTexture *light_map,
									   const backend_lighting_uniforms_t *uniforms,
									   const SDL_GPUViewport *viewport) {
	if (!backend_draw.lighting_pipeline || !color_map || !backend_draw.lighting_vertex_buffer)
		return;
	if (!light_map)
		light_map = backend_draw.white;

	float mvp[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
	SDL_SetGPUViewport(pass, viewport);
	SDL_BindGPUGraphicsPipeline(pass, backend_draw.lighting_pipeline);
	SDL_PushGPUVertexUniformData(commands, 0, mvp, sizeof(mvp));
	SDL_PushGPUFragmentUniformData(commands, 0, uniforms, sizeof(*uniforms));
	SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){.buffer = backend_draw.lighting_vertex_buffer}, 1);
	SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){
		{.texture = color_map, .sampler = backend_draw.postprocess_sampler},
		{.texture = light_map, .sampler = backend_draw.postprocess_sampler},
	}, 2);
	SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
}

static void backend_sdl3_draw_overlay(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass,
									  SDL_GPUTexture *base_map, SDL_GPUTexture *overlay_map,
									  const SDL_GPUViewport *viewport) {
	if (!backend_draw.overlay_pipeline || !base_map || !backend_draw.lighting_vertex_buffer)
		return;
	if (!overlay_map)
		overlay_map = backend_draw.white;

	float mvp[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
	SDL_SetGPUViewport(pass, viewport);
	SDL_BindGPUGraphicsPipeline(pass, backend_draw.overlay_pipeline);
	SDL_PushGPUVertexUniformData(commands, 0, mvp, sizeof(mvp));
	SDL_BindGPUVertexBuffers(pass, 0, &(SDL_GPUBufferBinding){.buffer = backend_draw.lighting_vertex_buffer}, 1);
	SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){
		{.texture = base_map, .sampler = backend_draw.postprocess_sampler},
		{.texture = overlay_map, .sampler = backend_draw.postprocess_sampler},
	}, 2);
	SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
}

static void backend_sdl3_retire_texture(SDL_GPUTexture *texture) {
	if (!texture)
		return;
	backend_draw.retired_textures = backend_grow(backend_draw.retired_textures, &backend_draw.retired_capacity,
												 backend_draw.retired_count + 1, sizeof(*backend_draw.retired_textures));
	backend_draw.retired_textures[backend_draw.retired_count++] = texture;
}

static void backend_sdl3_release_retired_textures(void) {
	for (size_t i = 0; i < backend_draw.retired_count; i++)
		SDL_ReleaseGPUTexture(backend_device, backend_draw.retired_textures[i]);
	backend_draw.retired_count = 0;
}

static void backend_sdl3_draw_shutdown(void) {
	for (int blend = 0; blend < 4; blend++) {
		for (int lines = 0; lines < 2; lines++) {
			if (backend_draw.pipelines[blend][lines])
				SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.pipelines[blend][lines]);
			if (backend_draw.pipelines_1x[blend][lines])
				SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.pipelines_1x[blend][lines]);
			if (backend_draw.light_pipelines[blend][lines])
				SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.light_pipelines[blend][lines]);
		}
		for (int deform = 0; deform < 2; deform++)
			if (backend_draw.light_deform_pipelines[deform][blend])
				SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.light_deform_pipelines[deform][blend]);
		if (backend_draw.stan_pipelines[blend])
			SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.stan_pipelines[blend]);
	}
	if (backend_draw.white) SDL_ReleaseGPUTexture(backend_device, backend_draw.white);
	if (backend_draw.vertex_buffer) SDL_ReleaseGPUBuffer(backend_device, backend_draw.vertex_buffer);
	if (backend_draw.transfer) SDL_ReleaseGPUTransferBuffer(backend_device, backend_draw.transfer);
	if (backend_draw.index_buffer) SDL_ReleaseGPUBuffer(backend_device, backend_draw.index_buffer);
	if (backend_draw.index_transfer) SDL_ReleaseGPUTransferBuffer(backend_device, backend_draw.index_transfer);
	if (backend_draw.lighting_vertex_buffer) SDL_ReleaseGPUBuffer(backend_device, backend_draw.lighting_vertex_buffer);
	if (backend_draw.postprocess_sampler) SDL_ReleaseGPUSampler(backend_device, backend_draw.postprocess_sampler);
	if (backend_draw.spyglass_sampler) SDL_ReleaseGPUSampler(backend_device, backend_draw.spyglass_sampler);
	if (backend_draw.lighting_pipeline) SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.lighting_pipeline);
	if (backend_draw.overlay_pipeline) SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.overlay_pipeline);
	if (backend_draw.spyglass_pipeline) SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.spyglass_pipeline);
	free(backend_draw.indices);
	free(backend_draw.pending_indices);
	free(backend_draw.vertices);
	free(backend_draw.pending);
	free(backend_draw.commands);
	free(backend_draw.viewports);
	for (int deform = 0; deform < 2; deform++)
		for (int blend = 0; blend < 4; blend++)
			if (backend_draw.deform_pipelines[deform][blend])
				SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.deform_pipelines[deform][blend]);
	backend_sdl3_release_retired_textures();
	free(backend_draw.retired_textures);
	memset(&backend_draw, 0, sizeof(backend_draw));
}

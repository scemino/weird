#include <math.h>
#include "backend_sdl3_shaders.h"

// modelViewProj, textureMatrix, color, then BACKEND_DEFORM_DATA_FLOATS shader constants
#define BACKEND_DEFORM_UNIFORM_FLOATS (16 + 16 + 4 + BACKEND_DEFORM_DATA_FLOATS)

typedef struct backend_vertex_t {
	float position[4];
	float uv[2];
	float color[4];
} backend_vertex_t;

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
	int deform;
	float deform_uniforms[BACKEND_DEFORM_UNIFORM_FLOATS];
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
	backend_primitive_t primitive;
	SDL_GPUBuffer *vertex_buffer;
	SDL_GPUTransferBuffer *transfer;
	Uint32 buffer_capacity;
	SDL_GPUGraphicsPipeline *pipelines[3][2];
	SDL_GPUGraphicsPipeline *deform_pipelines[2][3];
	int deform;
	float deform_uniforms[BACKEND_DEFORM_UNIFORM_FLOATS];
	SDL_GPUTexture *white;
} backend_draw;
static SDL_GPUTextureFormat backend_render_format;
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

static void backend_defaults(void) {
	backend_draw.vertex_count = backend_draw.pending_count = backend_draw.command_count = 0;
	backend_draw.index_count = backend_draw.pending_index_count = 0;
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
	backend_draw.in_begin = false;
	backend_draw.deform = 0;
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

static void backend_ortho(float left, float right, float bottom, float top, float near, float far) {
	float matrix[16];
	backend_matrix_identity(matrix);
	matrix[0] = 2.0f / (right - left);
	matrix[5] = 2.0f / (top - bottom);
	matrix[10] = -2.0f / (far - near);
	matrix[12] = -(right + left) / (right - left);
	matrix[13] = -(top + bottom) / (top - bottom);
	matrix[14] = -(far + near) / (far - near);
	backend_mult_matrix(matrix);
}

static void backend_set_blend(backend_blend_t blend) { backend_draw.blend = blend; }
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
	if (backend_draw.command_count && !backend_draw.deform) {
		backend_draw_command_t *previous = &backend_draw.commands[backend_draw.command_count - 1];
		if (previous->layer == backend_draw.layer && previous->first + previous->count == first &&
			previous->texture == texture && previous->sampler == sampler &&
			previous->blend == backend_draw.blend && previous->lines == lines && !previous->deform &&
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
		.blend = backend_draw.blend, .lines = lines, .deform = backend_draw.deform,
	};
	if (backend_draw.deform)
		memcpy(backend_draw.commands[backend_draw.command_count - 1].deform_uniforms,
			   backend_draw.deform_uniforms, sizeof(backend_draw.deform_uniforms));
}

static void backend_matrix_multiply(float *out, const float *left, const float *right) {
	for (int col = 0; col < 4; col++)
		for (int row = 0; row < 4; row++) {
			out[col * 4 + row] = 0;
			for (int k = 0; k < 4; k++)
				out[col * 4 + row] += left[k * 4 + row] * right[col * 4 + k];
		}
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
		.num_samplers = vertex ? 0 : 1,
		.num_uniform_buffers = kind ? 1 : 0,
	});
	if (!shader)
		backend_sdl_fail("Failed to create SDL GPU shader", NULL);
	return shader;
}

static SDL_GPUShader *backend_sdl3_make_shader(bool vertex) {
	return backend_sdl3_make_shader_code(vertex, 0);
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
	for (int blend = 0; blend < 3; blend++) {
		SDL_GPUColorTargetDescription target = {
			.format = backend_render_format,
			.blend_state = {
				.enable_blend = true,
				.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
				.dst_color_blendfactor = blend == BACKEND_BLEND_ADD ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
				.color_blend_op = SDL_GPU_BLENDOP_ADD,
				.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
				.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
				.alpha_blend_op = SDL_GPU_BLENDOP_ADD,
			},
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
	for (size_t i = 0; i < backend_draw.command_count; i++) {
		const backend_draw_command_t *command = &backend_draw.commands[i];
		if (command->layer != layer)
			continue;
		SDL_SetGPUViewport(pass, &command->viewport);
		if (command->deform) {
			SDL_BindGPUGraphicsPipeline(pass, backend_draw.deform_pipelines[command->deform - 1][command->blend]);
			SDL_PushGPUVertexUniformData(commands, 0, command->deform_uniforms, sizeof(command->deform_uniforms));
		} else {
			SDL_BindGPUGraphicsPipeline(pass, backend_draw.pipelines[command->blend][command->lines ? 1 : 0]);
		}
		SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){
			.texture = command->texture, .sampler = command->sampler,
		}, 1);
		if (command->indexed) {
			SDL_BindGPUIndexBuffer(pass, &(SDL_GPUBufferBinding){.buffer = backend_draw.index_buffer}, SDL_GPU_INDEXELEMENTSIZE_32BIT);
			SDL_DrawGPUIndexedPrimitives(pass, command->count, 1, command->index_first, (Sint32)command->first, 0);
		} else {
			SDL_DrawGPUPrimitives(pass, command->count, 1, command->first, 0);
		}
	}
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
	for (int blend = 0; blend < 3; blend++)
		for (int lines = 0; lines < 2; lines++)
			if (backend_draw.pipelines[blend][lines])
				SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.pipelines[blend][lines]);
	if (backend_draw.white) SDL_ReleaseGPUTexture(backend_device, backend_draw.white);
	if (backend_draw.vertex_buffer) SDL_ReleaseGPUBuffer(backend_device, backend_draw.vertex_buffer);
	if (backend_draw.transfer) SDL_ReleaseGPUTransferBuffer(backend_device, backend_draw.transfer);
	if (backend_draw.index_buffer) SDL_ReleaseGPUBuffer(backend_device, backend_draw.index_buffer);
	if (backend_draw.index_transfer) SDL_ReleaseGPUTransferBuffer(backend_device, backend_draw.index_transfer);
	free(backend_draw.indices);
	free(backend_draw.pending_indices);
	free(backend_draw.vertices);
	free(backend_draw.pending);
	free(backend_draw.commands);
	free(backend_draw.viewports);
	for (int deform = 0; deform < 2; deform++)
		for (int blend = 0; blend < 3; blend++)
			if (backend_draw.deform_pipelines[deform][blend])
				SDL_ReleaseGPUGraphicsPipeline(backend_device, backend_draw.deform_pipelines[deform][blend]);
	backend_sdl3_release_retired_textures();
	free(backend_draw.retired_textures);
	memset(&backend_draw, 0, sizeof(backend_draw));
}

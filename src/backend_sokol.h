typedef struct backend_texture_t {
	sg_view view;
	sg_image image;
} backend_texture_t;

#define backend_defaults sgl_defaults
#define backend_viewport sgl_viewportf
#define backend_layer sgl_layer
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
#define backend_color3f sgl_c3f
#define backend_color4f sgl_c4f
#define backend_color3b sgl_c3b
#define backend_color4b sgl_c4b
#define backend_vertex2f sgl_v2f
#define backend_vertex2f_uv2f sgl_v2f_t2f
#define backend_vertex2f_uv2f_color4f sgl_v2f_t2f_c4f
#define backend_vertex2f_uv2f_color4b sgl_v2f_t2f_c4b

static sg_sampler backend_sampler;
static sgl_pipeline backend_blend_pipelines[3];

static void backend_blend_init(void) {
	backend_blend_pipelines[BACKEND_BLEND_NORMAL] = sgl_make_pipeline(&(sg_pipeline_desc){
		.colors[0].blend = {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA}});
	backend_blend_pipelines[BACKEND_BLEND_ADD] = sgl_make_pipeline(&(sg_pipeline_desc){
		.colors[0].blend = {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE}});
	backend_blend_pipelines[BACKEND_BLEND_SCREEN] = sgl_make_pipeline(&(sg_pipeline_desc){
		.colors[0].blend = {
			.enabled = true,
			.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
			.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA}});
}

static void backend_set_blend(backend_blend_t blend) {
	sgl_load_pipeline(backend_blend_pipelines[blend]);
}

static void backend_push_blend(void) {
	sgl_push_pipeline();
}

static void backend_pop_blend(void) {
	sgl_pop_pipeline();
}

static void backend_texture_init(void) {
	backend_sampler = sg_make_sampler(&(sg_sampler_desc){
		.min_filter = SG_FILTER_NEAREST,
		.mag_filter = SG_FILTER_NEAREST,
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
	sgl_texture(texture.view, backend_sampler);
}

#define BACKEND_MAX_MIP_LEVELS 16

typedef enum backend_pixel_format_t {
	BACKEND_PIXELFORMAT_RGBA8,
	BACKEND_PIXELFORMAT_BC7,
} backend_pixel_format_t;

typedef struct backend_mip_t {
	const void *data;
	size_t size;
} backend_mip_t;

typedef enum backend_blend_t {
	BACKEND_BLEND_NORMAL,
	BACKEND_BLEND_MULTIPLY,
	BACKEND_BLEND_ADD,
	BACKEND_BLEND_SCREEN,
} backend_blend_t;

typedef enum backend_deform_kind_t {
	BACKEND_DEFORM_FOLIAGE,
	BACKEND_DEFORM_WRITHING,
} backend_deform_kind_t;

/* Port of the original StanVertex/StanFragment shader constants.
 * 224 bytes: modelViewProj(64) + textureMatrix(64) + overlayMatrix(64) +
 * color(16) + screenPitch(8) + padding(8). Column-major (Metal/matrix
 * convention), matching the original VertexConstants layout. */
typedef struct backend_stan_params_t {
	float model_view_proj[16];
	float texture_matrix[16];
	float overlay_matrix[16];
	float color[4];
	float screen_pitch[2];
	float pad[2]; /* std140 rounds the block up to 224 bytes */
} backend_stan_params_t;

/* Post-process lighting parameters (PostProcessLighting uniforms). */
typedef struct backend_lighting_params_t {
	float ambient[4];
	float dynamic[4];
	float shadow[4];
	float midtone[4];
	float highlight[4];
	float highlight_intensity;
	float highlight_power;
} backend_lighting_params_t;

typedef struct backend_spyglass_params_t {
	float iris_origin[2];
	float iris_radius;
	float distortion;
	float iris_color[4];
	float overlay_color[4];
	float viewport[4];
} backend_spyglass_params_t;

// Constants of the original FoliageVertex / WrithingVertex shaders that follow color (20 floats):
// Foliage: time[0..3], speed[4..7], weight[8..11], offset[12..15], sway[16], shear[17]
// Writhing: time[0..3], timeOffset[4..7], warpTransform[8..11], frequency[12..13], amplitude[14..15], speed[16..17]
#define BACKEND_DEFORM_DATA_FLOATS 20

typedef enum backend_event_type_t {
	BACKEND_EVENT_NONE,
	BACKEND_EVENT_FOCUSED,
	BACKEND_EVENT_UNFOCUSED,
	BACKEND_EVENT_MOUSE_MOVE,
	BACKEND_EVENT_MOUSE_SCROLL,
	BACKEND_EVENT_MOUSE_DOWN,
	BACKEND_EVENT_MOUSE_UP,
	BACKEND_EVENT_TOUCH_BEGAN,
	BACKEND_EVENT_TOUCH_MOVED,
	BACKEND_EVENT_TOUCH_ENDED,
	BACKEND_EVENT_TOUCH_CANCELED,
	BACKEND_EVENT_KEY_DOWN,
	BACKEND_EVENT_KEY_UP,
	BACKEND_EVENT_RESIZED,
} backend_event_type_t;

typedef enum backend_mouse_button_t {
	BACKEND_MOUSE_NONE,
	BACKEND_MOUSE_LEFT,
	BACKEND_MOUSE_RIGHT,
	BACKEND_MOUSE_MIDDLE,
} backend_mouse_button_t;

typedef struct backend_event_t {
	backend_event_type_t type;
	backend_mouse_button_t mouse_button;
	float mouse_x, mouse_y;
	uint32_t touch_id;
	float scroll_x, scroll_y;
	int window_width, window_height;
	uint32_t key_code, modifiers;
} backend_event_t;

static void backend_poll_controller(void);
static const char *backend_controller_name(void);
static void backend_joystick_vibrate(int32_t channels, float duration, const float *amplitudes, uint32_t count);

#if defined(WEIRD_BACKEND_SDL3)
#include "backend_sdl3.h"
#else
#include "backend_sokol.h"
#endif

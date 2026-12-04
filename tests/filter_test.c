#include <assert.h>

#include "../src/nglib.h"

static void test_distortion_filter(void) {
	static app_state_t test_state;
	state = &test_state;
	dink_thread_t thread = {0};
	ng_value_t props = ng_dictionary(NULL);
	ng_dictionary_t *dict = ng_dict(props);
	ng_dict_set(NULL, dict, NG_STRING("enabled"), ng_integer(1));
	ng_dict_set(NULL, dict, NG_STRING("amount"), ng_float(0.5f));
	ng_dict_set(NULL, dict, NG_STRING("frequency"), ng_point(2.0f, 3.0f));
	ng_dict_set(NULL, dict, NG_STRING("amplitude"), ng_point(4.0f, 5.0f));
	ng_dict_set(NULL, dict, NG_STRING("speed"), ng_point(6.0f, 7.0f));
	thread.stack.data[0] = props;
	cmdDistortionFilter(&thread, 1);
	assert(state->scene.distortion.enabled);
	assert(state->scene.distortion.amount == 0.5f);
	assert(state->scene.distortion.frequency.x == 2.0f && state->scene.distortion.frequency.y == 3.0f);
	assert(state->scene.distortion.amplitude.x == 4.0f && state->scene.distortion.amplitude.y == 5.0f);
	assert(state->scene.distortion.speed.x == 6.0f && state->scene.distortion.speed.y == 7.0f);

	props = ng_dictionary(NULL);
	dict = ng_dict(props);
	ng_dict_set(NULL, dict, NG_STRING("enabled"), ng_integer(0));
	thread.stack.data[0] = props;
	cmdDistortionFilter(&thread, 1);
	assert(!state->scene.distortion.enabled);
	assert(state->scene.distortion.amount == 0.5f);
}

static void test_spyglass_filter(void) {
	static app_state_t test_state;
	state = &test_state;
	state->scene.virtual_screen_size = (ng_point_t){640.0f, 480.0f};
	dink_thread_t thread = {0};
	ng_value_t props = ng_dictionary(NULL);
	ng_dict_set(NULL, ng_dict(props), NG_STRING("enabled"), ng_integer(1));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("origin"), ng_point(120.0f, 80.0f));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("radius"), ng_float(45.0f));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("color"), ng_integer(0x7f402010));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("distortion"), ng_float(0.25f));
	ng_dict_set(NULL, ng_dict(props), NG_STRING("overlay"), ng_float(0.6f));
	thread.stack.data[0] = props;

	cmdSpyglassFilter(&thread, 1);
	assert(state->scene.spyglass.enabled);
	assert(state->scene.spyglass.iris_origin.x == 120.0f && state->scene.spyglass.iris_origin.y == 80.0f);
	assert(state->scene.spyglass.iris_radius == 45.0f);
	assert(state->scene.spyglass.iris_color.r == 64.0f / 255.0f);
	assert(state->scene.spyglass.iris_color.a == 127.0f / 255.0f);
	assert(state->scene.spyglass.overlay_color.r == 1.0f);
	assert(state->scene.spyglass.overlay_color.a == 0.6f);
	assert(state->scene.spyglass.distortion == 0.25f);

	thread.stack.data[0] = ng_dictionary(NULL);
	cmdSpyglassFilter(&thread, 1);
	assert(state->scene.spyglass.enabled);
	assert(state->scene.spyglass.iris_origin.x == 320.0f && state->scene.spyglass.iris_origin.y == 240.0f);
	assert(state->scene.spyglass.iris_radius == 0.9f);
	assert(state->scene.spyglass.iris_color.r == 1.0f && state->scene.spyglass.iris_color.a == 1.0f);
	assert(state->scene.spyglass.distortion == 0.05f);
	assert(state->scene.spyglass.overlay_color.r == 1.0f && state->scene.spyglass.overlay_color.a == 1.0f);

	props = ng_dictionary(NULL);
	ng_dict_set(NULL, ng_dict(props), NG_STRING("enabled"), ng_integer(0));
	thread.stack.data[0] = props;
	cmdSpyglassFilter(&thread, 1);
	assert(!state->scene.spyglass.enabled);
}

int main(void) {
	test_distortion_filter();
	test_spyglass_filter();
	return 0;
}

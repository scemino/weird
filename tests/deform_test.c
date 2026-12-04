#include <assert.h>
#include <math.h>

#include "../src/nglib.h"

static void test_foliage_parse(void) {
	ng_value_t preset = ng_dictionary(NULL);
	ng_dictionary_t *dict = ng_dict(preset);
	ng_dict_set(NULL, dict, NG_STRING("shader"), ng_string(NULL, (const uint8_t *)"Foliage", 7));
	ng_dict_set(NULL, dict, NG_STRING("anchor"), ng_point(0.5f, 0.0f));
	ng_dict_set(NULL, dict, NG_STRING("speed"), ng_point(10.0f, 10.0f));
	ng_dict_set(NULL, dict, NG_STRING("sway"), ng_point(30.0f, 30.0f));
	ng_dict_set(NULL, dict, NG_STRING("weight"), ng_string(NULL, (const uint8_t *)"{0.6,0.2,0.15,0.05}", 19));
	deform_t d = deform_parse(dict);
	assert(d.kind == DEFORM_FOLIAGE);
	assert(d.sway.x == 30.0f && d.weight[0] == 0.6f);

}

static void test_writhing(void) {
	ng_value_t preset = ng_dictionary(NULL);
	ng_dictionary_t *dict = ng_dict(preset);
	ng_dict_set(NULL, dict, NG_STRING("shader"), ng_string(NULL, (const uint8_t *)"Writhing", 8));
	ng_dict_set(NULL, dict, NG_STRING("amplitude"), ng_point(1.0f, 0.4f));
	ng_dict_set(NULL, dict, NG_STRING("frequency"), ng_point(2.0f, 2.0f));
	ng_dict_set(NULL, dict, NG_STRING("speed"), ng_point(2.0f, 2.0f));
	deform_t d = deform_parse(dict);
	assert(d.kind == DEFORM_WRITHING);
	assert(d.amplitude.x == 1.0f && d.amplitude.y == 0.4f);
	assert(d.frequency.x == 2.0f && d.speed.y == 2.0f);
}

int main(void) {
	test_foliage_parse();
	test_writhing();
	return 0;
}

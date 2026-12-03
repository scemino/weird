#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define SOKOL_DUMMY_BACKEND
#include "../libs/sokol/sokol_app.h"
#include "../libs/sokol/sokol_gfx.h"
#include "../libs/sokol/util/sokol_gl.h"
#include "../src/backend.h"

static uint32_t keyboard_translate_key(uint32_t key) {
	return key == SAPP_KEYCODE_D ? 42 : 0;
}

static uint32_t keyboard_translate_modifiers(uint32_t modifiers) {
	return modifiers & SAPP_MODIFIER_CTRL ? 8 : 0;
}

#include "../src/backend_sokol_event.h"

int main(void) {
	backend_event_t translated;
	sapp_event event = {.type = SAPP_EVENTTYPE_KEY_UP, .key_code = SAPP_KEYCODE_D, .modifiers = SAPP_MODIFIER_CTRL};
	assert(backend_sokol_translate_event(&event, &translated));
	assert(translated.type == BACKEND_EVENT_KEY_UP && translated.key_code == 42 && translated.modifiers == 8);

	event = (sapp_event){.type = SAPP_EVENTTYPE_MOUSE_DOWN, .mouse_button = SAPP_MOUSEBUTTON_RIGHT,
						 .mouse_x = 20, .mouse_y = 30};
	assert(backend_sokol_translate_event(&event, &translated));
	assert(translated.type == BACKEND_EVENT_MOUSE_DOWN && translated.mouse_button == BACKEND_MOUSE_RIGHT);
	assert(translated.mouse_x == 20 && translated.mouse_y == 30);

	event = (sapp_event){.type = SAPP_EVENTTYPE_RESIZED, .window_width = 800, .window_height = 600};
	assert(backend_sokol_translate_event(&event, &translated));
	assert(translated.type == BACKEND_EVENT_RESIZED && translated.window_width == 800 && translated.window_height == 600);

	event = (sapp_event){.type = SAPP_EVENTTYPE_CHAR};
	assert(!backend_sokol_translate_event(&event, &translated));
	return 0;
}

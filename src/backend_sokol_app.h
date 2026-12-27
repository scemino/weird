#include "backend_sokol_event.h"

static void backend_sokol_event(const sapp_event *event) {
	if (simgui_handle_event(event))
		return;
	if (event->type == SAPP_EVENTTYPE_TOUCHES_BEGAN || event->type == SAPP_EVENTTYPE_TOUCHES_MOVED ||
		event->type == SAPP_EVENTTYPE_TOUCHES_ENDED || event->type == SAPP_EVENTTYPE_TOUCHES_CANCELLED) {
		for (int i = 0; i < event->num_touches; i++) {
			backend_event_t translated;
			if (backend_sokol_translate_touch(event, &event->touches[i], &translated))
				app_event(&translated);
		}
		return;
	}
	backend_event_t translated;
	if (backend_sokol_translate_event(event, &translated))
		app_event(&translated);
}

static ng_point_t backend_joystick_position(int32_t stick) {
	// Sokol does not expose gamepad input; report neutral sticks.
	(void)stick;
	ng_point_t neutral = {0.0f, 0.0f};
	return neutral;
}

static void backend_joystick_vibrate(int32_t channels, float duration, const float *amplitudes, uint32_t count) {
	// Sokol does not expose gamepad output; vibration is a no-op.
	(void)channels;
	(void)duration;
	(void)amplitudes;
	(void)count;
}

static const char *backend_controller_name(void) {
	return NULL;
}

static void backend_poll_controller(void) {
	scene_poll_controller(backend_joystick_position(1), backend_joystick_position(2));
}

static void backend_run(int argc, char **argv) {
	sokol_main(argc, argv);
	sapp_desc desc = {
		.width = 978,
		.height = 664,
		.window_title = "Weird",
		.sample_count = 4,
		.init_cb = app_init,
		.frame_cb = app_frame,
		.event_cb = backend_sokol_event,
		.cleanup_cb = app_cleanup,
		.logger.func = slog_func,
	};
	sapp_run(&desc);
}

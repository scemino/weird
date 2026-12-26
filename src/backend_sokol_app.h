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

static void backend_poll_controller(void) {
	// Sokol does not expose gamepad input; report neutral sticks.
	ng_point_t neutral = {0.0f, 0.0f};
	scene_poll_controller(neutral, neutral);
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

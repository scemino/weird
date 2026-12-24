static bool backend_sokol_translate_touch(const sapp_event *event, const sapp_touchpoint *touch, backend_event_t *translated) {
	*translated = (backend_event_t){0};
	switch (event->type) {
	case SAPP_EVENTTYPE_TOUCHES_BEGAN: translated->type = BACKEND_EVENT_TOUCH_BEGAN; break;
	case SAPP_EVENTTYPE_TOUCHES_MOVED: translated->type = BACKEND_EVENT_TOUCH_MOVED; break;
	case SAPP_EVENTTYPE_TOUCHES_ENDED: translated->type = BACKEND_EVENT_TOUCH_ENDED; break;
	case SAPP_EVENTTYPE_TOUCHES_CANCELLED: translated->type = BACKEND_EVENT_TOUCH_CANCELED; break;
	default: return false;
	}
	translated->mouse_x = touch->pos_x;
	translated->mouse_y = touch->pos_y;
	translated->touch_id = (uint32_t)touch->identifier;
	return true;
}

static bool backend_sokol_translate_event(const sapp_event *event, backend_event_t *translated) {
	*translated = (backend_event_t){
		.mouse_x = event->mouse_x,
		.mouse_y = event->mouse_y,
		.scroll_x = event->scroll_x,
		.scroll_y = event->scroll_y,
		.window_width = event->window_width,
		.window_height = event->window_height,
	};
	switch (event->type) {
	case SAPP_EVENTTYPE_FOCUSED: translated->type = BACKEND_EVENT_FOCUSED; break;
	case SAPP_EVENTTYPE_UNFOCUSED: translated->type = BACKEND_EVENT_UNFOCUSED; break;
	case SAPP_EVENTTYPE_MOUSE_MOVE: translated->type = BACKEND_EVENT_MOUSE_MOVE; break;
	case SAPP_EVENTTYPE_MOUSE_SCROLL: translated->type = BACKEND_EVENT_MOUSE_SCROLL; break;
	case SAPP_EVENTTYPE_MOUSE_DOWN: translated->type = BACKEND_EVENT_MOUSE_DOWN; break;
	case SAPP_EVENTTYPE_MOUSE_UP: translated->type = BACKEND_EVENT_MOUSE_UP; break;
	case SAPP_EVENTTYPE_KEY_DOWN: translated->type = BACKEND_EVENT_KEY_DOWN; break;
	case SAPP_EVENTTYPE_KEY_UP: translated->type = BACKEND_EVENT_KEY_UP; break;
	case SAPP_EVENTTYPE_RESIZED: translated->type = BACKEND_EVENT_RESIZED; break;
	default: return false;
	}
	switch (event->mouse_button) {
	case SAPP_MOUSEBUTTON_LEFT: translated->mouse_button = BACKEND_MOUSE_LEFT; break;
	case SAPP_MOUSEBUTTON_RIGHT: translated->mouse_button = BACKEND_MOUSE_RIGHT; break;
	case SAPP_MOUSEBUTTON_MIDDLE: translated->mouse_button = BACKEND_MOUSE_MIDDLE; break;
	default: break;
	}
	if (translated->type == BACKEND_EVENT_KEY_DOWN || translated->type == BACKEND_EVENT_KEY_UP) {
		translated->key_code = keyboard_translate_key(event->key_code);
		translated->modifiers = keyboard_translate_modifiers(event->modifiers);
	}
	return true;
}

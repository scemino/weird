static bool backend_sdl3_translate_event(const SDL_Event *event, float scale_x, float scale_y,
										 int window_width, int window_height, backend_event_t *translated) {
	*translated = (backend_event_t){0};
	switch (event->type) {
	case SDL_EVENT_WINDOW_FOCUS_GAINED: translated->type = BACKEND_EVENT_FOCUSED; break;
	case SDL_EVENT_WINDOW_FOCUS_LOST: translated->type = BACKEND_EVENT_UNFOCUSED; break;
	case SDL_EVENT_MOUSE_MOTION:
		translated->type = BACKEND_EVENT_MOUSE_MOVE;
		translated->mouse_x = event->motion.x * scale_x;
		translated->mouse_y = event->motion.y * scale_y;
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		translated->type = BACKEND_EVENT_MOUSE_SCROLL;
		translated->scroll_x = event->wheel.x;
		translated->scroll_y = event->wheel.y;
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		translated->type = event->type == SDL_EVENT_MOUSE_BUTTON_DOWN ? BACKEND_EVENT_MOUSE_DOWN : BACKEND_EVENT_MOUSE_UP;
		switch (event->button.button) {
		case SDL_BUTTON_LEFT: translated->mouse_button = BACKEND_MOUSE_LEFT; break;
		case SDL_BUTTON_RIGHT: translated->mouse_button = BACKEND_MOUSE_RIGHT; break;
		case SDL_BUTTON_MIDDLE: translated->mouse_button = BACKEND_MOUSE_MIDDLE; break;
		default: break;
		}
		break;
	case SDL_EVENT_FINGER_DOWN:
	case SDL_EVENT_FINGER_UP:
	case SDL_EVENT_FINGER_MOTION:
	case SDL_EVENT_FINGER_CANCELED:
		translated->type = event->type == SDL_EVENT_FINGER_DOWN	 ? BACKEND_EVENT_TOUCH_BEGAN
			: event->type == SDL_EVENT_FINGER_UP					 ? BACKEND_EVENT_TOUCH_ENDED
			: event->type == SDL_EVENT_FINGER_MOTION				 ? BACKEND_EVENT_TOUCH_MOVED
																 : BACKEND_EVENT_TOUCH_CANCELED;
		translated->mouse_x = event->tfinger.x * window_width * scale_x;
		translated->mouse_y = event->tfinger.y * window_height * scale_y;
		translated->touch_id = (uint32_t)event->tfinger.fingerID;
		break;
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
		translated->type = event->type == SDL_EVENT_KEY_DOWN ? BACKEND_EVENT_KEY_DOWN : BACKEND_EVENT_KEY_UP;
		translated->key_code = keyboard_translate_key(event->key.scancode);
		translated->modifiers = keyboard_translate_modifiers(event->key.mod);
		break;
	case SDL_EVENT_WINDOW_RESIZED:
	case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
		translated->type = BACKEND_EVENT_RESIZED;
		translated->window_width = window_width;
		translated->window_height = window_height;
		break;
	default:
		return false;
	}
	return true;
}

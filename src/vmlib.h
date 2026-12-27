static int32_t vmlib_start_thread(dink_thread_t *thread, uint32_t num_params, uint8_t global) {
	dink_thread_t *new_thread = vm_new_thread();
	new_thread->global = global;
	ng_value_t v = vm_get(thread, 0);
	ng_value_t this_table;

	dink_func_closure_t *closure;
	uint32_t start_args;
	if (v.type == NGDictionary) {
		this_table = v;
		closure = ng_func(vm_get(thread, 1));
		start_args = 2;
	} else {
		this_table = ng_null();
		closure = ng_func(v);
		start_args = 1;
	}

	for (uint32_t i = start_args; i < num_params; i++) {
		ng_value_t arg = vm_get(thread, i);
		vm_push(new_thread, arg);
	}

	if (vm_call_closure(new_thread, this_table, closure, num_params - start_args, 0) == 0xca) {
		vm_push(thread, ng_integer(new_thread->id));
	} else {
		new_thread->dying = 1;
		vm_push(thread, ng_integer(0));
	}
	return 1;
}

static int32_t cmd_start_thread(dink_thread_t *thread, uint32_t num_params) {
	return vmlib_start_thread(thread, num_params, 0);
}

static int32_t cmd_start_global_thread(dink_thread_t *thread, uint32_t num_params) {
	return vmlib_start_thread(thread, num_params, 1);
}

static int32_t cmd_stop_thread(dink_thread_t *thread, uint32_t num_params) {
	uint32_t id = ng_int(vm_get(thread, 0));
	dink_thread_t *thread2 = vm_get_thread(id);
	if (thread2) {
		thread2->dying = 1;
	}
	return 0;
}

static int32_t cmd_break_time(dink_thread_t *thread, uint32_t num_params) {
	float time;
	if (num_params == 1) {
		time = to_float(vm_get(thread, 0));
	} else {
		float from = to_float(vm_get(thread, 0));
		float to = to_float(vm_get(thread, 1));
		time = rnd_random_rngf(from, to);
	}
	thread->state = THREAD_PAUSED;
	thread->break_kind = BK_TIME;
	thread->break_time = time;
	return 0;
}

static void gameprop_expire_textures(int32_t generations, float keep_seconds) {
	(void)generations;
	for (uint32_t i = 0; i < ng_shlenu(state->cache.images);) {
		ng_image_entry_t *entry = &state->cache.images[i];
		ng_string_t name = entry->key;
		float age = state->game.game_time - entry->value.access_time;
		if (keep_seconds > 0.0f && age <= keep_seconds) {
			i++;
			continue;
		}
		backend_texture_destroy(entry->value.texture);
		state->cache.texture_gen++;
		ng_shdel(state->cache.images, name);
		free(name.data);
	}
}

static void gameprop_apply_safe_area(void) {
	if (state->scene.window_size.x > 0.0f && state->scene.window_size.y > 0.0f) {
		scene_set_layout(state->scene.window_size, state->scene.window_margins, state->scene.reference_screen_size);
	}
}

static int32_t cmd_game_prop(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t name_value = vm_get(thread, 0);
	if (name_value.type != NGString) {
		fprintf(stderr, "Unknown gameprop: %s\n", "(null)");
		return 0;
	}
	ng_string_t key = ng_str(name_value);
	ng_value_t arg1 = num_params >= 2 ? vm_get(thread, 1) : ng_null();
	ng_value_t arg2 = num_params >= 3 ? vm_get(thread, 2) : ng_null();

	if (num_params == 1) {
		if (str_cequals(key, "press_to_continue")) {
			vm_push(thread, ng_integer((state->game.game_running_state >> 10) & 1));
			return 1;
		}
		if (str_cequals(key, "is_on_start_screen")) {
			vm_push(thread, ng_integer(state->scene.game_on_start_screen));
			return 1;
		}
		if (str_cequals(key, "is_controllerui_active")) {
			vm_push(thread, ng_integer((state->scene.input_mode >> 26) & 1));
			return 1;
		}
		if (str_cequals(key, "is_controller_active")) {
			vm_push(thread, ng_integer((state->scene.input_mode >> 24) & 1));
			return 1;
		}
		if (str_cequals(key, "is_mouse_active")) {
			vm_push(thread, ng_integer(state->scene.input_mode & 1));
			return 1;
		}
		if (str_cequals(key, "is_touch_active")) {
			vm_push(thread, ng_integer((state->scene.input_mode >> 23) & 1));
			return 1;
		}
		if (str_cequals(key, "is_simulate_touch_active")) {
			vm_push(thread, ng_integer((state->scene.input_mode >> 28) & 1));
			return 1;
		}
		if (str_cequals(key, "mouse_pos")) {
			vm_push(thread, ng_point(state->cursor.pos.x, state->cursor.pos.y));
			return 1;
		}
		if (str_cequals(key, "controller_device_name")) {
			const char *device_name = backend_controller_name();
			const char *name = "unknown";
			if (device_name && strcmp(device_name, "Switch Handheld") == 0) {
				name = "switch_handheld";
			} else if (device_name && strcmp(device_name, "Switch Pro Controller") == 0) {
				name = "switch_pro";
			}
			vm_push(thread, NG_STR(state->arena, name));
			return 1;
		}
		if (str_cequals(key, "is_steam_deck")) {
			vm_push(thread, ng_integer(0));
			return 1;
		}
		if (str_cequals(key, "trace_yack")) {
			vm_push(thread, ng_integer(state->scene.trace_yack));
			return 1;
		}
		if (str_cequals(key, "sayLineSpeed")) {
			vm_push(thread, ng_float(state->settings.SAYLINE_SPEED));
			return 1;
		}
		if (str_cequals(key, "turbo")) {
			vm_push(thread, ng_float(state->scene.turbo));
			return 1;
		}
		if (str_cequals(key, "debug")) {
			vm_push(thread, ng_integer(state->settings.DEBUGGER));
			return 1;
		}
		if (str_cequals(key, "tester")) {
			vm_push(thread, ng_integer(state->settings.TESTER));
			return 1;
		}
		if (str_cequals(key, "flags")) {
			ng_string_t flags = state->settings.DEBUG_FLAGS;
			vm_push(thread, ng_string(state->arena, flags.data ? flags.data : (const uint8_t *)"", flags.size));
			return 1;
		}
		if (str_cequals(key, "hide_ui")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_HIDE_UI));
			return 1;
		}
		if (str_cequals(key, "hide_actors")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_HIDE_ACTORS));
			return 1;
		}
		if (str_cequals(key, "hide_spine")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_HIDE_SPINE));
			return 1;
		}
		if (str_cequals(key, "show_objects")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_SHOW_OBJECTS));
			return 1;
		}
		if (str_cequals(key, "show_triggers")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_SHOW_TRIGGERS));
			return 1;
		}
		if (str_cequals(key, "show_walkboxes")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_SHOW_WALKBOXES));
			return 1;
		}
		if (str_cequals(key, "show_actor_positions")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_SHOW_ACTOR_POSITIONS));
			return 1;
		}
		if (str_cequals(key, "show_fps")) {
			vm_push(thread, ng_integer(state->settings.SHOW_FPS));
			return 1;
		}
		if (str_cequals(key, "show_sounds")) {
			vm_push(thread, ng_integer(state->settings.SHOW_SOUNDS));
			return 1;
		}
		if (str_cequals(key, "show_loads")) {
			vm_push(thread, ng_integer(state->settings.DEBUG_SHOW_LOADS));
			return 1;
		}
		if (str_cequals(key, "show_textures")) {
			vm_push(thread, ng_integer(state->settings.SHOW_TEXTURES));
			return 1;
		}
		if (str_cequals(key, "show_translations")) {
			char buf[6];
			uint32_t len = 0;
			uint32_t bits = state->settings.DEBUG_TRANSLATION_TEXT;
			if (bits & 0x20)
				buf[len++] = 'i';
			if (bits & 0x08)
				buf[len++] = 'w';
			if (bits & 0x01)
				buf[len++] = 'u';
			if (bits & 0x02)
				buf[len++] = 'z';
			if (bits & 0x04)
				buf[len++] = 'm';
			if (bits & 0x10)
				buf[len++] = 'd';
			vm_push(thread, ng_string(state->arena, (const uint8_t *)buf, len));
			return 1;
		}
		if (str_cequals(key, "safe_area_x")) {
			vm_push(thread, ng_float(state->settings.SAFE_AREA_OFFSET.x));
			return 1;
		}
		if (str_cequals(key, "safe_area_y")) {
			vm_push(thread, ng_float(state->settings.SAFE_AREA_OFFSET.y));
			return 1;
		}
		if (str_cequals(key, "safe_area_size")) {
			vm_push(thread, ng_float(state->settings.SAFE_AREA_SIZE));
			return 1;
		}
		if (str_cequals(key, "aspect_ratio")) {
			ng_point_t screen_size;
			scene_screen_size(&screen_size, LAYOUT_POINTS);
			float aspect = screen_size.y != 0.0f ? screen_size.x / screen_size.y : 0.0f;
			vm_push(thread, ng_float(aspect));
			return 1;
		}
		if (str_cequals(key, "sayline_mode")) {
			vm_push(thread, ng_integer(state->settings.SAYLINE_MODE));
			return 1;
		}
		if (str_cequals(key, "reset_achivements")) {
			prefs_set(&state->private_prefs, NG_STRING("achievements"), ng_dictionary(state->arena));
			prefs_sync(&state->private_prefs, 0);
			ng_arrfree(state->achievements.cache);
			return 0;
		}
		if (str_cequals(key, "show_achievements")) {
			vm_push(thread, ng_integer(state->settings.SHOW_ACHIEVEMENTS));
			return 1;
		}
		if (str_cequals(key, "user_display_name")) {
			const char *user_name = getenv("USER");
			if (!user_name || !user_name[0])
				user_name = getenv("USERNAME");
			if (!user_name)
				user_name = "";
			vm_push(thread, NG_STR(state->arena, user_name));
			return 1;
		}
		if (str_cequals(key, "cancel_activities")) {
			vm_push(thread, ng_integer(0));
			return 1;
		}
	} else if (num_params == 2) {
		if (str_cequals(key, "sayLineSpeed")) {
			if (arg1.type == NGInteger || arg1.type == NGFloat) {
				float speed = to_float(arg1);
				state->settings.SAYLINE_SPEED = speed;
				prefs_set_float(&state->default_prefs, NG_STRING("sayLineSpeed"), speed);
			}
			return 0;
		}
		if (str_cequals(key, "press_to_continue")) {
			scene_press_to_continue((uint8_t)to_int(arg1));
			return 0;
		}
		if (str_cequals(key, "is_on_start_screen")) {
			state->scene.game_on_start_screen = (uint8_t)to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "input_uimode")) {
			if (to_int(arg1))
				state->scene.input_mode |= (1u << 26);
			else
				state->scene.input_mode &= ~(1u << 26);
			return 0;
		}
		if (str_cequals(key, "set_simulate_touch_active")) {
			if (to_int(arg1))
				state->scene.input_mode |= (1u << 28);
			else
				state->scene.input_mode &= ~(1u << 28);
			return 0;
		}
		if (str_cequals(key, "trace_yack")) {
			state->scene.trace_yack = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "show_fps")) {
			state->settings.SHOW_FPS = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "show_textures")) {
			state->settings.SHOW_TEXTURES = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "show_sounds")) {
			state->settings.SHOW_SOUNDS = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "hide_ui")) {
			state->settings.DEBUG_HIDE_UI = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "show_loads")) {
			state->settings.DEBUG_SHOW_LOADS = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "hide_actors")) {
			state->settings.DEBUG_HIDE_ACTORS = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "hide_spine")) {
			state->settings.DEBUG_HIDE_SPINE = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "show_objects")) {
			state->settings.DEBUG_SHOW_OBJECTS = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "autofade")) {
			state->scene.autofade = (uint8_t)to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "turbo")) {
			state->scene.turbo = to_float(arg1);
			state->scene.turbo_silent = 0.0f;
			return 0;
		}
		if (str_cequals(key, "show_triggers")) {
			state->settings.DEBUG_SHOW_TRIGGERS = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "show_walkboxes")) {
			state->settings.DEBUG_SHOW_WALKBOXES = to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "camera_zoom_speed")) {
			float speed = to_float(arg1);
			if (speed < 0.0f)
				state->scene.camera_default_zoom_speed = -speed;
			state->scene.camera_zoom_speed = speed;
			return 0;
		}
		if (str_cequals(key, "touch")) {
			fprintf(stderr, "gameprop(\"touch\") is readonly\n");
			return 0;
		}
		if (str_cequals(key, "debug")) {
			fprintf(stderr, "gameprop(\"debug\") is readonly\n");
			return 0;
		}
		if (str_cequals(key, "tester")) {
			fprintf(stderr, "gameprop(\"tester\") is readonly\n");
			return 0;
		}
		if (str_cequals(key, "savegame_info") || str_cequals(key, "savegame_exists")) {
			ng_value_t dict = savegame_get_savegame_info(to_int(arg1), str_cequals(key, "savegame_exists") != 0);
			if (dict.type != NGNull)
				vm_push(thread, dict);
			else
				vm_push_null(thread);
			return 1;
		}
		if (str_cequals(key, "show_translations")) {
			uint32_t bits = 0;
			if (arg1.type == NGString) {
				ng_string_t text = ng_str(arg1);
				for (uint32_t i = 0; i < text.size; i++) {
					switch (text.data[i]) {
					case 'i':
						bits |= 0x20;
						break;
					case 'w':
						bits |= 0x08;
						break;
					case 'u':
						bits |= 0x01;
						break;
					case 'z':
						bits |= 0x02;
						break;
					case 'm':
						bits |= 0x04;
						break;
					case 'd':
						bits |= 0x10;
						break;
					}
				}
			}
			state->settings.DEBUG_TRANSLATION_TEXT = bits;
			return 0;
		}
		if (str_cequals(key, "show_cached_loads")) {
			// The port cache has no diagnostic callback to toggle.
			return 0;
		}
		if (str_cequals(key, "safe_area_x")) {
			state->settings.SAFE_AREA_OFFSET.x = to_float(arg1);
			state->scene.safe_area_offset.x = to_float(arg1);
			gameprop_apply_safe_area();
			return 0;
		}
		if (str_cequals(key, "safe_area_y")) {
			state->settings.SAFE_AREA_OFFSET.y = to_float(arg1);
			state->scene.safe_area_offset.y = to_float(arg1);
			gameprop_apply_safe_area();
			return 0;
		}
		if (str_cequals(key, "safe_area_size")) {
			state->settings.SAFE_AREA_SIZE = to_float(arg1);
			state->scene.safe_area_size = to_float(arg1);
			gameprop_apply_safe_area();
			return 0;
		}
		if (str_cequals(key, "show_achievements")) {
			state->settings.SHOW_ACHIEVEMENTS = (uint8_t)to_int(arg1);
			return 0;
		}
		if (str_cequals(key, "sayline_mode")) {
			int32_t mode = to_int(arg1);
			state->settings.SAYLINE_MODE = (mode >= 1 && mode <= 3) ? mode : 2;
			return 0;
		}
		if (str_cequals(key, "is_dlc_available")) {
			// The port ships no DLC catalogue.
			vm_push(thread, ng_integer(0));
			return 1;
		}
		if (str_cequals(key, "start_activity") || str_cequals(key, "resume_activity") || str_cequals(key, "complete_activity")) {
			// Platform activities are not tracked by the port.
			vm_push(thread, ng_integer(0));
			return 1;
		}
	} else if (num_params == 3) {
		if (str_cequals(key, "turbo")) {
			state->scene.turbo = to_float(arg1);
			state->scene.turbo_silent = (float)(uint8_t)to_int(arg2);
			return 0;
		}
		if (str_cequals(key, "ps_activity")) {
			return 0;
		}
		if (str_cequals(key, "input_uimode")) {
			if (to_int(arg1))
				state->scene.input_mode |= (1u << 26);
			else
				state->scene.input_mode &= ~(1u << 26);
			return 0;
		}
		if (str_cequals(key, "expire_textures")) {
			gameprop_expire_textures(to_int(arg1), to_float(arg2));
			return 0;
		}
	}

	fprintf(stderr, "Unknown gameprop: %.*s\n", (int)key.size, key.data);
	return 0;
}

static int32_t cmd_printlog(dink_thread_t *thread, uint32_t num_params) {
	// for (uint32_t i = 1; i < num_params; i++) {
	//   dumpf(stdout, vm_get(thread, i), 1);
	// }
	// fprintf(stdout, "\n");

	return 0;
}

static int32_t cmd_break_here(dink_thread_t *thread, uint32_t num_params) {
	int frames = 1;
	if (num_params == 1) {
		frames = (int)to_float(vm_get(thread, 0));
	}
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_FRAMES;
		thread->break_time = 0;
		thread->break_frames = frames;
	}
	return 0;
}

static int32_t cmd_break_while_running(dink_thread_t *thread, uint32_t num_params) {
	int id = ng_int(vm_get(thread, 0));
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_time = 0;
		thread->break_frames = 0;
		thread->break_id = id;
		thread->break_kind = BK_RUNNING;
	}
	return 0;
}

static int32_t cmd_break_while_animating(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_ANIMATING;
		thread->break_time = 0;
		thread->break_frames = 0;
		thread->break_object = vm_get(thread, 0);
		thread->break_object2 = vm_get(thread, 1); // animation
	}
	return 0;
}

static int32_t cmd_break_while_yacking(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_YACKING;
		thread->break_time = 0;
		thread->break_frames = 0;
	}
	return 0;
}

static int32_t cmd_break_while_talking(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_TALKING;
		thread->break_frames = 0;
		thread->break_time = 0;
		if (num_params == 1) {
			thread->break_object = vm_get(thread, 0);
		}
	}
	return 0;
}

static int32_t cmd_break_while_cutscene(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_CUTSCENE;
		thread->break_frames = 0;
		thread->break_time = 0;
	}
	return 0;
}

static int32_t cmd_break_while_walking(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_WALKING;
		thread->break_object = vm_get(thread, 0);
		thread->break_time = 0;
		thread->break_frames = 0;
	}
	return 0;
}

static int32_t cmd_break_while_camera(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_CAMERA;
		thread->break_time = 0;
		thread->break_frames = 0;
	}
	return 0;
}

static int32_t cmd_break_until_event(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		float timeout = 10.0f;
		ng_value_t event_name = {0};
		ng_value_t entity = ng_null();
		if (num_params == 1) {
			event_name = vm_get(thread, 0);
		} else if (num_params == 2) {
			if (vm_get_type(thread, 0) == NGString) {
				event_name = vm_get(thread, 0);
				timeout = to_float(vm_get(thread, 1));
			} else {
				entity = vm_get(thread, 0);
				event_name = vm_get(thread, 1);
			}
		} else if (num_params == 3) {
			entity = vm_get(thread, 0);
			event_name = vm_get(thread, 1);
			timeout = to_float(vm_get(thread, 2));
		}
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_UNTIL_EVENT;
		thread->break_object = event_name;
		thread->break_object2 = entity;
		thread->break_time = timeout;
	}
	return 0;
}

static int32_t cmd_break_while_input_off(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_INPUT_OFF;
		thread->break_time = 0;
		thread->break_frames = 0;
	}
	return 0;
}

static int32_t cmd_break_while_sound(dink_thread_t *thread, uint32_t num_params) {
	if (thread->state != THREAD_DEAD) {
		thread->state = THREAD_PAUSED;
		thread->break_kind = BK_SOUND;
		thread->break_id = ng_int(vm_get(thread, 0));
		thread->break_time = 0;
		thread->break_frames = 0;
	}
	return 0;
}

static int32_t cmd_threadrunning(dink_thread_t *thread, uint32_t num_params) {
	int tid = ng_int(vm_get(thread, 0));
	int alive = 0;
	for (uint32_t i = 0; i < state->vm.threads.count; i++) {
		if (state->vm.threads.data[i].id == tid && state->vm.threads.data[i].state != THREAD_DEAD) {
			alive = 1;
			break;
		}
	}
	vm_push(thread, ng_integer(alive));
	return 1;
}

static int32_t cmd_thread_pause_global(dink_thread_t *thread, uint32_t num_params) {
	int pause = ng_int(vm_get(thread, 0)) > 0 ? 1 : -1;
	int count = 0;
	// TODO: filter running thread
	for (uint32_t i = 0; i < state->vm.threads.count; i++) {
		dink_thread_t *t = &state->vm.threads.data[i];
		if (t->state != THREAD_DEAD && t->global && t->pauseable) {
			count++;
			if (pause > 0) {
				t->paused += 1;
			} else if (t->paused > 0) {
				t->paused -= 1;
			}
		}
	}
	vm_push(thread, ng_integer(count));
	return 1;
}

static int32_t cmd_thread_pause_local(dink_thread_t *thread, uint32_t num_params) {
	int pause = ng_int(vm_get(thread, 0)) > 0 ? 1 : -1;
	int count = 0;
	// TODO: filter running thread
	for (uint32_t i = 0; i < state->vm.threads.count; i++) {
		dink_thread_t *t = &state->vm.threads.data[i];
		if (t->state != THREAD_DEAD && !t->global && t->pauseable) {
			count++;
			if (pause > 0) {
				t->paused += 1;
			} else if (t->paused > 0) {
				t->paused -= 1;
			}
		}
	}
	vm_push(thread, ng_integer(count));
	return 1;
}

static int32_t cmd_thread_pause(dink_thread_t *thread, uint32_t num_params) {
	int tid = ng_int(vm_get(thread, 0));
	int pause = ng_int(vm_get(thread, 1)) > 0 ? 1 : -1;
	if (tid != 0xffffffff) {
		dink_thread_t *t = vm_get_thread(tid);
		if (t && t->pauseable) {
			if (pause > 0) {
				t->paused += 1;
			} else if (t->paused > 0) {
				t->paused -= 1;
			}
		}
	} else {
		// TODO: filter running thread
		for (uint32_t i = 0; i < state->vm.threads.count; i++) {
			dink_thread_t *t = &state->vm.threads.data[i];
			if (t->state != THREAD_DEAD && t->pauseable) {
				if (pause > 0) {
					t->paused += 1;
				} else if (t->paused > 0) {
					t->paused -= 1;
				}
			}
		}
	}
	return 0;
}

static int32_t cmd_thread_id(dink_thread_t *thread, uint32_t num_params) {
	vm_push(thread, ng_integer(thread->id));
	return 1;
}

static int32_t cmd_quit_game(dink_thread_t *thread, uint32_t num_params) {
	backend_quit();
	return 0;
}

static int32_t cmd_thread_pauseable(dink_thread_t *thread, uint32_t num_params) {
	int tid = ng_int(vm_get(thread, 0));
	dink_thread_t *t = vm_get_thread(tid);
	if (t) {
		t->pauseable = ng_int(vm_get(thread, 1));
	}
	return 0;
}

static int32_t cmd_restart_game(dink_thread_t *thread, uint32_t num_params) {
	// TODO: blank_screen ?

	// Set game restart state flags (0x20 flag + hard restart bit shift)
	uint32_t hard_flag = ((uint32_t)1 << 5) + 0x20;
	state->game.game_running_state |= hard_flag;
	return 0;
}

static void vmlib_init(void) {
	vm_add_native_func("startthread", 1, 0x63, cmd_start_thread);
	vm_add_native_func("startglobalthread", 1, 0x63, cmd_start_global_thread);
	vm_add_native_func("stopthread", 1, 1, cmd_stop_thread);
	vm_add_native_func("breaktime", 1, 2, cmd_break_time);
	vm_add_native_func("gameprop", 1, 3, cmd_game_prop);
	vm_add_native_func("printlog", 1, 0x63, cmd_printlog);
	vm_add_native_func("breakhere", 0, 1, cmd_break_here);
	vm_add_native_func("breakwhilerunning", 1, 1, cmd_break_while_running);
	vm_add_native_func("breakwhileanimating", 2, 2, cmd_break_while_animating);
	vm_add_native_func("breakwhileyacking", 0, 0, cmd_break_while_yacking);
	vm_add_native_func("breakwhiletalking", 0, 1, cmd_break_while_talking);
	vm_add_native_func("breakwhilecutscene", 0, 0, cmd_break_while_cutscene);
	vm_add_native_func("breakwhilewalking", 1, 1, cmd_break_while_walking);
	vm_add_native_func("breakwhilecamera", 0, 0, cmd_break_while_camera);
	vm_add_native_func("breakuntilevent", 1, 3, cmd_break_until_event);
	vm_add_native_func("breakwhileinputoff", 0, 0, cmd_break_while_input_off);
	vm_add_native_func("breakwhilesound", 1, 1, cmd_break_while_sound);
	vm_add_native_func("threadrunning", 1, 1, cmd_threadrunning);
	vm_add_native_func("threadpauseglobal", 1, 1, cmd_thread_pause_global);
	vm_add_native_func("threadpauselocal", 1, 1, cmd_thread_pause_local);
	vm_add_native_func("threadpause", 2, 2, cmd_thread_pause);
	vm_add_native_func("threadid", 0, 0, cmd_thread_id);
	vm_add_native_func("quitgame", 0, 0, cmd_quit_game);
	vm_add_native_func("threadpauseable", 2, 2, cmd_thread_pauseable);
	vm_add_native_func("_restartgame", 0, 0, cmd_restart_game);
}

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

static int32_t cmd_game_prop(dink_thread_t *thread, uint32_t num_params) {
	// TODO: cmd_game_prop
	ng_string_t key = ng_str(vm_get(thread, 0));
	ng_value_t v2 = num_params >= 2 ? vm_get(thread, 1) : ng_null();
	ng_value_t v3 = num_params == 3 ? vm_get(thread, 2) : ng_null();
	if(num_params == 1) {
		printf("gameprop(%.*s)\n", (int)key.size, key.data);
	} else if(num_params == 2) {
		printf("gameprop(%.*s, ", (int)key.size, key.data);
		dump(v2, 0);
		printf(")\n");
	} else if(num_params == 3) {
		printf("gameprop(%.*s, ", (int)key.size, key.data);
		dump(v2, 0);
		printf(", ");
		dump(v3, 0);
		printf(")\n");
	}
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
	if (str_cequals(key, "sayline_mode")) {
		if(num_params == 1) {
			vm_push(thread, ng_integer(state->settings.SAYLINE_MODE));
			return 1;
		} else if(num_params == 2) {
			int value = to_int(vm_get(thread, 1));
			state->settings.SAYLINE_MODE = value;
			return 0;
		}
	}
	if (str_cequals(key, "autofade")) {
		int value = to_int(vm_get(thread, 1));
		state->scene.autofade = value;
		return 0;
	}
	if (str_cequals(key, "is_touch_active")) {
		vm_push(thread, ng_integer((state->scene.input_mode >> 23) & 1));
		return 1;
	}
	if (str_cequals(key, "is_mouse_active")) {
		// TODO:
		vm_push(thread, ng_integer(1));
		return 1;
	}
	if (str_cequals(key, "savegame_info")) {
		int32_t slot = ng_int(v2);
		ng_value_t dict = savegame_get_savegame_info(slot, 0);
		if (dict.type != NGNull) {
			vm_push(thread, dict);
			return 1;
		}
		vm_push_null(thread);
		return 1;
	}
	if (str_cequals(key, "savegame_exists")) {
		int32_t slot = ng_int(v2);
		ng_value_t dict = savegame_get_savegame_info(slot, 1);
		vm_push(thread, ng_integer(dict.type != NGNull));
		return 1;
	}
	fprintf(stderr, "TODO: gameprop(%.*s, %u)\n", (int)key.size, key.data, v2.type);
	vm_dump_callstack(thread);
	vm_push(thread, v2);
	return 1;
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

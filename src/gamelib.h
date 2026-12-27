static uint8_t app_is_fullscreen(void);
static void app_set_fullscreen(uint8_t fullscreen);
static ng_point_t backend_joystick_position(int32_t stick);
static ng_string_t best_scaled_filename(ng_string_t filename, float *return_scale);

static int32_t cmd_in_cutscene(dink_thread_t *thread, uint32_t num_params) {
	vm_push(thread, ng_integer(state->game.cutscene_id != 0));
	return 1;
}

static int32_t cmd_in_yack(dink_thread_t *thread, uint32_t num_params) {
	vm_push(thread, ng_integer(state->dialog.yack_started && !state->dialog.is_done));
	return 1;
}

static int32_t cmd_get_language(dink_thread_t *thread, uint32_t num_params) {
	vm_push(thread, ng_string(state->arena, state->game.language.data, state->game.language.size));
	return 1;
}

static int32_t cmd_set_language(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 1) {
		ng_string_t lang = ng_str(vm_get(thread, 0));
		scene_set_language(lang);
	} else {
		NG_ASSERT(0 && "Invalid number of parameters for setLanguage");
	}
	return 0;
}

static int32_t cmd_set_language_vo(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 1) {
		ng_string_t lang = ng_str(vm_get(thread, 0));
		if(!str_equals(lang, state->game.language_vo)) {
			state->game.language_vo = lang;
			audio_load_lang_bank();
		}
	} else {
		NG_ASSERT(0 && "Invalid number of parameters for setLanguageVO");
	}
	return 0;
}

static int32_t cmd_get_language_vo(dink_thread_t *thread, uint32_t num_params) {
	vm_push(thread, ng_string(state->arena, state->game.language_vo.data, state->game.language_vo.size));
	return 1;
}

static int32_t cmd_input_state(dink_thread_t *thread, uint32_t num_params) {
	if (num_params) {
		scene_input_state(ng_int(vm_get(thread, 0)));
		return 0;
	}
	if (state->scene.input_on_delay == 0)
		vm_push(thread, ng_integer(state->game.input_state));
	else
		vm_push(thread, ng_integer(0));
	return 1;
}

static int32_t cmd_string_to_key(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	ng_string_t s = ng_str(vm_get(thread, 0));
	int key = keyboard_str_to_key(s);
	// printf("stringToKey(%.*s) = %d\n", (int)s.size, s.data, key);
	vm_push(thread, ng_integer(key));
	return 1;
}

static int32_t cmd_start_yack(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t dialog = {0};
	entity_t *e1 = 0;
	entity_t *e2 = 0;
	if (num_params == 1) {
		dialog = ng_str(vm_get(thread, 0));
		e1 = state->scene.actor;
	} else if (num_params == 3) {
		e1 = vm_get_entity(thread, 0);
		e2 = vm_get_entity(thread, 1);
		dialog = ng_str(vm_get(thread, 2));
	} else {
		NG_ASSERT(0 && "Invalid number of parameters for startYack");
	}
	dlg_start(dialog, e1, e2);
	return 0;
}

static int32_t cmd_define_achievement(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t name = ng_str(vm_get(thread, 0));
	ng_dictionary_t *props = ng_dict(vm_get(thread, 1));
	achievements_define(name, props);
	vm_push(thread, ng_integer(1));
	return 1;
}

static int32_t cmd_mark_achievement(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t name = ng_str(vm_get(thread, 0));
	ng_string_t collect = num_params == 2 ? ng_str(vm_get(thread, 1)) : NG_STR_EMPTY();
	if(name.size) {
		achievements_mark(name, collect);
	}
	return 0;
}

static int32_t cmd_achievement_progress(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;
	ng_string_t name = ng_str(vm_get(thread, 0));
	float progress = achievements_get_progress(name);
	vm_push(thread, ng_float(progress));
	return 1;
}

static int32_t cmd_create_font(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t name = ng_str(vm_get(thread, 0));
	float size = to_float(vm_get(thread, 1));
	float outline = num_params >= 3 ? to_float(vm_get(thread, 2)) : 0.f;
	ng_font_t *font = font_create(name, size, outline);
	printf("Created font: %.*s %p, size=%f\n", (int)name.size, name.data, font, size);
	vm_push(thread, ng_pointer(font));
	return 1;
}

static int32_t cmd_font_props(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t font_value = vm_get(thread, 0);
	ng_value_t props_value = vm_get(thread, 1);
	NG_ASSERT(font_value.type == NGNatPtr && "fontProps expects a font");
	NG_ASSERT(props_value.type == NGDictionary && "fontProps expects a property dictionary");
	ng_font_t *font = ng_ptr(font_value);
	ng_dictionary_t *props = ng_dict(props_value);
	NG_ASSERT(font && props);

	uint8_t changed = 0;
	ng_value_t value = ng_dict_get(props, NG_STRING("spacing"));
	if (value.type != NGNull) {
		font->spacing = to_float(value);
		changed = 1;
	}
	value = ng_dict_get(props, NG_STRING("lineSpacing"));
	if (value.type != NGNull) {
		font->line_spacing = to_float(value);
		font->has_line_spacing = 1;
		changed = 1;
	}
	value = ng_dict_get(props, NG_STRING("baseLine"));
	if (value.type != NGNull) {
		font->baseline = to_float(value);
		changed = 1;
	}
	value = ng_dict_get(props, NG_STRING("indent"));
	if (value.type != NGNull) {
		font->indent = to_int(value);
		changed = 1;
	}
	if (changed) font->props_gen++;
	return 0;
}

static int32_t cmd_font_add_image(dink_thread_t *thread, uint32_t num_params) {
	ng_font_t *font = ng_ptr(vm_get(thread, 0));
	ng_string_t codepoint = ng_str(vm_get(thread, 1));
	ng_string_t img_name = ng_str(vm_get(thread, 2));
	ng_point_t offset = ng_pt(vm_get(thread, 3));
	int advance = to_int(vm_get(thread, 4));
	font_add_image(state->arena, font, codepoint, img_name, offset, advance);
	return 0;
}

static int32_t cmd_refresh_ui(dink_thread_t *thread, uint32_t num_params) {
	int32_t refresh_state = num_params >= 1 ? to_int(vm_get(thread, 0)) : 0;
	scene_refresh_ui(refresh_state);
	return 0;
}

static int32_t cmd_translate(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t value = vm_get(thread, 0);
	ng_string_t translated_text;
	if (value.type == NGNull) {
		vm_push_null(thread);
		return 1;
	} else if (value.type == NGInteger || value.type == NGFloat) {
		int text_id = to_int(value);
		translated_text = translate_id(state->arena, text_id);
	} else if (value.type == NGString) {
		ng_string_t text = ng_str(value);
		translated_text = translate_text(state->arena, text);
	} else {
		NG_ASSERT(0 && "Invalid type for translate");
	}
	vm_push(thread, ng_string(state->arena, translated_text.data, translated_text.size));
	return 1;
}

static int32_t cmd_freeze_game(dink_thread_t *thread, uint32_t num_params) {
	if (!num_params) {
		vm_push(thread, ng_integer(state->game.game_running_state >> 3 & 1));
		return 1;
	}

	scene_freeze_game(to_int(vm_get(thread, 0)));
	return 0;
}

static int32_t cmd_game_fullscreen(dink_thread_t *thread, uint32_t num_params) {
	if (!num_params) {
		vm_push(thread, ng_integer(app_is_fullscreen()));
		return 1;
	}
	ng_value_t state = vm_get(thread, 0);
	app_set_fullscreen(to_int(state));
	return 0;
}

static int32_t cmd_overlay_color(dink_thread_t *thread, uint32_t num_params) {
	color_t color = color_from_argb(to_int(vm_get(thread, 0)));
	state->scene.room_overlay_color = color;
	return 0;
}

static int32_t cmd_walkbox_settings(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t props_table = vm_get(thread, 0);

	if (ng_dict_has_key(ng_dict(props_table), NG_STRING("longEdgeLength"))) {
		ng_value_t val = ng_dict_get(ng_dict(props_table), NG_STRING("longEdgeLength"));
		if (val.type == NGFloat || val.type == NGInteger) {
			state->wb_long_edge_length = to_float(val);
		}
	}

	if (ng_dict_has_key(ng_dict(props_table), NG_STRING("edgeSlidingLimit"))) {
		ng_value_t val = ng_dict_get(ng_dict(props_table), NG_STRING("edgeSlidingLimit"));
		if (val.type == NGFloat || val.type == NGInteger) {
			state->wb_edge_sliding_limit = to_float(val);
		}
	}

	if (ng_dict_has_key(ng_dict(props_table), NG_STRING("edgeSlidingMargin"))) {
		ng_value_t val = ng_dict_get(ng_dict(props_table), NG_STRING("edgeSlidingMargin"));
		if (val.type == NGFloat || val.type == NGInteger) {
			state->wb_edge_sliding_margin = to_float(val);
		}
	}

	if (ng_dict_has_key(ng_dict(props_table), NG_STRING("edgeSlidingDeadzone"))) {
		ng_value_t val = ng_dict_get(ng_dict(props_table), NG_STRING("edgeSlidingDeadzone"));
		if (val.type == NGFloat || val.type == NGInteger) {
			state->wb_edge_sliding_deadzone = to_float(val);
		}
	}

	return 0;
}

static int32_t cmd_room_fadein(dink_thread_t *thread, uint32_t num_params) {
	float duration = to_float(vm_get(thread, 0));
	color_t transparent = {0.0f, 0.0f, 0.0f, 0.0f};
	scene_fade_color_to(transparent, duration);
	return 0;
}

static int32_t cmd_room_fadeout(dink_thread_t *thread, uint32_t num_params) {
	float duration = to_float(vm_get(thread, 0));
	color_t black = {0.0f, 0.0f, 0.0f, 1.0f};
	scene_fade_color_to(black, duration);
	return 0;
}

static int32_t cmd_cutscene(dink_thread_t *thread, uint32_t num_params) {
	NG_ASSERT(state->game.cutscene_id == 0 && "cutscene called while another cutscene is running");

	dink_func_closure_t *main = ng_func(vm_get(thread, 0));
	ng_value_t override = num_params == 2 ? vm_get(thread, 1) : ng_null();
	vm_call_root_func(NG_STRING("_startCutscene"), 0);

	state->game.cutscene_override_code = override;
	state->game.doing_override = 0;
	state->game.cutscene_id = vm_start_thread(main);

	return 0;
}

static int32_t cmd_is_savegame(dink_thread_t *thread, uint32_t num_params) {
	int32_t slot = to_int(vm_get(thread, 0));
	bool exists = savegame_does_load_game_exist(NG_STRING("Savegame"), slot);
	vm_push(thread, ng_integer(exists));
	return 1;
}

static int32_t cmd_quick_message(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t text = num_params >= 1 ? ng_str(vm_get(thread, 0)) : (ng_string_t){0, 0};
	float time = num_params == 2 ? to_float(vm_get(thread, 1)) : 1.0f;
	scene_debug_quick_message(text, time);
	return 0;
}

static int32_t cmd_is_key_down(dink_thread_t *thread, uint32_t num_params) {
	int32_t key = to_int(vm_get(thread, 0));
	if(key >= 0 && key < NG_ARRAY_SIZE(state->input.keys_down)) {
		vm_push(thread, ng_integer(state->input.keys_down[key]));
	} else {
		fprintf(stderr, "Invalid key index: 0x%x\n", key);
		vm_push(thread, ng_integer(0));
	}
	return 1;
}

static int32_t cmd_send_key(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	uint32_t combined_key = (uint32_t)to_int(vm_get(thread, 0));
	uint32_t modifiers = combined_key & (uint32_t)(kNGKeyModifierShift | kNGKeyModifierControl | kNGKeyModifierAlt | kNGKeyModifierCommand);
	scene_key_down(combined_key & ~modifiers, modifiers);
	return 0;
}

static int32_t cmd_cutscene_do_override(dink_thread_t *thread, uint32_t num_params) {
	scene_skip_cutscene();
	vm_push(thread, ng_integer(1));
	return 1;
}

static int32_t cmd_save_game(dink_thread_t *thread, uint32_t num_params) {
	int32_t slot = to_int(vm_get(thread, 0));
	savegame_save_to_slot(slot);
	vm_push_null(thread);
	return 1;
}

static int32_t cmd_load_game(dink_thread_t *thread, uint32_t num_params) {
	int32_t slot = to_int(vm_get(thread, 0));

	if (slot < 0) {
		ng_string_t str = NG_STRING("Slot out of range.");
		vm_push(thread, ng_string(state->arena, str.data, str.size));
		return 1;
	}

	savegame_load_from_slot(slot);

	vm_push_null(thread);
	return 1;
}

static int32_t cmd_copy_game(dink_thread_t *thread, uint32_t num_params) {
	int32_t from_slot = to_int(vm_get(thread, 0));
	int32_t to_slot = to_int(vm_get(thread, 1));

	if (from_slot < 0 || to_slot < 0) {
		ng_string_t str = NG_STRING("Slot out of range.");
		vm_push(thread, ng_string(state->arena, str.data, str.size));
		return 1;
	}

	ng_string_t error = savegame_copy_game(from_slot, to_slot);
	if (error.size) {
		fprintf(stderr, "%.*s\n", (int)error.size, error.data);
		vm_push(thread, ng_string(state->arena, error.data, error.size));
		return 1;
	}

	vm_push_null(thread);
	return 1;
}

static int32_t cmd_room_for_id(dink_thread_t *thread, uint32_t num_params) {
	int32_t id = to_int(vm_get(thread, 0));
	ng_room_t *room = room_by_id(id);
	if (room) {
		vm_push(thread, room->table);
	} else {
		vm_push_null(thread);
	}
	return 1;
}

static int32_t cmd_joystick_position(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	int32_t stick = to_int(vm_get(thread, 0));
	ng_point_t p = backend_joystick_position(stick);
	vm_push(thread, ng_point(p.x, p.y));
	return 1;
}

static int32_t cmd_pause_game(dink_thread_t *thread, uint32_t num_params) {
	if (!num_params) {
		vm_push(thread, ng_integer(state->game.game_running_state >> 7 & 1));
		return 1;
	}

	scene_pause_game(to_int(vm_get(thread, 0)), 0x80);
	return 0;
}

static int32_t cmd_yack_choice(dink_thread_t *thread, uint32_t num_params) {
	int32_t choice_index = to_int(vm_get(thread, 0));
	int32_t result = dlg_choose_choice(choice_index);
	vm_push(thread, ng_integer(result));
	return 1;
}

static int32_t cmd_joystick_vibrate(dink_thread_t *thread, uint32_t num_params) {
	if ((state->scene.input_mode >> 24) & 1) {
		int32_t channels = to_int(vm_get(thread, 0));
		float duration = to_float(vm_get(thread, 1));
		float amplitudes[0x20];
		uint32_t count = 0;
		if (num_params >= 3) {
			count = num_params - 2;
			if (count > 0x20)
				count = 0x20;
			for (uint32_t i = 0; i < count; i++)
				amplitudes[i] = to_float(vm_get(thread, 2 + i));
		}
		backend_joystick_vibrate(channels, duration, amplitudes, count);
	}
	return 0;
}

static inline float ng_color_channel_u32(uint32_t c, int shift) {
	return ((c >> shift) & 0xFF) / 255.0f;
}

static void ng_color4_from_u32_arg(ng_value_t arg, float out[4], const float def[4]) {
	if (arg.type == NGNull) {
		memcpy(out, def, sizeof(float) * 4);
		return;
	}
	uint32_t c = (uint32_t)to_int(arg);
	out[0] = ng_color_channel_u32(c, 16);
	out[1] = ng_color_channel_u32(c, 8);
	out[2] = ng_color_channel_u32(c, 0);
	out[3] = ng_color_channel_u32(c, 24);
}

static int32_t cmd_lighting_filter(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 1) {
		state->scene.lighting.enabled = to_int(vm_get(thread, 0)) != 0;
		return 0;
	}
	if (num_params == 3) {
		state->scene.lighting.enabled = to_int(vm_get(thread, 0)) != 0;
		ng_color4_from_u32_arg(vm_get(thread, 1), state->scene.lighting.ambient_factor, state->scene.lighting.ambient_factor);
		ng_color4_from_u32_arg(vm_get(thread, 2), state->scene.lighting.dynamic_factor, state->scene.lighting.dynamic_factor);
		return 0;
	}

	state->scene.lighting.enabled = to_int(vm_get(thread, 0)) != 0;
	ng_color4_from_u32_arg(vm_get(thread, 1), state->scene.lighting.ambient_factor, state->scene.lighting.ambient_factor);
	ng_color4_from_u32_arg(vm_get(thread, 2), state->scene.lighting.dynamic_factor, state->scene.lighting.dynamic_factor);
	ng_color4_from_u32_arg(vm_get(thread, 3), state->scene.lighting.shadow_color, state->scene.lighting.shadow_color);
	ng_color4_from_u32_arg(vm_get(thread, 4), state->scene.lighting.midtone_color, state->scene.lighting.midtone_color);
	ng_color4_from_u32_arg(vm_get(thread, 5), state->scene.lighting.highlight_color, state->scene.lighting.highlight_color);
	state->scene.lighting.highlight_intensity = to_float(vm_get(thread, 6));
	state->scene.lighting.highlight_power = to_float(vm_get(thread, 7));
	return 0;
}

static int32_t cmd_yack_do_override(dink_thread_t *thread, uint32_t num_params) {
	dlg_skip_yack();
	vm_push(thread, ng_integer(1));
	return 1;
}

static int32_t cmd_end_yack(dink_thread_t *thread, uint32_t num_params) {
	scene_end_yack();
	return 0;
}

static int32_t cmd_pause_yack(dink_thread_t *thread, uint32_t num_params) {
	int state = to_int(vm_get(thread, 0));
	dlg_pause_yack(state);
	return 0;
}

static int32_t cmd_emitter_prop(dink_thread_t *thread, uint32_t num_params) {
	(void)thread;
	(void)num_params;
	return 0;
}

static int32_t cmd_stan_overlay_image(dink_thread_t *thread, uint32_t num_params) {
	(void)thread;
	if (num_params != 1 && num_params != 2) {
		// erreur / aide comme dans l'original: stanOverlayImage(imageName [, scale])
		return -1;
	}
	ng_string_t name = num_params >= 1 ? str_trim_start(ng_str(vm_get(thread, 0))) : (ng_string_t){0, 0};
	if (name.size == 0) {
		state->scene.stan_overlay_image = NULL;
		return 0;
	}

	state->scene.stan_overlay_image = room_image(state->arena, name);

	if (num_params >= 2) {
		float s = to_float(vm_get(thread, 1));
		state->scene.stan_overlay_scale = (ng_point_t){s, s};
	} else if (state->scene.stan_overlay_scale.x == 0.0f && state->scene.stan_overlay_scale.y == 0.0f) {
		state->scene.stan_overlay_scale = (ng_point_t){1.0f, 1.0f};
	}
	return 0;
}

static int32_t cmd_overlay_flash_color(dink_thread_t *thread, uint32_t num_params) {
	color_t color = color_from_value(vm_get(thread, 0));
	float time = to_float(vm_get(thread, 1));
	scene_overlay_flash_color(color, time);
	return 0;
}

static int32_t cmd_distortion_filter(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	ng_value_t props = vm_get(thread, 0);
	if (props.type != NGDictionary) {
		fprintf(stderr, "distortionFilter expects a dictionary\n");
		vm_dump_callstack(thread);
		return 0;
	}

	ng_dictionary_t *dict = ng_dict(props);
	if (!state->scene.distortion.configured) {
		state->scene.distortion.configured = true;
		state->scene.distortion.amount = 4.0f;
		state->scene.distortion.frequency = (ng_point_t){10.0f, 10.0f};
		state->scene.distortion.amplitude = (ng_point_t){1.0f, 1.0f};
		state->scene.distortion.speed = (ng_point_t){1.0f, 1.0f};
	}
	if (ng_dict_has_key(dict, NG_STRING("enabled")))
		state->scene.distortion.enabled = to_int(ng_dict_get(dict, NG_STRING("enabled"))) != 0;
	if (ng_dict_has_key(dict, NG_STRING("amount")))
		state->scene.distortion.amount = to_float(ng_dict_get(dict, NG_STRING("amount")));
	if (ng_dict_has_key(dict, NG_STRING("frequency")))
		state->scene.distortion.frequency = ng_dict_point_or(dict, NG_STRING("frequency"), (ng_point_t){0.0f, 0.0f});
	if (ng_dict_has_key(dict, NG_STRING("amplitude")))
		state->scene.distortion.amplitude = ng_dict_point_or(dict, NG_STRING("amplitude"), (ng_point_t){0.0f, 0.0f});
	if (ng_dict_has_key(dict, NG_STRING("speed")))
		state->scene.distortion.speed = ng_dict_point_or(dict, NG_STRING("speed"), (ng_point_t){0.0f, 0.0f});
	return 0;
}

static int32_t cmd_spyglass_filter(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	ng_value_t props = vm_get(thread, 0);
	if (props.type != NGDictionary) {
		fprintf(stderr, "spyglassFilter expects a dictionary\n");
		vm_dump_callstack(thread);
		return 0;
	}

	ng_dictionary_t *dict = ng_dict(props);
	if (ng_dict_has_key(dict, NG_STRING("enabled")))
		state->scene.spyglass.enabled = to_int(ng_dict_get(dict, NG_STRING("enabled"))) != 0;

	state->scene.spyglass.iris_radius = ng_dict_has_key(dict, NG_STRING("radius"))
										   ? to_float(ng_dict_get(dict, NG_STRING("radius")))
										   : 0.9f;
	if (ng_dict_has_key(dict, NG_STRING("origin"))) {
		state->scene.spyglass.iris_origin =
			ng_dict_point_or(dict, NG_STRING("origin"), (ng_point_t){0.0f, 0.0f});
	} else {
		ng_point_t screen_size;
		scene_screen_size(&screen_size, LAYOUT_POINTS);
		state->scene.spyglass.iris_origin = (ng_point_t){screen_size.x * 0.5f, screen_size.y * 0.5f};
	}
	state->scene.spyglass.iris_color = ng_dict_has_key(dict, NG_STRING("color"))
										  ? color_from_argb(to_int(ng_dict_get(dict, NG_STRING("color"))))
										  : (color_t){0.0f, 0.0f, 0.0f, 1.0f};
	state->scene.spyglass.distortion = ng_dict_has_key(dict, NG_STRING("distortion"))
										  ? to_float(ng_dict_get(dict, NG_STRING("distortion")))
										  : 0.05f;
	state->scene.spyglass.overlay_color = (color_t){1.0f, 1.0f, 1.0f, 1.0f};
	if (ng_dict_has_key(dict, NG_STRING("overlay")))
		state->scene.spyglass.overlay_color.a = to_float(ng_dict_get(dict, NG_STRING("overlay")));
	return 0;
}

static int32_t cmd_key_to_string(dink_thread_t *thread, uint32_t num_params) {
	int32_t key = to_int(vm_get(thread, 0));
	const char* str = keyboard_key_to_str(key);
	vm_push(thread, NG_STR(state->arena, str));
	return 1;
}

static int32_t cmd_overlay_lightning(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	color_t color = color_from_argb((uint32_t)to_int(vm_get(thread, 0)));
	float intensity = to_float(vm_get(thread, 1));
	float flicker = to_float(vm_get(thread, 2));
	float time = to_float(vm_get(thread, 3));
	scene_overlay_lightning(color, intensity, flicker, time);
	return 0;
}

static int32_t cmd_font_prop(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	ng_font_t *font = ng_ptr(vm_get(thread, 0));
	ng_string_t prop = ng_str(vm_get(thread, 1));
	if(str_cequals(prop, "height")) {
		vm_push(thread, ng_integer(font->line_spacing));
		return 1;
	}
	return 0;
}

static void gamelib_init(void) {
	vm_add_native_func("inCutscene", 0, 0, cmd_in_cutscene);
	vm_add_native_func("inYack", 0, 0, cmd_in_yack);
	vm_add_native_func("setLanguage", 1, 1, cmd_set_language);
	vm_add_native_func("setLanguageVO", 1, 1, cmd_set_language_vo);
	vm_add_native_func("getLanguage", 0, 0, cmd_get_language);
	vm_add_native_func("getLanguageVO", 0, 0, cmd_get_language_vo);
	vm_add_native_func("inputState", 0, 1, cmd_input_state);
	vm_add_native_func("stringToKey", 1, 1, cmd_string_to_key);
	vm_add_native_func("startYack", 1, 3, cmd_start_yack);
	vm_add_native_func("defineAchievement", 2, 2, cmd_define_achievement);
	vm_add_native_func("markAchievement", 1, 2, cmd_mark_achievement);
	vm_add_native_func("achievementProgress", 1, 1, cmd_achievement_progress);
	vm_add_native_func("createFont", 1, 3, cmd_create_font);
	vm_add_native_func("fontProps", 2, 2, cmd_font_props);
	vm_add_native_func("fontAddImage", 5, 5, cmd_font_add_image);
	vm_add_native_func("refreshUI", 0, 1, cmd_refresh_ui);
	vm_add_native_func("translate", 1, 1, cmd_translate);
	vm_add_native_func("freezeGame", 0, 1, cmd_freeze_game);
	vm_add_native_func("gameFullscreen", 0, 1, cmd_game_fullscreen);
	vm_add_native_func("overlayColor", 1, 1, cmd_overlay_color);
	vm_add_native_func("walkboxSettings", 1, 1, cmd_walkbox_settings);
	vm_add_native_func("roomFadein", 1, 1, cmd_room_fadein);
	vm_add_native_func("roomFadeout", 1, 1, cmd_room_fadeout);
	vm_add_native_func("cutscene", 1, 2, cmd_cutscene);
	vm_add_native_func("isSavegame", 1, 1, cmd_is_savegame);
	vm_add_native_func("saveGame", 1, 1, cmd_save_game);
	vm_add_native_func("loadGame", 1, 1, cmd_load_game);
	vm_add_native_func("copyGame", 2, 2, cmd_copy_game);
	vm_add_native_func("quickMessage", 1, 2, cmd_quick_message);
	vm_add_native_func("iskeydown", 1, 1, cmd_is_key_down);
	vm_add_native_func("send_key", 1, 1, cmd_send_key);
	vm_add_native_func("cutsceneDoOverride", 0, 0, cmd_cutscene_do_override);
	vm_add_native_func("roomForID", 1, 1, cmd_room_for_id);
	vm_add_native_func("joystickPosition", 1, 1, cmd_joystick_position);
	vm_add_native_func("pauseGame", 0, 1, cmd_pause_game);
	vm_add_native_func("yackChoice", 1, 1, cmd_yack_choice);
	vm_add_native_func("joystickVibrate", 2, 0x63, cmd_joystick_vibrate);
	vm_add_native_func("yackDoOverride", 0, 0, cmd_yack_do_override);
	vm_add_native_func("endYack", 0, 0, cmd_end_yack);
	vm_add_native_func("pauseYack", 1, 1, cmd_pause_yack);
	vm_add_native_func("emitterProp", 3, 5, cmd_emitter_prop);
	vm_add_native_func("overlayFlashColor", 2, 2, cmd_overlay_flash_color);
	vm_add_native_func("distortionFilter", 1, 1, cmd_distortion_filter);
	vm_add_native_func("lightingFilter", 1, 8, cmd_lighting_filter);
	vm_add_native_func("spyglassFilter", 1, 1, cmd_spyglass_filter);
	vm_add_native_func("stanOverlayImage", 1, 2, cmd_stan_overlay_image);
	vm_add_native_func("keyToString", 1, 1, cmd_key_to_string);
	vm_add_native_func("overlayLightning", 4, 4, cmd_overlay_lightning);
	vm_add_native_func("fontProp", 2, 2, cmd_font_prop);
}

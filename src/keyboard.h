static void keyboard_map_key(uint32_t key, uint32_t game_key) {
	NG_ASSERT(key < 356);
	state->input.keys[key] = game_key;
	state->input.inv_keys[game_key] = key;
}

static ng_modifier_key_t keyboard_translate_modifiers(uint32_t modifiers) {
	ng_modifier_key_t modifierKey = kNGKeyModifierNone;

	if (state->input.modifier_keys[0].pattern & modifiers)
		modifierKey = state->input.modifier_keys[0].modifier_key;

	if (state->input.modifier_keys[1].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[1].modifier_key;

	if (state->input.modifier_keys[2].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[2].modifier_key;

	if (state->input.modifier_keys[3].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[3].modifier_key;

	if (state->input.modifier_keys[4].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[4].modifier_key;

	if (state->input.modifier_keys[5].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[5].modifier_key;

	if (state->input.modifier_keys[6].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[6].modifier_key;

	if (state->input.modifier_keys[7].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[7].modifier_key;

	if (state->input.modifier_keys[8].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[8].modifier_key;

	if (state->input.modifier_keys[9].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[9].modifier_key;

	if (state->input.modifier_keys[0xa].pattern & modifiers)
		modifierKey |= state->input.modifier_keys[0xa].modifier_key;

	if (!(state->input.modifier_keys[0xb].pattern & modifiers))
		return modifierKey;

	return modifierKey | state->input.modifier_keys[0xb].modifier_key;
}

static void append_str(char* buf, size_t buf_size, const char* s) {
    size_t len = strlen(buf);
    if (len + 1 < buf_size) {
        strncat(buf, s, buf_size - len - 1);
    }
}

static const char* key_to_str(int32_t key) {
    uint32_t k = (uint32_t)key;

    static char g_key_buffer[256];

    if (k & kNGKeyModifierShift) {
        append_str(g_key_buffer, sizeof(g_key_buffer), "shift+");
    }
    if (k & kNGKeyModifierControl) {
        append_str(g_key_buffer, sizeof(g_key_buffer), "control+");
    }
    if (k & kNGKeyModifierAlt) {
        append_str(g_key_buffer, sizeof(g_key_buffer), "alt+");
    }
    if (k & kNGKeyModifierCommand) {
        append_str(g_key_buffer, sizeof(g_key_buffer), "command+");
    }

    int32_t base_key = (int32_t)(k & 0xfff0ffff);

    switch (base_key) {
        case 0x08: append_str(g_key_buffer, sizeof(g_key_buffer), "backspace"); return g_key_buffer;
        case 0x09: append_str(g_key_buffer, sizeof(g_key_buffer), "tab");       return g_key_buffer;
        case 0x0a: append_str(g_key_buffer, sizeof(g_key_buffer), "return");    return g_key_buffer;
        case 0x1b: append_str(g_key_buffer, sizeof(g_key_buffer), "esc");       return g_key_buffer;
        case 0x20: append_str(g_key_buffer, sizeof(g_key_buffer), "space");     return g_key_buffer;
        case 0x2c: append_str(g_key_buffer, sizeof(g_key_buffer), "comma");     return g_key_buffer;
        case 0x2d: append_str(g_key_buffer, sizeof(g_key_buffer), "minus");     return g_key_buffer;
        case 0x2e: append_str(g_key_buffer, sizeof(g_key_buffer), "period");    return g_key_buffer;

        case 0x30: append_str(g_key_buffer, sizeof(g_key_buffer), "0"); return g_key_buffer;
        case 0x31: append_str(g_key_buffer, sizeof(g_key_buffer), "1"); return g_key_buffer;
        case 0x32: append_str(g_key_buffer, sizeof(g_key_buffer), "2"); return g_key_buffer;
        case 0x33: append_str(g_key_buffer, sizeof(g_key_buffer), "3"); return g_key_buffer;
        case 0x34: append_str(g_key_buffer, sizeof(g_key_buffer), "4"); return g_key_buffer;
        case 0x35: append_str(g_key_buffer, sizeof(g_key_buffer), "5"); return g_key_buffer;
        case 0x36: append_str(g_key_buffer, sizeof(g_key_buffer), "6"); return g_key_buffer;
        case 0x37: append_str(g_key_buffer, sizeof(g_key_buffer), "7"); return g_key_buffer;
        case 0x38: append_str(g_key_buffer, sizeof(g_key_buffer), "8"); return g_key_buffer;
        case 0x39: append_str(g_key_buffer, sizeof(g_key_buffer), "9"); return g_key_buffer;

        case 0x3d: append_str(g_key_buffer, sizeof(g_key_buffer), "equals");    return g_key_buffer;
        case 0x5c: append_str(g_key_buffer, sizeof(g_key_buffer), "backslash"); return g_key_buffer;
        case 0x60: append_str(g_key_buffer, sizeof(g_key_buffer), "backtick");  return g_key_buffer;

        case 0x82: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad1"); return g_key_buffer;
        case 0x83: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad2"); return g_key_buffer;
        case 0x84: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad3"); return g_key_buffer;
        case 0x85: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad4"); return g_key_buffer;
        case 0x86: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad5"); return g_key_buffer;
        case 0x87: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad6"); return g_key_buffer;
        case 0x88: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad7"); return g_key_buffer;
        case 0x89: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad8"); return g_key_buffer;
        case 0x8a: append_str(g_key_buffer, sizeof(g_key_buffer), "keypad9"); return g_key_buffer;

        case 0x8b: append_str(g_key_buffer, sizeof(g_key_buffer), "home");     return g_key_buffer;
        case 0x8c: append_str(g_key_buffer, sizeof(g_key_buffer), "pageup");   return g_key_buffer;
        case 0x8d: append_str(g_key_buffer, sizeof(g_key_buffer), "delete");   return g_key_buffer;
        case 0x8e: append_str(g_key_buffer, sizeof(g_key_buffer), "end");      return g_key_buffer;
        case 0x8f: append_str(g_key_buffer, sizeof(g_key_buffer), "pagedown"); return g_key_buffer;
        case 0x90: append_str(g_key_buffer, sizeof(g_key_buffer), "right");    return g_key_buffer;
        case 0x91: append_str(g_key_buffer, sizeof(g_key_buffer), "left");     return g_key_buffer;
        case 0x92: append_str(g_key_buffer, sizeof(g_key_buffer), "down");     return g_key_buffer;
        case 0x93: append_str(g_key_buffer, sizeof(g_key_buffer), "up");       return g_key_buffer;
        case 0xa6: append_str(g_key_buffer, sizeof(g_key_buffer), "plus");     return g_key_buffer;

        case 0x4001: append_str(g_key_buffer, sizeof(g_key_buffer), "buttonx");      return g_key_buffer;
        case 0x4002: append_str(g_key_buffer, sizeof(g_key_buffer), "buttona");      return g_key_buffer;
        case 0x4003: append_str(g_key_buffer, sizeof(g_key_buffer), "buttonb");      return g_key_buffer;
        case 0x4004: append_str(g_key_buffer, sizeof(g_key_buffer), "buttony");      return g_key_buffer;
        case 0x4005: append_str(g_key_buffer, sizeof(g_key_buffer), "bumperleft");   return g_key_buffer;
        case 0x4006: append_str(g_key_buffer, sizeof(g_key_buffer), "bumperright");  return g_key_buffer;
        case 0x4007: append_str(g_key_buffer, sizeof(g_key_buffer), "triggerright"); return g_key_buffer;
        case 0x4008: append_str(g_key_buffer, sizeof(g_key_buffer), "triggerleft");  return g_key_buffer;
        case 0x4009: append_str(g_key_buffer, sizeof(g_key_buffer), "buttonstart");  return g_key_buffer;
        case 0x400a: append_str(g_key_buffer, sizeof(g_key_buffer), "buttonback");   return g_key_buffer;
        case 0x400b: append_str(g_key_buffer, sizeof(g_key_buffer), "stickleft");    return g_key_buffer;
        case 0x400c: append_str(g_key_buffer, sizeof(g_key_buffer), "stickright");   return g_key_buffer;
        case 0x400d: append_str(g_key_buffer, sizeof(g_key_buffer), "mouseleft");    return g_key_buffer;
        case 0x400e: append_str(g_key_buffer, sizeof(g_key_buffer), "mousemiddle");  return g_key_buffer;
        case 0x400f: append_str(g_key_buffer, sizeof(g_key_buffer), "mouseright");   return g_key_buffer;
        case 0x4010: append_str(g_key_buffer, sizeof(g_key_buffer), "dpadup");       return g_key_buffer;
        case 0x4011: append_str(g_key_buffer, sizeof(g_key_buffer), "dpadright");    return g_key_buffer;
        case 0x4012: append_str(g_key_buffer, sizeof(g_key_buffer), "dpaddown");     return g_key_buffer;
        case 0x4013: append_str(g_key_buffer, sizeof(g_key_buffer), "dpadleft");     return g_key_buffer;

        default:
            break;
    }

    if (base_key != 0 && isalnum((unsigned char)base_key)) {
        size_t len = strlen(g_key_buffer);
        if (len + 2 < sizeof(g_key_buffer)) {
            g_key_buffer[len] = (char)base_key;
            g_key_buffer[len + 1] = '\0';
        }
    }

    return g_key_buffer;
}

static int32_t str_to_key(ng_string_t str) {
	static struct {
		const char *str;
		int method; // 0=start, 1=end
		int key;
	} _str_to_key[] = {
		{"control+", 0, kNGKeyModifierControl},
		{"shift+", 0, kNGKeyModifierShift},
		{"option+", 0, kNGKeyModifierAlt},
		{"alt+", 0, kNGKeyModifierAlt},
		{"command+", 0, kNGKeyModifierCommand},
		{"esc", 1, kNGKeyEscape},
		{"period", 1, kNGKeyPeriod},
		{"comma", 1, kNGKeyComma},
		{"tab", 1, kNGKeyTab},
		{"space", 1, kNGKeySpace},
		{"return", 1, kNGKeyReturn},
		{"backtick", 1, kNGKeyBackQuote},
		{"backslash", 1, kNGKeyBackSlash},
		{"num0", 1, kNGKey0},
		{"num1", 1, kNGKey1},
		{"num2", 1, kNGKey2},
		{"num3", 1, kNGKey3},
		{"num4", 1, kNGKey4},
		{"num5", 1, kNGKey5},
		{"num6", 1, kNGKey6},
		{"num7", 1, kNGKey7},
		{"num8", 1, kNGKey8},
		{"num9", 1, kNGKey9},
		{"keypad1", 1, kNGKeyKeyPad1},
		{"keypad2", 1, kNGKeyKeyPad2},
		{"keypad3", 1, kNGKeyKeyPad3},
		{"keypad4", 1, kNGKeyKeyPad4},
		{"keypad5", 1, kNGKeyKeyPad5},
		{"keypad6", 1, kNGKeyKeyPad6},
		{"keypad7", 1, kNGKeyKeyPad7},
		{"keypad8", 1, kNGKeyKeyPad8},
		{"keypad9", 1, kNGKeyKeyPad9},
		{"home", 1, kNGKeyHome},
		{"pageup", 1, kNGKeyPageUp},
		{"pagedown", 1, kNGKeyPageDown},
		{"delete", 1, kNGKeyDelete},
		{"backspace", 1, kNGKeyBackspace},
		{"end", 1, kNGKeyEnd},
		{"minus", 1, kNGKeyMinus},
		{"plus", 1, kNGKeyPlus},
		{"equals", 1, kNGKeyEquals},
		{"equal", 1, kNGKeyEquals},
		{"mouseleft", 1, kNGMouseLeft},
		{"mousemiddle", 1, kNGMouseMiddle},
		{"mouseright", 1, kNGMouseRight},
		{"buttona", 1, kNGButtonA},
		{"buttonb", 1, kNGButtonB},
		{"buttonx", 1, kNGButtonX},
		{"buttony", 1, kNGButtonY},
		{"buttonup", 1, kNGDirectionPadUp},
		{"buttondown", 1, kNGDirectionPadDown},
		{"buttonleft", 1, kNGDirectionPadLeft},
		{"buttonright", 1, kNGDirectionPadRight},
		{"bumperleft", 1, kNGButtonLeftBumper},
		{"bumperright", 1, kNGButtonRightBumper},
		{"buttonstart", 1, kNGButtonStart},
		{"buttonback", 1, kNGButtonBack},
		{"stickleft", 1, kNGButtonLeftStick},
		{"stickright", 1, kNGButtonRightStick},
		{"triggerright", 1, kNGButtonRightTrigger},
		{"triggerleft", 1, kNGButtonLeftTrigger},
		{"dpadup", 1, kNGDirectionPadUp},
		{"dpaddown", 1, kNGDirectionPadDown},
		{"dpadleft", 1, kNGDirectionPadLeft},
		{"dpadright", 1, kNGDirectionPadRight},
		{"right", 1, kNGKeyRightArrow},
		{"left", 1, kNGKeyLeftArrow},
		{"down", 1, kNGKeyDownArrow},
		{"up", 1, kNGKeyUpArrow}};

	int key = 0;
	for (uint32_t i = 0; i < NG_ARRAY_SIZE(_str_to_key); i++) {
		if (_str_to_key[i].method == 0) {
			if (str_contains_cstr(str, _str_to_key[i].str)) {
				key |= _str_to_key[i].key;
			}
		} else if (str_cends_with(str, _str_to_key[i].str)) {
			key |= _str_to_key[i].key;
		}
	}

	if(str.size == 1 || (str.size > 1 && str.data[str.size - 2] == '+')) {
		key |= (int)tolower(str.data[str.size - 1]);
	}
	
	printf("stringToKey(%.*s) = 0x%x\n", (int)str.size, str.data, key);

	return key;
}

#if 0
static void keyboard_map_modifier(uint32_t pattern, ng_modifier_key_t modifier_key) {
    ng_dictionary_t* user_prefs = ng_dict(state->default_prefs.data);
    ng_key_bindings_t* keys = &state->input.key_bindings;
    keys->SKIP_DIALOG = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("skipDialog"), NG_STRING("period")));
    keys->SKIP_DIALOG2 = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("skipDialog2"), NG_STRING("")));
    keys->SKIP_DIALOG3 = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("skipDialog3"), NG_STRING("")));
    keys->PAUSE_GAME = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("pauseGame"), NG_STRING("space")));
    keys->ESC = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("esc"), NG_STRING("esc")));
    keys->LEFT = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("left"), NG_STRING("left")));
    keys->RIGHT = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("right"), NG_STRING("right")));
    keys->UP = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("up"), NG_STRING("up")));
    keys->DOWN = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("down"), NG_STRING("down")));
    keys->FAST_QUIT = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("fastQuit"), NG_STRING("shift+command+control+q")));
    keys->QUIT = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("quit"), NG_STRING("control+q")));
    keys->EFFECTS_VOLUME_UP = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("effectsVolumeUp"), NG_STRING("shift+]")));
    keys->EFFECTS_VOLUME_DOWN = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("effectsVolumeDown"), NG_STRING("shift+[")));
    keys->MUSIC_VOLUME_UP = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("musicVolumeUp"), NG_STRING("]")));
    keys->MUSIC_VOLUME_DOWN = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("musicVolumeDown"), NG_STRING("[")));
    keys->AUDIO_MUTE = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("audioMute"), NG_STRING("control+m")));
    keys->TAKE_SCREENSHOT = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("takeScreenshot"), NG_STRING("")));
    keys->TAKE_SCREENSHOTUI = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("takeScreenshotUI"), NG_STRING("shift+control+s")));
    keys->SHOW_DEBUGGER = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugShowDebugger"), NG_STRING("control+tab")));
    keys->BREAK_DEBUGGER = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugBreakDebugger"), NG_STRING("backtick")));
    keys->STEP_FRAME = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugStepFrame"), NG_STRING("s")));
    keys->BREAK_TESTER = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugStepBreak"), NG_STRING("shift+backtick")));
    keys->DEBUG_SHOW_LOADS = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugShowLoads"), NG_STRING("control+shift+tab")));
    keys->DEBUG_SCREEN_SHOT = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugScreenShot"), NG_STRING("")));
    keys->DEBUG_NOUI = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugNoUI"), NG_STRING("")));
    keys->DEBUG_FULLSCREEN = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugFullscreen"), NG_STRING("")));
    keys->CONTROLLER_LCLICK = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("controllerLeftClick"), NG_STRING("buttona")));
    keys->CONTROLLER_RCLICK = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("controllerRightClick"), NG_STRING("buttonx")));
    keys->DEBUG_HIDE_LAYER_F = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugHideForegroundLayers"), NG_STRING("shift+control+1")));
    keys->DEBUG_HIDE_LAYER_B = str_to_key(ng_dict_str_or(user_prefs, NG_STRING("debugHideBackgroundLayers"), NG_STRING("shift+control+2")));
}
#endif

static void keyboard_init(void) {
	keyboard_map_key(SAPP_KEYCODE_ESCAPE, kNGKeyEscape);
	keyboard_map_key(SAPP_KEYCODE_F5, kNGKeyF5);
	keyboard_map_key(SAPP_KEYCODE_GRAVE_ACCENT, kNGKeyBackQuote);
	keyboard_map_key(SAPP_KEYCODE_MINUS, kNGKeyMinus);
	keyboard_map_key(SAPP_KEYCODE_EQUAL, kNGKeyEquals);
	keyboard_map_key(SAPP_KEYCODE_BACKSPACE, kNGKeyBackspace);
	keyboard_map_key(SAPP_KEYCODE_TAB, kNGKeyTab);
	keyboard_map_key(SAPP_KEYCODE_LEFT_BRACKET, kNGKeyLeftBracket);
	keyboard_map_key(SAPP_KEYCODE_RIGHT_BRACKET, kNGKeyRightBracket);
	keyboard_map_key(SAPP_KEYCODE_BACKSLASH, kNGKeyBackSlash);
	keyboard_map_key(SAPP_KEYCODE_SEMICOLON, kNGKeySemicolon);
	keyboard_map_key(SAPP_KEYCODE_APOSTROPHE, kNGKeySingleQuote);
	keyboard_map_key(SAPP_KEYCODE_ENTER, kNGKeyReturn);
	keyboard_map_key(SAPP_KEYCODE_LEFT_SHIFT, kNGKeyLeftShift);
	keyboard_map_key(SAPP_KEYCODE_COMMA, kNGKeyComma);
	keyboard_map_key(SAPP_KEYCODE_PERIOD, kNGKeyPeriod);
	keyboard_map_key(SAPP_KEYCODE_SLASH, kNGKeySlash);
	keyboard_map_key(SAPP_KEYCODE_RIGHT_SHIFT, kNGKeyRightShift);
	keyboard_map_key(SAPP_KEYCODE_LEFT_CONTROL, kNGKeyLeftControl);
	keyboard_map_key(SAPP_KEYCODE_LEFT_ALT, kNGKeyLeftAlt);
	keyboard_map_key(SAPP_KEYCODE_LEFT_SUPER, kNGKeyLeftCommand);
	keyboard_map_key(SAPP_KEYCODE_SPACE, kNGKeySpace);
	keyboard_map_key(SAPP_KEYCODE_RIGHT_SUPER, kNGKeyRightCommand);
	keyboard_map_key(SAPP_KEYCODE_RIGHT_ALT, kNGKeyRightAlt);
	keyboard_map_key(SAPP_KEYCODE_RIGHT_CONTROL, kNGKeyRightControl);
	keyboard_map_key(SAPP_KEYCODE_0, kNGKey0);
	keyboard_map_key(SAPP_KEYCODE_1, kNGKey1);
	keyboard_map_key(SAPP_KEYCODE_2, kNGKey2);
	keyboard_map_key(SAPP_KEYCODE_3, kNGKey3);
	keyboard_map_key(SAPP_KEYCODE_4, kNGKey4);
	keyboard_map_key(SAPP_KEYCODE_5, kNGKey5);
	keyboard_map_key(SAPP_KEYCODE_6, kNGKey6);
	keyboard_map_key(SAPP_KEYCODE_7, kNGKey7);
	keyboard_map_key(SAPP_KEYCODE_8, kNGKey8);
	keyboard_map_key(SAPP_KEYCODE_9, kNGKey9);
	keyboard_map_key(SAPP_KEYCODE_A, kNGKeyA);
	keyboard_map_key(SAPP_KEYCODE_B, kNGKeyB);
	keyboard_map_key(SAPP_KEYCODE_C, kNGKeyC);
	keyboard_map_key(SAPP_KEYCODE_D, kNGKeyD);
	keyboard_map_key(SAPP_KEYCODE_E, kNGKeyE);
	keyboard_map_key(SAPP_KEYCODE_F, kNGKeyF);
	keyboard_map_key(SAPP_KEYCODE_G, kNGKeyG);
	keyboard_map_key(SAPP_KEYCODE_H, kNGKeyH);
	keyboard_map_key(SAPP_KEYCODE_I, kNGKeyI);
	keyboard_map_key(SAPP_KEYCODE_J, kNGKeyJ);
	keyboard_map_key(SAPP_KEYCODE_K, kNGKeyK);
	keyboard_map_key(SAPP_KEYCODE_L, kNGKeyL);
	keyboard_map_key(SAPP_KEYCODE_M, kNGKeyM);
	keyboard_map_key(SAPP_KEYCODE_N, kNGKeyN);
	keyboard_map_key(SAPP_KEYCODE_O, kNGKeyO);
	keyboard_map_key(SAPP_KEYCODE_P, kNGKeyP);
	keyboard_map_key(SAPP_KEYCODE_Q, kNGKeyQ);
	keyboard_map_key(SAPP_KEYCODE_R, kNGKeyR);
	keyboard_map_key(SAPP_KEYCODE_S, kNGKeyS);
	keyboard_map_key(SAPP_KEYCODE_T, kNGKeyT);
	keyboard_map_key(SAPP_KEYCODE_U, kNGKeyU);
	keyboard_map_key(SAPP_KEYCODE_V, kNGKeyV);
	keyboard_map_key(SAPP_KEYCODE_W, kNGKeyW);
	keyboard_map_key(SAPP_KEYCODE_X, kNGKeyX);
	keyboard_map_key(SAPP_KEYCODE_Y, kNGKeyY);
	keyboard_map_key(SAPP_KEYCODE_Z, kNGKeyZ);
	keyboard_map_key(SAPP_KEYCODE_UP, kNGKeyUpArrow);
	keyboard_map_key(SAPP_KEYCODE_DOWN, kNGKeyDownArrow);
	keyboard_map_key(SAPP_KEYCODE_LEFT, kNGKeyLeftArrow);
	keyboard_map_key(SAPP_KEYCODE_RIGHT, kNGKeyRightArrow);
	keyboard_map_key(SAPP_KEYCODE_DELETE, kNGKeyDelete);
	keyboard_map_key(SAPP_KEYCODE_HOME, kNGKeyHome);
	keyboard_map_key(SAPP_KEYCODE_END, kNGKeyEnd);
	keyboard_map_key(SAPP_KEYCODE_PAGE_UP, kNGKeyPageUp);
	keyboard_map_key(SAPP_KEYCODE_PAGE_DOWN, kNGKeyPageDown);
	keyboard_map_key(SAPP_KEYCODE_KP_1, kNGKeyKeyPad1);
	keyboard_map_key(SAPP_KEYCODE_KP_2, kNGKeyKeyPad2);
	keyboard_map_key(SAPP_KEYCODE_KP_3, kNGKeyKeyPad3);
	keyboard_map_key(SAPP_KEYCODE_KP_4, kNGKeyKeyPad4);
	keyboard_map_key(SAPP_KEYCODE_KP_5, kNGKeyKeyPad5);
	keyboard_map_key(SAPP_KEYCODE_KP_6, kNGKeyKeyPad6);
	keyboard_map_key(SAPP_KEYCODE_KP_7, kNGKeyKeyPad7);
	keyboard_map_key(SAPP_KEYCODE_KP_8, kNGKeyKeyPad8);
	keyboard_map_key(SAPP_KEYCODE_KP_9, kNGKeyKeyPad9);
	state->input.modifier_keys[0].pattern = SAPP_MODIFIER_SHIFT;
	state->input.modifier_keys[0].modifier_key = kNGKeyModifierShift;
	state->input.modifier_keys[1].pattern = SAPP_MODIFIER_CTRL;
	state->input.modifier_keys[1].modifier_key = kNGKeyModifierControl;
	state->input.modifier_keys[2].pattern = SAPP_MODIFIER_ALT;
	state->input.modifier_keys[2].modifier_key = kNGKeyModifierAlt;
	state->input.modifier_keys[3].pattern = SAPP_MODIFIER_SUPER;
	state->input.modifier_keys[3].modifier_key = kNGKeyModifierCommand;
}

static uint32_t keyboard_translate_key(uint32_t key) {
	if (key >= NG_ARRAY_SIZE(state->input.keys))
		return 0;

	return state->input.keys[key];
}

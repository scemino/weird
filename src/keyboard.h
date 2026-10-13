static void keyboard_map_key(uint32_t key, uint32_t game_key) {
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

static int32_t str_to_key(ng_string_t str) {
   static struct {
      const char* str;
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
      {"up", 1, kNGKeyUpArrow}
   };

   if(str_cequals(str, "command+p")) {
     int tmp=42;
   }

   int key = 0;
   for (uint32_t i = 0; i < NG_ARRAY_SIZE(_str_to_key); i++) {
      if(_str_to_key[i].method == 0) {
        if(str_contains_cstr(str, _str_to_key[i].str)) {
          key |= _str_to_key[i].key;
        }
      } else if(str_cends_with(str, _str_to_key[i].str)) {
          key |= _str_to_key[i].key;
      }
   }

   key |= (int)tolower(str.data[str.size - 1]);
   printf("stringToKey(%.*s) = 0x%x\n", (int)str.size, str.data, key);

   return key;
}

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
    if (key > 0xff)
        return 0;
    
    return state->input.keys[key];
}

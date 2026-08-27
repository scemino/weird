#define INPUT_ON              0x0000000f // Keyboard, Mouse, Cursor is all ON
#define INPUT_OFF             0x00000002 // Mouse, Cursor is OFF, but Keyboard is ON
#define INPUT_ALL_OFF         0x00000000 // Keyboard, Mouse, Cursor is OFF
#define INPUT_YACK_CHOICES    0x0000000e // Keyboard, Cursor is ON. Mouse is OFF
#define INPUT_CURSOR          0x00000008 // Cursor is ON
#define INPUT_MOUSE           0x00000001
#define INPUT_MOVEMENT        0x00000010
#define INPUT_KEYS            0x00000002 // Keyboard is read
#define INPUT_BUTTONS         0x00000004 // Buttons (`createButton()`) are active
#define INPUT_PUSH            0x00004000 // Current input state is push before new state is set
#define INPUT_POP             0x00008000 // Input stack state is popped
#define INPUT_OPTIONS         0x0000000e

static int32_t cmdInCutscene(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, ng_integer(state->game.cutscene_id != 0));
  return 1;
}

static int32_t cmdInYack(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdInYack
  vm_push(thread, ng_integer(0));
  fprintf(stderr, "TODO: inYack\n");
  return 1;
}

static int32_t cmdGetLanguage(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, ng_string(thread->vm->arena, state->game.language.data, state->game.language.size));
  return 1;
}

static int32_t cmdSetLanguage(dink_thread_t *thread, uint32_t num_params) {
   if(num_params == 1) {
      ng_string_t lang = ng_str(vm_get(thread, 0));
      state->game.language = lang;
   } else {
      NG_ASSERT(0 && "Invalid number of parameters for setLanguage");
   }
   return 0;
}

static int32_t cmdSetLanguageVO(dink_thread_t *thread, uint32_t num_params) {
  if(num_params == 1) {
      ng_string_t lang = ng_str(vm_get(thread, 0));
      state->game.language_vo = lang;
   } else {
      NG_ASSERT(0 && "Invalid number of parameters for setLanguageVO");
   }
   return 0;
}

static int32_t cmdGetLanguageVO(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, ng_string(thread->vm->arena, state->game.language_vo.data, state->game.language_vo.size));
  return 1;
}

static int32_t cmdInputState(dink_thread_t *thread, uint32_t num_params) {
   if(num_params == 1) {
      int input_state = ng_int(vm_get(thread, 0));
      uint32_t old_state = state->game.input_state;
      
      if(input_state & INPUT_POP) {
         NG_ASSERT(state->game.input_states.count > 0);
         state->game.input_state = state->game.input_states.data[--state->game.input_states.count];

         printf("Pop Input: %u [%d]\n", state->game.input_state, state->game.input_states.count);

        if (old_state == INPUT_OFF && state->game.input_state != old_state) {
            state->scene.input_on_delay = state->settings.INPUT_ON_DELAY;
            return 0;
        }

        vm_call_root_func(NG_STRING("_receiveInputStateChange"), ng_integer(state->game.input_state), 0);
        return 0;
      }

      uint32_t new_state = input_state & 0x3FF;

      if(input_state & INPUT_PUSH) {
         NG_ASSERT(state->game.input_states.count < MAX_INPUT_STATES);
         state->game.input_states.data[state->game.input_states.count++] = old_state;
         state->game.input_state = new_state;
         if (old_state != INPUT_OFF || new_state == old_state) {
            vm_call_root_func(NG_STRING("_receiveInputStateChange"), ng_integer(state->game.input_state), 0);
         } else {
            state->scene.input_on_delay = state->settings.INPUT_ON_DELAY;
         }
         printf("Push Input: %u [%d]\n", state->game.input_state, state->game.input_states.count);
      } else {
         state->game.input_state = new_state;
         state->game.input_states.count = 0;

         if (old_state != INPUT_OFF || new_state == old_state) {
            vm_call_root_func(NG_STRING("_receiveInputStateChange"), ng_integer(new_state), 0);
         } else {
            state->scene.input_on_delay = state->settings.INPUT_ON_DELAY;
         }
         printf("Set Input: %u [%d]\n", state->game.input_state, state->game.input_states.count);
      }
      return 0;
   } else if(num_params == 0) {
      vm_push(thread, ng_integer(state->game.input_state));
      return 1;
   } else {
      NG_ASSERT(0 && "Invalid number of parameters for cmdInputState");
   }
}

static int32_t cmdStringToKey(dink_thread_t *thread, uint32_t num_params) {
   static struct {
      const char* str;
      int method; // 0=start, 1=end
      int key;
   } _str_to_key[] = {
      {"control+", 0, 0x20000},
      {"shift+", 0, 0x10000},
      {"option+", 0, 0x40000},
      {"alt+", 0, 0x40000},
      {"command+", 0, 0x40000},
      {"esc", 1, 0x1b},
      {"period", 1, 0x2e},
      {"comma", 1, 0x2c},
      {"tab", 1, 0x09},
      {"space", 1, 0x20},
      {"return", 1, 0x0a},
      {"backtick", 1, 0x60},
      {"backslash", 1, 0x5c},
      {"num0", 1, 0x30},
      {"num1", 1, 0x31},
      {"num2", 1, 0x32},
      {"num3", 1, 0x33},
      {"num4", 1, 0x34},
      {"num5", 1, 0x35},
      {"num6", 1, 0x36},
      {"num7", 1, 0x37},
      {"num8", 1, 0x38},
      {"num9", 1, 0x39},
      {"keypad1", 1, 0x82},
      {"keypad2", 1, 0x83},
      {"keypad3", 1, 0x84},
      {"keypad4", 1, 0x85},
      {"keypad5", 1, 0x86},
      {"keypad6", 1, 0x87},
      {"keypad7", 1, 0x88},
      {"keypad8", 1, 0x89},
      {"keypad9", 1, 0x8a},
      {"home", 1, 0x8b},
      {"pageup", 1, 0x8c},
      {"pagedown", 1, 0x8f},
      {"delete", 1, 0x8d},
      {"backspace", 1, 8},
      {"end", 1, 0x8e},
      {"minus", 1, 0x2d},
      {"plus", 1, 0xa6},
      {"equals", 1, 0x3d},
      {"equal", 1, 0x3d},
      {"mouseleft", 1, 0x400d},
      {"mousemiddle", 1, 0x400e},
      {"mouseright", 1, 0x400f},
      {"buttona", 1, 0x4002},
      {"buttonb", 1, 0x4003},
      {"buttonx", 1, 0x4001},
      {"buttony", 1, 0x4004},
      {"buttonup", 1, 0x4010},
      {"buttondown", 1, 0x4012},
      {"buttonleft", 1, 0x4013},
      {"buttonright", 1, 0x4011},
      {"bumperleft", 1, 0x4005},
      {"bumperright", 1, 0x4006},
      {"buttonstart", 1, 0x4009},
      {"buttonback", 1, 0x400a},
      {"stickleft", 1, 0x400b},
      {"stickright", 1, 0x400c},
      {"triggerright", 1, 0x4007},
      {"triggerleft", 1, 0x4008},
      {"dpadup", 1, 0x4010},
      {"dpaddown", 1, 0x4012},
      {"dpadleft", 1, 0x4013},
      {"dpadright", 1, 0x4011},
      {"right", 1, 0x90},
      {"left", 1, 0x91},
      {"down", 1, 0x92},
      {"up", 1, 0x93},
   };

   ng_string_t s = ng_str(vm_get(thread, 0));
   int key = 0;

   for (size_t i = 0; i < NG_ARRAY_SIZE(_str_to_key); i++) {
      if(str_contains_cstr(s, _str_to_key[i].str)) {
         key |= _str_to_key[i].key;
         if(_str_to_key[i].method == 1) {
            // printf("stringToKey(%.*s) = %d\n", (int)s.size, s.data, key);
            vm_push(thread, ng_integer(key));
            return 1;
         }
      }
   }

   key |= (int)tolower(s.data[s.size - 1]);

   // printf("stringToKey(%.*s) = %d\n", (int)s.size, s.data, key);
   vm_push(thread, ng_integer(key));
   return 1;
}

static int32_t cmdStartYack(dink_thread_t *thread, uint32_t num_params) {
   ng_string_t dialog = {0};
   entity_t* e1 = 0;
   entity_t* e2 = 0;
   if(num_params == 1) {
      dialog = ng_str(vm_get(thread, 0));
   } else if(num_params == 3) {
      e1 = vm_get_entity(thread, 0);
      e2 = vm_get_entity(thread, 1);
      dialog = ng_str(vm_get(thread, 2));
   } else {
      NG_ASSERT(0 && "Invalid number of parameters for startYack");
   }
   dlg_start(dialog, e1, e2);
   return 0;
}

static int32_t cmdDefineAchievement(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdDefineAchievement
  fprintf(stderr, "TODO: defineAchievement\n");
  return 0;
}

static int32_t cmdCreateFont(dink_thread_t *thread, uint32_t num_params) {
   ng_string_t name = ng_str(vm_get(thread, 0));
   float size = to_float(vm_get(thread, 1));
   // TODO: float outline = num_params >= 3 ?to_float(vm_get(thread, 2)): 0.f;
   ng_font* font = font_create(thread->vm->arena, name, size);
   printf("Created font: %.*s %p, size=%f\n", (int)name.size, name.data, font, size);
   vm_push(thread, ng_pointer(font));
  return 1;
}

static int32_t cmdFontProps(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdFontProps
  //ng_font* font = ng_ptr(vm_get(thread, 0));
  fprintf(stderr, "TODO: cmdFontProps\n");
  return 0;
}

static int32_t cmdFontAddImage(dink_thread_t *thread, uint32_t num_params) {
  ng_font* font = ng_ptr(vm_get(thread, 0));
  ng_string_t codepoint = ng_str(vm_get(thread, 1));
  ng_string_t img_name = ng_str(vm_get(thread, 2));
  ng_point_t offset = ng_pt(vm_get(thread, 3));
  int advance = to_int(vm_get(thread, 4));
  font_add_image(thread->vm->arena, font, codepoint, img_name, offset, advance);
  return 0;
}

static int32_t cmdRefreshUI(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdRefreshUI
  fprintf(stderr, "TODO: refreshUI\n");
  return 0;
}

static int32_t cmdTranslate(dink_thread_t *thread, uint32_t num_params) {
   ng_value_t value = vm_get(thread, 0);
   ng_string_t translated_text;
   if(value.type == NGNull) {
      vm_push_null(thread);
      return 1;
   } else if(value.type == NGInteger || value.type == NGFloat) {
      int text_id = to_int(value);
      translated_text = translate_id(thread->vm->arena, text_id);
   } else if(value.type == NGString) {
      ng_string_t text = ng_str(value);
      translated_text = translate_text(thread->vm->arena, text);
   } else {
      NG_ASSERT(0 && "Invalid type for translate");
   }
   vm_push(thread, ng_string(thread->vm->arena, translated_text.data, translated_text.size));
   return 1;
}

static int32_t cmdFreezeGame(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdFreezeGame
  fprintf(stderr, "TODO: freezeGame\n");
  return 0;
}

static int32_t cmdGameFullscreen(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGameFullscreen
  fprintf(stderr, "TODO: gameFullscreen\n");
  return 0;
}

static int32_t cmdOverlayColor(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdOverlayColor
  fprintf(stderr, "TODO: overlayColor\n");
  return 0;
}

static int32_t cmdWalkboxSettings(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdWalkboxSettings
  fprintf(stderr, "TODO: walkboxSettings\n");
  return 0;
}

static int32_t cmdRoomFadein(dink_thread_t *thread, uint32_t num_params) {
  float duration = to_float(vm_get(thread, 0));
  color_t transparent = { 0.0f, 0.0f, 0.0f, 0.0f };
  scene_fade_color_to(transparent, duration);
  return 0;
}

static int32_t cmdRoomFadeout(dink_thread_t *thread, uint32_t num_params) {
  float duration = to_float(vm_get(thread, 0));
  color_t black = { 0.0f, 0.0f, 0.0f, 1.0f };
  scene_fade_color_to(black, duration);
  return 0;
}

static int32_t cmdCutscene(dink_thread_t *thread, uint32_t num_params) {
  NG_ASSERT(state->game.cutscene_id == 0 && "cutscene called while another cutscene is running");

  dink_func_closure_t* main = ng_func(vm_get(thread, 0));
  ng_value_t override = num_params == 2 ? vm_get(thread, 1): ng_null();
  vm_call_root_func(NG_STRING("_startCutscene"), 0);
  
  state->game.cutscene_override_code = override;
  state->game.doing_override = 0;
  state->game.cutscene_id = vm_start_thread(main);
  
  return 0;
}

static int32_t cmdIsSavegame(dink_thread_t *thread, uint32_t num_params) {
   int32_t slot = to_int(vm_get(thread, 0));
   bool exists = savegame_does_load_game_exist(NG_STRING("Savegame"), slot);
   vm_push(thread, ng_integer(exists));
   return 1;
}

static int32_t cmdQuickMessage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdQuickMessage
  if(num_params == 2) {
   //ng_string_t s = ng_str(vm_get(thread, 0));
   fprintf(stderr, "TODO: quickMessage\n");
  }
  return 0;
}

static int32_t cmdIsKeyDown(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdIsKeyDown
  fprintf(stderr, "TODO: isKeyDown\n");
  return 0;
}

static int32_t cmdCutsceneDoOverride(dink_thread_t *thread, uint32_t num_params) {
  scene_skip_cutscene();
  vm_push(thread, ng_integer(1));
  return 1;
}

static int32_t cmdSaveGame(dink_thread_t *thread, uint32_t num_params) {
    int32_t slot = to_int(vm_get(thread, 0));
    fprintf(stderr, "TODO: saveGame slot=%d\n", slot);
    vm_push_null(thread);
    return 1;
}

static int32_t cmdLoadGame(dink_thread_t *thread, uint32_t num_params) {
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

static int32_t cmdRoomForID(dink_thread_t *thread, uint32_t num_params) {
  int32_t id = to_int(vm_get(thread, 0));
  ng_room* room = ng_room_by_id(id);
  if(room) {
    vm_push(thread, room->table);
  } else {
    vm_push_null(thread);
  }
  return 1;
}

static int32_t cmdJoystickPosition(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdJoyStickPosition
  fprintf(stderr, "TODO: joystickPosition\n");
  vm_push(thread, ng_point(0, 0));
  return 1;
}

static void gamelib_init(void) {
    vm_add_native_func("inCutscene", 0, 0, cmdInCutscene);
    vm_add_native_func("inYack", 0, 0, cmdInYack);
    vm_add_native_func("setLanguage", 1, 1, cmdSetLanguage);
    vm_add_native_func("setLanguageVO", 1, 1, cmdSetLanguageVO);
    vm_add_native_func("getLanguage", 0, 0, cmdGetLanguage);
    vm_add_native_func("getLanguageVO", 0, 0, cmdGetLanguageVO);
    vm_add_native_func("inputState", 0, 1, cmdInputState);
    vm_add_native_func("stringToKey", 1, 1, cmdStringToKey);
    vm_add_native_func("startYack", 1, 3, cmdStartYack);
    vm_add_native_func("defineAchievement", 2, 2, cmdDefineAchievement);
    vm_add_native_func("createFont", 1, 3, cmdCreateFont);
    vm_add_native_func("fontProps", 2, 2, cmdFontProps);
    vm_add_native_func("fontAddImage", 5, 5, cmdFontAddImage);
    vm_add_native_func("refreshUI", 0, 1, cmdRefreshUI);
    vm_add_native_func("translate", 1, 1, cmdTranslate);
    vm_add_native_func("freezeGame", 0, 1, cmdFreezeGame);
    vm_add_native_func("gameFullscreen", 0, 1, cmdGameFullscreen);
    vm_add_native_func("overlayColor", 1, 1, cmdOverlayColor);
    vm_add_native_func("walkboxSettings", 1, 1, cmdWalkboxSettings);
    vm_add_native_func("roomFadein", 1, 1, cmdRoomFadein);
    vm_add_native_func("roomFadeout", 1, 1, cmdRoomFadeout);
    vm_add_native_func("cutscene", 1, 2, cmdCutscene);
    vm_add_native_func("isSavegame", 1, 1, cmdIsSavegame);
    vm_add_native_func("saveGame", 1, 1, cmdSaveGame);
    vm_add_native_func("loadGame", 1, 1, cmdLoadGame);
    vm_add_native_func("quickMessage", 1, 2, cmdQuickMessage);
    vm_add_native_func("iskeydown", 1, 1, cmdIsKeyDown);
    vm_add_native_func("cutsceneDoOverride", 0, 0, cmdCutsceneDoOverride);
    vm_add_native_func("roomForID", 1, 1, cmdRoomForID);
    vm_add_native_func("joystickPosition", 1, 1, cmdJoystickPosition);
}

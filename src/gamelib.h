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

#define MAX_INPUT_STATES   16

static struct {
   float game_time;
   float frame_time;
   float game_speed;
   int cutscene_id;
   uint8_t input_state;
   struct {
      uint8_t data[MAX_INPUT_STATES];
      uint32_t count;
   } input_states;
} game_state = {0, 0, 1.0f, 0, INPUT_ON};

static int32_t cmdInCutscene(dink_thread_t *thread, uint32_t num_params) {
  vm_push(thread, ng_integer(game_state.cutscene_id != 0));
  return 1;
}

static int32_t cmdInYack(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdInYack
  vm_push(thread, ng_integer(0));
  return 1;
}

static int32_t cmdGetLanguage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGetLanguage
  vm_push(thread, NG_STR(thread->vm->arena, "en"));
  return 1;
}

static int32_t cmdSetLanguage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSetLanguage
  return 0;
}

static int32_t cmdSetLanguageVO(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSetLanguageVO
  return 0;
}

static int32_t cmdGetLanguageVO(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGetLanguageVO
  vm_push(thread, NG_STR(thread->vm->arena, "en"));
  return 1;
}

static int32_t cmdInputState(dink_thread_t *thread, uint32_t num_params) {
   // TODO: cmdInputState
   if(num_params == 1) {
      int input_state = ng_int(vm_get(thread, 0)) != 0;
      // TODO
      // if((input_state & INPUT_PUSH)) {
      //    NG_ASSERT(game_state.input_states.count < MAX_INPUT_STATES);
      //    game_state.input_states.data[game_state.input_states.count++] = game_state.input_state;
      //    game_state.input_state = input_state & 0xFF;
      // } else if((input_state & INPUT_POP)) {
      //    NG_ASSERT(game_state.input_states.count > 0);
      //    game_state.input_state = game_state.input_states.data[--game_state.input_states.count];
      // } else {
      //    game_state.input_state = input_state & 0xFF;
      // }
      return 0;
   } else if(num_params == 0) {
      vm_push(thread, ng_integer(game_state.input_state));
      return 1;
   } else {
      NG_ASSERT(0 && "Invalid number of parameters for cmdInputState");
   }
}

static int32_t cmdStringToKey(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t s = ng_str(vm_get(thread, 0));
  int key = 0;
  if(strstr("control+", s.data)) {
     key |= 0x20000;
  }
  if(strstr("shift+", s.data)) {
     key |=  0x10000;
  }
  if(strstr("option+", s.data)) {
     key |= 0x40000;
  }
  if(strstr("alt+", s.data)) {
     key |= 0x40000;
  }
  if(strstr("command+", s.data)) {
     key |= 0x40000;
  }
  if(strstr("esc", s.data)) {
     key |= 0x1b;
  }
  if(strstr("period", s.data)) {
     key |= 0x2e;
  }
  if(strstr("comma", s.data)) {
     key |= 0x2c;
  }
  if(strstr("tab", s.data)) {
     key |= 0x09;
  }
  if(strstr("space", s.data)) {
     key |= 0x20;
  }
  if(strstr("return", s.data)) {
     key |= 0x0a;
  }
  if(strstr("backtick", s.data)) {
     key |= 0x60;
  }
  if(strstr("mouseleft", s.data)) {
     key |= 0x400d;
  }
  if(strstr("mousemiddle", s.data)) {
     key |= 0x400e;
  }
  if(strstr("mouseright", s.data)) {
     key |= 0x400f;
  }
  ng_log("stringToKey(%.*s) = %d\n", (int)s.size, s.data, key);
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
      entity_t* e1 = vm_get_entity(thread, 0);
      entity_t* e2 = vm_get_entity(thread, 1);
      dialog = ng_str(vm_get(thread, 2));
   } else {
      NG_ASSERT(0 && "Invalid number of parameters for startYack");
   }
  // TODO: cmdStartYack
  str_find_result_t result = str_find(dialog, ':');
  NG_ASSERT(result.found && "Invalid dialog format");
  char buf[64];
  strncpy(buf, dialog.data, result.index);
  buf[result.index] = '\0';
  strcat(buf, ".yack");
  ng_pack_data data = ng_packs_read_yack(buf);
  yack_t* yack = ARENA_ALLOC(thread->vm->arena, yack_t);
  yack_parse(data, yack);
//   yack_visitor_t visitor;
//   yack_visit(yack, &visitor, 0);

  return 0;
}

static int32_t cmdDefineAchievement(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdDefineAchievement
  return 0;
}

static int32_t cmdCreateFont(dink_thread_t *thread, uint32_t num_params) {
   ng_string_t name = ng_str(vm_get(thread, 0));
   float size = to_float(vm_get(thread, 1));
   float outline = num_params >= 3 ?to_float(vm_get(thread, 2)): 0.f;
   ng_font* font = font_create(thread->vm->arena, to_cstr(name), size);
   printf("Created font: %.*s %p, size=%f\n", (int)name.size, name.data, font, size);
   vm_push(thread, ng_pointer(font));
  return 1;
}

static int32_t cmdFontProps(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdFontProps
  ng_font* font = ng_ptr(vm_get(thread, 0));
  ng_log("TODO: cmdFontProps");
  dump(vm_get(thread, 1), 0);
  ng_log("\n");
  return 0;
}

static int32_t cmdFontAddImage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdFontAddImage
  return 0;
}

static int32_t cmdRefreshUI(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdRefreshUI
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
  return 0;
}

static int32_t cmdGameFullscreen(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdGameFullscreen
  return 0;
}

static int32_t cmdOverlayColor(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdOverlayColor
  return 0;
}

static int32_t cmdWalkboxSettings(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdWalkboxSettings
  return 0;
}

static int32_t cmdRoomFadein(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdRoomFadein
  return 0;
}

static int32_t cmdRoomFadeout(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdRoomFadeout
  return 0;
}

static int32_t cmdCameraShake(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdCameraShake
  return 0;
}

static int32_t cmdCutscene(dink_thread_t *thread, uint32_t num_params) {
  dink_func_closure_t* main = ng_func(vm_get(thread, 0));
  dink_func_closure_t* override = num_params == 2 ? ng_func(vm_get(thread, 1)): 0;
  vm_run_with_args2("_startCutscene", state_vm.vm->root_table, 0);
  
  dink_thread_t *new_thread = vm_new_thread();
  new_thread->vm = thread->vm;
  new_thread->global = 1;
  new_thread->pauseable = 0;
  game_state.cutscene_id = new_thread->id;
  vm_run_function(thread->vm->arena, new_thread, main);
  new_thread->state = RUNNING;
  if(override) {
   vm_run_function(thread->vm->arena, new_thread, override);
  }
  vm_run_with_args2("_overrideCutscene", state_vm.vm->root_table, ng_integer(override ? 1 : 0), 0);
  game_state.cutscene_id = 0;
  vm_run_with_args2("_endCutscene", state_vm.vm->root_table, 0);
  return 0;
}

static int32_t cmdIsSavegame(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdIsSavegame
  return 0;
}

static int32_t cmdQuickMessage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdQuickMessage
  if(num_params == 2) {
   ng_string_t s = ng_str(vm_get(thread, 0));
  }
  return 0;
}

static int32_t cmdIsKeyDown(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdIsKeyDown
  return 0;
}

void gamelib_init(void) {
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
    vm_add_native_func("cameraShake", 1, 2, cmdCameraShake);
    vm_add_native_func("cutscene", 1, 2, cmdCutscene);
    vm_add_native_func("isSavegame", 1, 1, cmdIsSavegame);
    vm_add_native_func("quickMessage", 1, 2, cmdQuickMessage);
    vm_add_native_func("iskeydown", 1, 1, cmdIsKeyDown);
}
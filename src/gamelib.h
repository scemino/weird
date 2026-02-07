static struct {
   float game_time;
   float game_speed;
} game_state = {0, 1.0f};
static uint8_t inputState = 1;

static int32_t cmdInCutscene(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdInCutscene
  vm_push(thread, ng_integer(thread->vm->arena, 0));
  return 1;
}

static int32_t cmdInYack(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdInYack
  vm_push(thread, ng_integer(thread->vm->arena, 0));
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
  if(num_params) {
    inputState = ng_int(vm_get(thread, 0)) != 0;
  }
  vm_push(thread, ng_integer(thread->vm->arena, inputState));
  return 1;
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
  vm_push(thread, ng_integer(thread->vm->arena, key));
  return 1;
}

static int32_t cmdStartYack(dink_thread_t *thread, uint32_t num_params) {
   ng_string_t dialog = {0};
   entity_t* e1 = 0;
   entity_t* e2 = 0;
   if(num_params==1) {
      dialog = ng_str(vm_get(thread, 0));
   } else if(num_params==3) {
      entity_t* e1 = vm_get_entity(thread, 0);
      entity_t* e2 = vm_get_entity(thread, 1);
      dialog = ng_str(vm_get(thread, 2));
   } else {
      NG_ASSERT(0 && "Invalid number of parameters for startYack");
   }
  // TODO: cmdStartYack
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
   vm_push(thread, ng_pointer(thread->vm->arena, font));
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
   ng_value_t* value = vm_get(thread, 0);
   ng_string_t translated_text;
   if(value->type == NGNull) {
      vm_push_null(thread);
      return 1;
   } else if(value->type == NGInteger || value->type == NGFloat) {
      int text_id = to_int(value);
      translated_text = translate_id(thread->vm->arena, text_id);
   } else if(value->type == NGString) {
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
}
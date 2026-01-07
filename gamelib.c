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

static int32_t cmdInputState(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdInputState
  if(num_params) {
    return 0;
  }
  vm_push_null(thread);
  return 1;
}

static int32_t cmdStringToKey(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdStringToKey
  vm_push_null(thread);
  return 1;
}

static int32_t cmdStartYack(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdStartYack
  return 0;
}

static int32_t cmdDefineAchievement(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdDefineAchievement
  return 0;
}

static int32_t cmdCreateFont(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdCreateFont
  vm_push_null(thread);
  return 1;
}

static int32_t cmdFontProps(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdFontProps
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

void gamelib_init() {
    vm_add_native_func("inCutscene", 0, 0, cmdInCutscene);
    vm_add_native_func("inYack", 0, 0, cmdInYack);
    vm_add_native_func("getLanguage", 0, 0, cmdGetLanguage);
    vm_add_native_func("inputState", 0, 1, cmdInputState);
    vm_add_native_func("stringToKey", 1, 1, cmdStringToKey);
    vm_add_native_func("startYack", 1, 3, cmdStartYack);
    vm_add_native_func("defineAchievement", 2, 2, cmdDefineAchievement);
    vm_add_native_func("createFont", 1, 3, cmdCreateFont);
    vm_add_native_func("fontProps", 2, 2, cmdFontProps);
    vm_add_native_func("fontAddImage", 5, 5, cmdFontAddImage);
    vm_add_native_func("format", 2, 2, cmdFontProps);
    vm_add_native_func("refreshUI", 0, 1, cmdRefreshUI);
}
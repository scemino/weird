static int32_t cmdDefineSound(dink_thread_t *thread, uint32_t num_params) {
// TODO: cmdDefineSound
  vm_push_null(thread);
  return 1;
}

static int32_t cmdPlaySound(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdPlaySound
  vm_push(thread, ng_integer(state_vm.vm->arena, 0));
  return 1;
}

static int32_t cmdSoundParam(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSoundParam  
  vm_push_null(thread);
  return 1;
}

static int32_t cmdSoundListenerAt(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSoundListenerAt
  return 0;
}

static int32_t cmdStopSound(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdStopSound
  vm_push_null(thread);
  return 1;
}

static int32_t cmdStopLocalSounds(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdStopLocalSounds
  return 0;
}


static int32_t cmdFlushSounds(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdFlushSounds
  return 0;
}

static int32_t cmdPauseAllSounds(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdPauseAllSounds
  return 0;
}

static int32_t cmdFlushLoadingSounds(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdFlushLoadingSounds
  return 0;
}

static int32_t cmdSoundVolume(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSoundVolume
  return 0;
}

static int32_t cmdSoundMute(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSoundMute
  return 0;
}

static int32_t cmdPlaySoundAt(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdPlaySoundAt
  return 0;
}

static int32_t cmdPlayTalkieAt(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdPlayTalkieAt
  return 0;
}

void soundlib_init(void) {
    vm_add_native_func("defineSound", 1, 1, cmdDefineSound);
    vm_add_native_func("playSound", 1, 3, cmdPlaySound);
    vm_add_native_func("soundParam", 3, 4, cmdSoundParam);
    vm_add_native_func("soundListenerAt", 1, 2, cmdSoundListenerAt);
    vm_add_native_func("stopSound", 1, 1, cmdStopSound);
    vm_add_native_func("stopLocalSounds", 0, 0, cmdStopLocalSounds);
    vm_add_native_func("flushSounds", 0, 0, cmdFlushSounds);
    vm_add_native_func("pauseAllSounds", 1, 2, cmdPauseAllSounds);
    vm_add_native_func("flushLoadingSounds", 0, 0, cmdFlushLoadingSounds);
    vm_add_native_func("soundVolume", 1, 2, cmdSoundVolume);
    vm_add_native_func("soundMute", 0, 1, cmdSoundMute);
    vm_add_native_func("playSoundAt", 2, 4, cmdPlaySoundAt);
    vm_add_native_func("playTalkieAt", 2, 4, cmdPlayTalkieAt);
}

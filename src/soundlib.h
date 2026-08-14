static int32_t cmdDefineSound(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t name = ng_str(vm_get(thread, 0));
  int id = state->audio.id.next_id++;
  ng_hmput(state->audio.event_id_map, id, name);
  vm_push(thread, ng_integer(id));
  return 1;
}

static int32_t cmdPlaySound(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t text;
  uint8_t is_global = 0;
  if(num_params == 2 || num_params == 3) {
    if(vm_get_type(thread, num_params - 1) == NGString) {
      text = ng_str(vm_get(thread, num_params - 1));
    } else {
      is_global = to_int(vm_get(thread, num_params - 1));
    }
  }

  uint32_t sound_handle;
  if(vm_get_type(thread, 0) == NGString) {
    ng_string_t sound_name = ng_str(vm_get(thread, 0));
    sound_handle =  audio_play_event_by_name(to_cstr(sound_name));
  } else {
    uint32_t event_id = to_int(vm_get(thread, 0));
    sound_handle = audio_play_event_by_id(event_id, is_global);
    // TODO: show_sound_text(text, NULL);
  }
  vm_push(thread, ng_integer(sound_handle));
  return 1;
}

static int32_t cmdPlaySoundAt(dink_thread_t *thread, uint32_t num_params) {
  uint8_t is_global = 0;
  ng_string_t sound_text;

  if (num_params >= 3) {
    if (vm_get_type(thread, num_params - 1) == NGString) {
        sound_text = ng_str(vm_get(thread, num_params - 1));
    } else {
        is_global = to_int(vm_get(thread, num_params - 1));
    }
  }

  if (num_params == 4) {
    if (vm_get_type(thread, num_params - 1) == NGString) {
        sound_text = ng_str(vm_get(thread, num_params - 1));
    } else {
        is_global = to_int(vm_get(thread, num_params - 1));
    }
  }

  ng_point_t point = {0.0f, 0.0f};
  uint32_t event_id = to_int(vm_get(thread, 0));
  entity_t* entity_obj = NULL;
  uint32_t handle_id = 0;

  if (event_id != 0) {
    if (vm_get_type(thread, 1) == NGPoint) {
        point = ng_pt(vm_get(thread, 1));
        handle_id = audio_play_event_at(event_id, point.x, point.y, 0, is_global);
    } else {
        entity_t* e = vm_get_entity(thread, 1);

        if (!e) {
            handle_id = audio_play_event_by_id(event_id, is_global);
        } else {
          ng_quad_t hotspot;
          obj_hotspot(e, &hotspot);
          point.x = (hotspot.p1.x + hotspot.p2.x + hotspot.p3.x + hotspot.p4.x) * 0.25f;
          point.y = (hotspot.p1.y + hotspot.p2.y + hotspot.p3.y + hotspot.p4.y) * 0.25f;

          handle_id = audio_play_event_at(event_id, point.x, point.y, 0, is_global);
          entity_obj = e;
        }
    }

    // TODO: show_sound_text(sound_text, entity_obj);

    if (handle_id == 0) {
      ng_string_t event_name =  audio_find_event_name(event_id);
        fprintf(stderr, "Sound %.*s can't be found.\n", (int)event_name.size, event_name.data);
    }
  }

  vm_push(thread, ng_integer(handle_id));
  return 1;
}

static int32_t cmdSoundParam(dink_thread_t *thread, uint32_t num_params) {
    uint8_t silent = 0;
    if (num_params == 4) {
        silent = (to_int(vm_get(thread, 3)) >> 1) & 1;
    }

    int32_t sound_uid = to_int(vm_get(thread, 0));
    ng_string_t param_name = ng_str(vm_get(thread, 1));

    int res_status;
    if (vm_get_type(thread, 2) != NGString) {
        float float_val = to_float(vm_get(thread, 2));
        res_status = audio_set_parameter_value_float(sound_uid, to_cstr(param_name), float_val, silent);
    } else {
        const char* string_val = to_cstr(ng_str(vm_get(thread, 2)));
        res_status = audio_set_parameter_value_string(sound_uid, to_cstr(param_name), string_val, silent);
    }

    if (res_status != 1) {
        return 0;
    }

    vm_push(thread, ng_integer(1));
    return 1;
}

static int32_t cmdSoundListenerAt(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdSoundListenerAt
  return 0;
}

static int32_t cmdStopSound(dink_thread_t *thread, uint32_t num_params) {
  int id = to_int(vm_get(thread, 0));
  audio_stop_event(id);
  vm_push(thread, ng_integer(0));
  return 1;
}

static int32_t cmdStopLocalSounds(dink_thread_t *thread, uint32_t num_params) {
  audio_stop_all_local_sounds();
  return 0;
}

static int32_t cmdStopAllSounds(dink_thread_t *thread, uint32_t num_params) {
  if (num_params == 1 && to_int(vm_get(thread, 0)) == 0x400000) {
      audio_stop_all_sounds((ng_string_t){0, 0}, 0);
      audio_update();
      return 0;
  }
  
  ng_string_t bus_name = NG_STRING("master");
  if (num_params && num_params == 1) {
    bus_name = ng_str(vm_get(thread, 0));
  }
  
  audio_stop_all_sounds(bus_name, 0);
  return 0;
}

static int32_t cmdPauseAllSounds(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t group_name = NG_STRING("master");
  if (num_params == 2) {
    group_name = ng_str(vm_get(thread, 0));
  }

  uint8_t pause_state = to_int(vm_get(thread, 1));
  audio_pause_all_sounds(group_name, pause_state);
  return 0;
}

static int32_t cmdSoundVolume(dink_thread_t *thread, uint32_t num_params) {
  if(num_params == 2 && is_numeric(vm_get_type(thread, 0)) && is_numeric(vm_get_type(thread, 1))) {
    int32_t sound_id = to_int(vm_get(thread, 0));
    float volume = to_float(vm_get(thread, 1));
    audio_set_event_volume(sound_id, volume);
    return 0;
  } else {
    ng_string_t group_name = ng_str(vm_get(thread, 0));
    if(num_params != 2) {
      float current_vol = audio_get_volume(group_name);
      vm_push(thread, ng_float(current_vol));
      return 1;
    } else {
      float new_vol = 1.0f;
      new_vol = to_float(vm_get(thread, 1));
      audio_set_bus_volume(group_name, new_vol);
    }
  }
  return 0;
}

static int32_t cmdSoundMute(dink_thread_t *thread, uint32_t num_params) {
  if (!num_params) {
      vm_push(thread, ng_integer(audio_get_mute()));
      return 1;
  }

  uint8_t mute = to_int(vm_get(thread, 0));
  audio_set_mute(mute);
  return 0;
}

static int32_t cmdPlayTalkie(dink_thread_t *thread, uint32_t num_params) {
  ng_string_t talkie_id;
  ng_string_t cc_text;
  int32_t slot = 1;

  talkie_id = ng_str(vm_get(thread, 0));

  if (num_params == 2) {
      cc_text = ng_str(vm_get(thread, 1));
  } 
  else if (num_params == 3) {
      cc_text = ng_str(vm_get(thread, 1));
      slot = to_int(vm_get(thread, 2));
  }

  fprintf(stderr, "TODO: playTalkie: %.*s, cc_text: %.*s, slot: %d\n", (int)talkie_id.size, talkie_id.data, (int)cc_text.size, cc_text.data, slot);

  // TODO:
  // // "^@([a-z0-9_]*):([A-Z][A-Z0-9_]*)(:(.*))?$"
  // GGArray_GGString* matches = GGRegEx_captureWith(rxMarkersEx, talkie_id);
  // char formatted_path[256];

  // if (matches) {
  //   size_t count = matches->count;
    
  //   if (count >= 2) {
  //     GGString* marker_id = matches->items[0];
  //     GGObject* group_obj = (GGObject*)matches->items[1];

  //     if (group_obj && GGObject_isString(group_obj)) {
  //         ng_string_t suffix = GGString_getCStr(marker_id);
  //         ng_string_t folder = GGString_getCStr(group_obj);

  //         snprintf(formatted_path, sizeof(formatted_path), "%s/%s_%s", to_cstr(folder), to_cstr(folder), to_cstr(suffix));
  //         talkie_id = ng_string(formatted_path);
  //     }
  //   }
  // }

  // // TODO: show_sound_text(cc_text, NULL);

  // uint32_t handle = playTalkie(slot, talkie_id);
  // vm_push(thread, ng_integer(handle));

  return 0;
}

static int32_t cmdPlayTalkieAt(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdPlayTalkieAt
  fprintf(stderr, "TODO: playTalkieAt\n");
  return 0;
}

static int32_t cmdIsSoundPlaying(dink_thread_t *thread, uint32_t num_params) {
  uint32_t id = to_int(vm_get(thread, 0));
  vm_push(thread, ng_integer(audio_is_event_playing(id)));
  return 1;
}

static int32_t cmdFlushSounds(dink_thread_t *thread, uint32_t num_params) {
  audio_update();
  return 0;
}

static int32_t cmdFlushLoadingSounds(dink_thread_t *thread, uint32_t num_params) {
  audio_flush_sample_loading();
  return 0;
}

static void soundlib_init(void) {
    vm_add_native_func("defineSound", 1, 1, cmdDefineSound);
    vm_add_native_func("playSound", 1, 3, cmdPlaySound);
    vm_add_native_func("playSoundAt", 2, 4, cmdPlaySoundAt);
    vm_add_native_func("soundParam", 3, 4, cmdSoundParam);
    vm_add_native_func("soundListenerAt", 1, 2, cmdSoundListenerAt);
    vm_add_native_func("stopSound", 1, 1, cmdStopSound);
    vm_add_native_func("stopLocalSounds", 0, 0, cmdStopLocalSounds);
    vm_add_native_func("pauseAllSounds", 1, 2, cmdPauseAllSounds);
    vm_add_native_func("stopAllSounds", 0, 1, cmdStopAllSounds);
    vm_add_native_func("flushLoadingSounds", 0, 0, cmdFlushLoadingSounds);
    vm_add_native_func("soundVolume", 1, 2, cmdSoundVolume);
    vm_add_native_func("soundMute", 0, 1, cmdSoundMute);
    vm_add_native_func("playTalkie", 1, 3, cmdPlayTalkie);
    vm_add_native_func("playTalkieAt", 2, 4, cmdPlayTalkieAt);
    vm_add_native_func("isSoundPlaying", 1, 1, cmdIsSoundPlaying);
    vm_add_native_func("flushSounds", 0, 0, cmdFlushSounds);
    vm_add_native_func("flushLoadingSounds", 0, 0, cmdFlushLoadingSounds);
}

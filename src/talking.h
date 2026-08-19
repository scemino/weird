#define SAYLINE_STOP        0x2      // no sound
#define SAYLINE_HIDDEN        0x4000   
#define SAYLINE_QUIET         0x2000   // reduced sound
#define SAYLINE_QUEUE       0x8      // can overlap with another line
#define SAYLINE_CENTER        0x10     
#define SAYLINE_LEFT          0x20     
#define SAYLINE_RIGHT         0x40     
#define SAYLINE_HOLD          0x400    //held (= the flag forced by DEBUG_HOLD_SAYLINE)
#define SAYLINE_HIGH          0x80     
#define SAYLINE_LOW           0x100    
#define SAYLINE_TEXT          0x20000  // text only
#define SAYLINE_NOTALK        0x80000  // no mouth animation → corresponds to bit 0x13 (19) read in _sayLine for _no_talk_anin
#define SAYLINE_VO            0x40000  // voice-over
#define DEFAULT_SAYLINE_DURATION 9999.0f

static void _say_line(entity_t* actor, ng_string_t text);

static void lipsync_data(entity_t* actor, uint32_t data) {
  // TODO: lipsync data
}

static ng_string_t _parse_until(ng_string_t text, uint8_t c) {
  for (uint32_t i = 0; i < text.size; i++) {
    if(text.data[i] == c) {
      return (ng_string_t){text.data, i};
    }
  }
  return text;
}

static sayline_t parse_sayline(ng_string_t text) {
  uint32_t i = 0;
  translate_t text_info = translate(state->vm.vm->arena, text);
  ng_string_t t = text_info.text;
  char buffer[256];
  uint32_t buf_len = 0;

  ng_string_t anim = {0};
  uint32_t flags = 0;

  while(i < t.size) {
    if(t.data[i] == '{') {
      anim = _parse_until((ng_string_t){t.data + i + 1, t.size - i - 1}, '}');
      i += anim.size + 2;
    } else if(t.data[i] == '<') {
      ng_string_t comment = _parse_until((ng_string_t){t.data + i + 1, t.size - i - 1}, '>');
      i += comment.size + 2;
      printf("Sayline comment: %.*s\n", (int)comment.size, comment.data);
    } else if(t.data[i] == '[') {
      ng_string_t marker = _parse_until((ng_string_t){t.data + i + 1, t.size - i - 1}, ']');
      i += marker.size + 2;
      if(str_cequals(marker, "silent")) {
        flags |= SAYLINE_STOP;
      } else if(str_cequals(marker, "hidden")) {
        flags |= SAYLINE_HIDDEN;
      } else if(str_cequals(marker, "quiet")) {
        flags |= SAYLINE_QUIET;
      } else if(str_cequals(marker, "overlap")) {
        flags |= SAYLINE_QUEUE;
      } else if(str_cequals(marker, "center")) {
        flags |= SAYLINE_CENTER;
      } else if(str_cequals(marker, "left")) {
        flags |= SAYLINE_LEFT;
      } else if(str_cequals(marker, "right")) {
        flags |= SAYLINE_RIGHT;
      } else if(str_cequals(marker, "hold")) {
        flags |= SAYLINE_HOLD;
      } else if(str_cequals(marker, "high")) {
        flags |= SAYLINE_HIGH;
      } else if(str_cequals(marker, "low")) {
        flags |= SAYLINE_LOW;
      } else if(str_cequals(marker, "text")) {
        flags |= SAYLINE_TEXT;
      } else if(str_cequals(marker, "notalk")) {
        flags |= SAYLINE_NOTALK;
      } else if(str_cequals(marker, "vo")) {
        flags |= SAYLINE_VO;
      } else {
        fprintf(stderr, "Unknown sayline marker: %.*s\n", (int)marker.size, marker.data);
      }
    } else if(t.data[i] == '(') {
      ng_string_t dir = _parse_until((ng_string_t){t.data + i + 1, t.size - i - 1}, ')');
      i += dir.size + 2;
      printf("Sayline direction: %.*s\n", (int)dir.size, dir.data);
    } else {
      buffer[buf_len++] = t.data[i];
      i++;
    }
  }
  uint8_t* str = ARENA_ALLOC_ARRAY(state->vm.vm->arena, uint8_t, buf_len);
  memcpy(str, buffer, buf_len);
  return (sayline_t){(ng_string_t){str, buf_len}, anim, flags, text_info.id};
}

static void sayline_stop(entity_t* actor) {
  for (uint32_t i = 0; i < MAX_SAY_LINES; i++) {
    sayline_slot_t* slot = &state->say_lines[i];

    // actor == NULL means "stop all slots" (broadcast)
    if (actor && slot->actor != actor) {
      continue;
    }

    entity_t* slot_actor = slot->actor;

    if (slot_actor) {
      vm_run_with_args2(NG_STRING("_doneSayline"),
          state->vm.vm->root_table,
          slot_actor->table,
          0);
    }

    slot->is_talking = 0;
    slot->time_left = 0.0f;
    slot->actor = 0;

    // TODO: GGSoundFMOD::stopEvent(slot->sid) équivalent
    slot->sid = 0;

    if (slot_actor) {
      slot_actor->talking_flag = 0;
      // TODO: stopTalking(slot_actor) — arrête l'animation de bouche côté Entity
      slot->actor = 0;
    }
  }
}

static void done_talking(entity_t* actor) {
  actor->talking_flag = 0;
  if(ng_arrlen(actor->sayline_queue) > 0) {
    ng_string_t next_line = actor->sayline_queue[0];
    ng_arrdel(actor->sayline_queue, 0);
    _say_line(actor, next_line);
  } else {
    // TODO: stop_talking_animation(actor);
  }
}

static void _sayline_done(int32_t id) {
  NG_ASSERT(id >= 0 && id < MAX_SAY_LINES);
  sayline_slot_t* slot = &state->say_lines[id];
  if(!slot->actor) return;

  vm_run_with_args2(NG_STRING("_doneSayline"),
      state->vm.vm->root_table,
      slot->actor->table,
      0);

  entity_t* actor = slot->actor;
  slot->is_talking = 0;
  slot->actor = 0;
  slot->flags = 0;
  slot->time_left = 0.0f;

  actor->talking_flag = 0;
  // TODO: stop_event(slot->sid);
  slot->sid = 0;
  done_talking(actor);
}

static void sayline_done(int32_t id) {
  if(id < 0) {
    for(uint32_t i = 0; i < MAX_SAY_LINES; i++) {
      _sayline_done(i);
    }
  } else {
    _sayline_done(id);
  }
}

static void stop_talking(entity_t* actor) {
  if (actor->in_stop_talking)
    return;

  actor->in_stop_talking = 1;

  sayline_stop(actor);
  // TODO: stop_talking_animation(actor);
  actor->sayline_queue = ng_arrfree(actor->sayline_queue);

  actor->in_stop_talking = 0;
}

static dispatch_result_t sayline_dispatch(entity_t* actor, ng_string_t text, ng_string_t anim, uint32_t flags, uint32_t id) {
  if (!actor || actor->room != state->scene.room) { return DISPATCH_RESULT_FAILED; }

  for(uint32_t i = 0; i < MAX_SAY_LINES; i++) {
    if(state->say_lines[i].actor == actor) {
      sayline_stop(actor);
    }
  }

  if (flags & SAYLINE_STOP) { 
    _sayline_done(0); 
    return DISPATCH_RESULT_FAILED; 
  }

  uint32_t index = 0;
  if (flags & SAYLINE_QUEUE) {
    for(uint32_t i = 1; i < MAX_SAY_LINES; i++) {
      if(!state->say_lines[i].actor) {
        index = i;
        break;
      }
    }
    if(index == 0) {
      fprintf(stderr, "No available sayline slots for actor %.*s\n", (int)actor->key.size, actor->key.data);
      return DISPATCH_RESULT_FAILED;
    }
    flags |= SAYLINE_QUEUE;
  } else if (state->say_lines[0].actor) {
    sayline_stop(state->say_lines[0].actor);
  }

  // Text mode
  static const int SAYLINE_MODE = 2;
  if (id == 0 || (SAYLINE_MODE & 2) == 0) { // TODO: settings.SAYLINE_MODE
    lipsync_data(actor, 0); // reset lipsync
    ng_value_t time_v = vm_run_func_with_args(NG_STRING("_startSayline"), 
        state->vm.vm->root_table,
        actor->table,
        ng_string(state->vm.vm->arena, text.data, text.size),
        ng_integer(flags), 
        ng_integer(0), // extraData
        ng_integer(id),
        0);
    float time_left = to_float(time_v);
    if (time_left <= 0.0) { 
      _sayline_done(index); 
      return DISPATCH_RESULT_FAILED;
    }
    sayline_slot_t* slot = &state->say_lines[index];
    slot->flags = flags; 
    slot->is_talking = 1; 
    slot->time_left = NG_TEST_BIT(flags, 10) ? time_left : DEFAULT_SAYLINE_DURATION;
    slot->actor = actor; 
    slot->sid = 0;
    state->sayline_time = state->game.game_time;
  } else {
    // audio mode
    ng_string_t talkie_symbol = ng_dict_str(ng_dict(actor->table), NG_STRING("_talkie_symbol"));
    ng_string_t audio_path = str_format(state->vm.vm->arena, "%.*s/%.*s_%d", (int)talkie_symbol.size, talkie_symbol.data, (int)talkie_symbol.size, talkie_symbol.data, id);
    
    sayline_slot_t* slot = &state->say_lines[index];
    slot->flags = flags; 
    slot->time_left = 0.0f;
    slot->is_talking = 1; 
    slot->actor = actor; 

    uint32_t sound;
    if (NG_TEST_BIT(flags, 0x14)) {
      float x = 0.0f, y = 0.0f;
      ng_point_t center = obj_center_hotspot(actor);
      sound = audio_play_talkie_event_at(index, audio_path, center.x, center.y, 0.0f);
    } else {
      sound = audio_play_talkie(index, audio_path);
    }

    if (sound == 0) {
        obj_lip_sync_data(actor, (ng_value_t){0});
        id = 0;
        // TODO:
        NG_ASSERT(0 && "Not implemented: audio_play_talkie failed");
    }

    slot->sid = sound;
    actor->talkie_sid = sound;

    ng_string_t lip_path = str_format(state->arena, "%.*s_%d_%s.lip", (int)talkie_symbol.size, talkie_symbol.data, id, "en"); // use the chosen language code
    ng_value_t lip_lines = (ng_value_t){0};
    if(ng_packs_entry(lip_path).len) {
        lip_lines = load_lines(state->arena, ng_packs_read_raw(lip_path));
    }
    obj_lip_sync_data(actor, lip_lines);
    state->sayline_time = state->game.game_time;

    if (SAYLINE_MODE == 2) { // TODO: settings.SAYLINE_MODE
        flags |= 0x10000;
    }

    vm_run_with_args2(NG_STRING("_startSayline"), state->vm.vm->root_table, actor->table, ng_string(state->arena, text.data, (int)text.size), ng_integer(flags), ng_integer(0), ng_integer(id), 0);
  }

  return DISPATCH_RESULT_OK;
}

static void _say_line(entity_t* actor, ng_string_t text) {
  if(!actor || !text.size)
    return;

  if(!str_cequals(actor->key, "vo") && !str_cequals(actor->key, "cu") && (actor->room != state->scene.room || actor->hidden)) {
    return;
  }

  sayline_t line = parse_sayline(text);
  ng_value_t script_result = vm_run_func_with_args(NG_STRING("_sayingLine"), state->vm.vm->root_table, actor->table, ng_string(state->arena, line.text.data, line.text.size), 0);
  if(script_result.type == NGString) {
    ng_string_t new_text = ng_str(script_result);
    if(new_text.size > 0) {
      line.text = new_text;
    }
  }

  dispatch_result_t dispatch_result = DISPATCH_RESULT_FAILED;
  if(line.text.size) {
    dispatch_result = sayline_dispatch(actor, line.text, line.anim, line.flags, line.id);
  }

  if(!line.text.size || dispatch_result != DISPATCH_RESULT_OK) {
    sayline_stop(actor);
    obj_stop_talking_animation(actor);
    return;
  }

  actor->talkie_id = (line.id != 0) ? line.id : -1;
  actor->no_talk_anim = (line.flags >> 19) & 1;
  obj_start_talking_animation(actor, 0);
}

static void say_lines(entity_t* actor, ng_string_t text) {
  if(actor->talking_flag == 0 && ng_arrlen(actor->sayline_queue) == 0) {
    // actor is not talking, start sayline immediately
    _say_line(actor, text);
  } else {
    // actor is already talking, queue the sayline
    ng_arrput(actor->sayline_queue, text);
  }
}

static uint8_t is_event_playing(uint32_t event_id) {
  return 0; // TODO: implement event checking
}

static void sayline_update(float dt) {
  int slot_index = 0;
  do {
    sayline_slot_t* slot = &state->say_lines[slot_index];
    if (slot->is_talking) {
      if (slot->sid == 0) {
        slot->time_left -= dt;
        if (slot->time_left <= 0.0) {
          slot->time_left = 0.0;
          _sayline_done(slot_index);
        }
      } else {
        if (!is_event_playing(slot->sid)) {
          slot->time_left = 0;
          _sayline_done(slot_index);
        }
      }
    }
    slot_index++;
  } while (slot_index < MAX_SAY_LINES);
}

static uint8_t is_talking(entity_t* actor) {
  for(uint32_t i = 0; i < MAX_SAY_LINES; i++) {
    sayline_slot_t* slot =  &state->say_lines[i];
    if(slot->is_talking) {
      if(!actor) {
        return !(slot->flags & SAYLINE_QUEUE);
      }
      if(slot->actor == actor) {
        return 1;
      }
    }
  }
  return 0;
}

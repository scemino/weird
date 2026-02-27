static struct{
  struct {
    struct {
      ng_string_t name;
      ng_value_t* value;
    } data[256];
    uint32_t count;
  } vars;
} _dbg_state;

static void dbg_init(void) {
}

static void _dbg_add_var(ng_string_t name, ng_value_t* value) {
  for (uint32_t i = 0; i < _dbg_state.vars.count; i++) {
    if(ng_str_eq(_dbg_state.vars.data[i].name, name)) {
      return;
    }
  }
  if(_dbg_state.vars.count >= 256) return;
  _dbg_state.vars.data[_dbg_state.vars.count++] = (typeof(_dbg_state.vars.data[0])){name, value};
}

static void _dbg_remove_var(ng_string_t name) {
  for (uint32_t i = 0; i < _dbg_state.vars.count; i++) {
    if(ng_str_eq(_dbg_state.vars.data[i].name, name)) {
      if(i != 0) {
        _dbg_state.vars.data[i] = _dbg_state.vars.data[_dbg_state.vars.count-1];
      }
      _dbg_state.vars.count--;
      return;
    }
  }
}

static void _dbg_img_node(ng_game_image* image);

static const char* _dbg_get_entity_type_str(entity_type_t type) {
  switch (type) {
    case ENTITY_TYPE_ACTOR: return "Actor";
    case ENTITY_TYPE_OBJECT: return "Object";
    case ENTITY_TYPE_PROP: return "Prop";
    case ENTITY_TYPE_SPOT: return "Spot";
    case ENTITY_TYPE_TRIGGER: return "Trigger";
    case ENTITY_TYPE_EMITTER: return "Emitter"; 
    default: return "Unknown";
  }
}

static void dbg_objects(void) {
  static bool objects_open = true;
  static int hidden = 2;

  igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
  if(igBegin("Objects", &objects_open, 0)) {
    if(igSmallButton("hidden")) {
      hidden = (hidden+1)%3;
    }
    if(scene_state.room) {
      for (uint32_t i = 0; i < scene_state.room->layer_entities.count; i++) {
        entity_t* ent = scene_state.room->layer_entities.data[i];
        if(ent->deleted || ent->hidden == hidden) continue;
        ng_string_t key = ng_dict_str(ng_dict(ent->table), "_key");
        if(igTreeNode(cstr_format("Object %p: %.*s (%u)", ent, (int)ent->key.size, ent->key.data, ent->id))) {
          if(igSmallButton("Table...")) {
            char* obj_key = cstr_format("%.*s.%.*s", (int)scene_state.room->name.size, scene_state.room->name.data, (int)key.size, key.data);
            uint32_t len = strlen(obj_key);
            ng_string_t var_key = {ARENA_ALLOC_ARRAY(state_vm.vm->arena, uint8_t, len), len};
            memcpy(var_key.data, obj_key, len);
            _dbg_add_var(var_key, ent->table);
          }
          igText("Type: %s", _dbg_get_entity_type_str(ent->type));
          igDragFloat2("Room position", &ent->pos.x);
          igDragFloat2("Origin", &ent->origin.x);
          igDragInt("Zsort", &ent->zsort);
          igText("Layer %u", ent->layer);
          igCheckbox("hidden", &ent->hidden);
          igCheckbox("touchable", &ent->touchable);
          if(ent->sprite) {
            igColorEdit4("Color", (float*)&ent->sprite->color.r, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
          }
          _dbg_img_node(ent->sprite);
          igTreePop();
        }
      }
    }
  }
  igEnd();
}

static void _dbg_var_value(ng_value_t* value) {
  if(value) {
      switch (value->type) {
      case NGNull:
        igText("null");
        break;
      case NGInteger:
        igText("%d", value->value.integer);
        break;
      case NGString:
        igText("\"%.*s\"", (int)value->value.string.size, value->value.string.data);
        break;
      case NGFloat:
        igText("%f", value->value.fvalue);
        break;
      case NGArray: {
        ng_array_t *arr = ng_arr(value);
        for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
          ng_value_t *val = ng_arr_v(arr, i);
          if(val->type == NGDictionary || val->type == NGArray) {
            if(igTreeNode(val->type == NGDictionary ? "{}" : "[]")) {
              _dbg_var_value(val);
              igTreePop();
            }
          } else {
            _dbg_var_value(val);
          }
        }
        break;
      }
      case NGDictionary: {
        ng_dictionary_t *dict = ng_dict(value);
        ng_dict_iter_t iter = ng_dict_iter(dict);
        char *key = 0;
        while ((key = ng_dict_next(&iter))) {
          ng_value_t *val = ng_dict_get(dict, key);
          if(val->type == NGDictionary || val->type == NGArray) {
            if(igTreeNode(cstr_format("%s = %s", key, val->type == NGDictionary ? "{}" : "[]"))) {
              _dbg_var_value(val);
              igTreePop();
            }
          } else {
            igText("%s = ", key);
            igSameLine();
            _dbg_var_value(val);
          }
        }
        break;
      }
      case NGClosure:
        igText("(closure)");
        break;
      case NGPoint: {
        ng_point_t point = ng_pt(value);
        igText("POINT(%.1f, %.1f)", point.x, point.y);
        break;
      }
      case NGNatFunction: 
        igText("(native function: %.*s)", (int)value->value.nat_function->name.size, value->value.nat_function->name.data);
        break;
      case NGNatPtr: 
        igText("(native pointer: 0x%p)", value->value.nat_ptr);
        break;
      default:
        igText("(unknown type)");
        break;
      }
    } else {
      igText("null");
    }
}

static void dbg_var(ng_string_t name, ng_value_t* value) {
  bool var_open = true;
  if(igBegin(cstr_format("Watch %.*s", (int)name.size, name.data), &var_open, 0)) {
    _dbg_var_value(value);
  }
  if(!var_open) {
    _dbg_remove_var(name);
  }
  igEnd();
}

static void dbg_vars(void) {
  for (uint32_t i = 0; i < _dbg_state.vars.count; i++) {
    dbg_var(_dbg_state.vars.data[i].name, _dbg_state.vars.data[i].value);
  }
}

static const char* _dbg_img_name(ng_game_image_type type) {
  switch(type) {
    case IMG_IMAGE: return "Image";
    case IMG_TEXT: return "Text";
    case IMG_SHAPE: return "Shape";
    case IMG_SPINE: return "Spine";
    case IMG_LINE: return "Line";
    default: return "Unknown";
  }
}

static void _dbg_img_node(ng_game_image* image) {
  if(!image || image->deleted)
      return;
    ng_string_t s = {0,0};
    if(image->type == IMG_IMAGE && image->image.image && image->image.image->ss_img) {
     s = image->image.image->ss_img->name;
    } else if(image->type == IMG_TEXT) {
      s = image->text.text;
    }

    igPushIDPtr(image);
    if(igTreeNode(cstr_format("Image %p (%.*s)", image, (int)s.size, s.data))) {
      igText("Type: %s", _dbg_img_name(image->type));
      igDragFloat2("Position", &image->pos.x);
      igDragFloat2("Origin", &image->origin.x);
      igDragFloat2("Scale", &image->scale.x);
      if(image->type == IMG_TEXT) {
        igText("Font name: %s", image->text.font->name);
        igText("Font size: %.1f", image->text.font->size);
      }
      igColorEdit4("Color picker", (float*)&image->color.r, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
      igCheckbox("hidden", &image->hidden); igSameLine(); igCheckbox("untouchable", &image->untouchable); 
      for (uint32_t i = 0; i < gfx_state.images.count; i++) {
        ng_game_image* child = gfx_state.images.data[i];
        if(child->parent == image) {
          _dbg_img_node(child);
        }
      }
      igTreePop();
    }
    igPopID();
}

static void dbg_images(void) {
  static bool images_open = true;

  igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
  if(igBegin("UI Images", &images_open, 0)) {
    for (uint32_t i = 0; i < gfx_state.images.count; i++) {
      ng_game_image* image = gfx_state.images.data[i];
      if(!image->parent && !image->deleted) {
        _dbg_img_node(image);
      }
    }
    igSeparator();
    for (uint32_t i = 0; i < scene_state.buttons.count; i++) {
      ng_button* button = scene_state.buttons.data[i];
      if(button->deleted) continue;
      igText("Button %p for image %p parent %p", button->id, button->img, button->parent);
    }
  }
  igEnd();
}

static void dbg_room(void) {
  static bool room_open = true;

  igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
  if(igBegin("Room info", &room_open, 0)) {
    if(scene_state.room) {
      igText("Room: %.*s(%u)", (int)scene_state.room->name.size, scene_state.room->name.data, scene_state.room->id);
    }
    if(!state.hover_entity) {
      igText("Entity hover: (none)");  
    } else {
      igText("Entity hover: %.*s", (int)state.hover_entity->key.size, state.hover_entity->key.data);
    }
    igText("Game time: %.1f", game_state.game_time);
    igSameLine();
    if(igSmallButton("x0")) {
      game_state.game_speed = 0.0f;
    }
    igSameLine();
    if(igSmallButton("x1")) {
      game_state.game_speed = 1.0f;
    }
    igSameLine();
    if(igSmallButton("x5")) {
      game_state.game_speed = 5.0f;
    }
    igSameLine();
    if(igSmallButton("x10")) {
      game_state.game_speed = 10.0f;
    }
    igDragFloat2("Camera pos", &gfx_state.camera_pos.x);
    igDragFloatEx("Camera zoom", &gfx_state.zoom_motor.float_value, 0.01f, 0.0f, 10.0f, "%.1f", ImGuiSliderFlags_None);
    igText("Input state: 0x%08x", game_state.input_state);
    igText("Mouse pos: %.1f, %.1f", state.cursor.pos.x, state.cursor.pos.y);
    ng_point_t room_pos = screen_to_room(state.cursor.pos);
    igText("Room pos: %.1f, %.1f", room_pos.x, room_pos.y);
    if(scene_state.room) {
      igText("Room bounds: %d,%d x %d,%d", scene_state.room->room_bounds.pos.x, scene_state.room->room_bounds.pos.y, scene_state.room->room_bounds.size.x, scene_state.room->room_bounds.size.y);
      igText("Room size: %d,%d", (int)scene_state.room->room_size.x, (int)scene_state.room->room_size.y);
      igText("Room layers:");
      for (int32_t layer = MAX_LAYERS-1; layer >= 0; layer--) {
        if(!scene_state.room->layer_images[layer]) continue;
        const char* name = cstr_format("Hide %s %d", layer >= 5 ? "Background" : "Foreground", layer - 5);
        if(igTreeNode(name)) {
          igCheckbox("Hide", &scene_state.room->layer_hidden[layer]);
          igDragFloat2("Parallax", &scene_state.room->layer_parallax[layer].x);
          igDragFloat2("Offset", &scene_state.room->layer_offset[layer].x);
          igTreePop();
        }
      }
    }
  }
  igEnd();
}

static void dbg_draw(void) {
  dbg_images();
  dbg_objects();
  dbg_vars();
  dbg_room();

  igText("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / igGetIO()->Framerate, igGetIO()->Framerate);

  if (igBeginTable("Threads", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg)) {
    igTableSetupColumnEx("Type", 0, 40, 0);
    igTableSetupColumnEx("Id", 0, 100, 0);
    igTableSetupColumnEx("Name", 0, 200, 0);
    igTableSetupColumnEx("Filename", 0, 200, 0);
    igTableHeadersRow();
    for (size_t i = 0; i < state_vm.vm->threads.count; i++) {
        dink_thread_t* thread = &state_vm.vm->threads.data[i];
        if(thread->state == DEAD) continue;
        igTableNextRow();
        igTableNextColumn();
        igText("%s", thread->global ? "global" : "local");
        igTableNextColumn();
        igText("%5u", thread->id);
        igTableNextColumn();
        igText("%s (%s)", thread->func->func->name, thread->func->func->uid);
        igTableNextColumn();
        igText("%s:%u", thread->func->func->script_name, thread->func->pc);
    }
    igEndTable();
  }
}

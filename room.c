#define MAX_ROOMS (100)
typedef struct ng_rooms {
  ng_room data[MAX_ROOMS];
  uint32_t count;
} ng_rooms;

static struct {
  ng_room* room;
  ng_id next_room_id;
  ng_rooms rooms;
} room_state = {0, {0x3d0900, 0x7fffffff, 0x3d0900}, {0}};

ng_id* ng_room_next_id() {
    return &room_state.next_room_id;
}

ng_room* ng_room_from_id(uint32_t id) {
  for (uint32_t i = 0; i < room_state.rooms.count; i++)
  {
    room_state.rooms.data[i];
    ng_dictionary_t* table = ng_dict(room_state.rooms.data[i].table);
    ng_value_t* v_id = ng_dict_get(table, "_id");
    if(v_id && v_id->type == NGInteger && ng_int(v_id) == id) {
      return &room_state.rooms.data[i]; 
    }
  }
  return 0;
}

static ng_ivec2 _ng_parse_vec(ng_string_t str) {
  if (!str.size)
    return (ng_ivec2){0, 0};
  int x, y;
  sscanf(str.data, "(%d,%d)", &x, &y);
  return (ng_ivec2){x, y};
}

static ng_fvec2 _ng_parse_fvec(ng_string_t str) {
  if (!str.size)
    return (ng_fvec2){0, 0};
  float x, y;
  sscanf(str.data, "(%f,%f)", &x, &y);
  return (ng_fvec2){x, y};
}

static void _ng_read_spritesheet_size(ng_dictionary_t *j_frame, ng_ivec2 *vec) {
  vec->x = ng_dict_int(j_frame, "w");
  vec->y = ng_dict_int(j_frame, "h");
}

static void _ng_read_spritesheet_rect(ng_dictionary_t *j_frame, ng_rect *rect) {
  rect->size.x = ng_dict_int(j_frame, "w");
  rect->size.y = ng_dict_int(j_frame, "h");
  rect->pos.x = ng_dict_int(j_frame, "x");
  rect->pos.y = ng_dict_int(j_frame, "y");
}

static void _ng_spritesheet_read_image(ng_spritesheet_image *spritesheet, ng_dictionary_t *j_spritesheet) {
  ng_dictionary_t *j_frame = ng_dict_dict(j_spritesheet, "frame");
  _ng_read_spritesheet_rect(j_frame, &spritesheet->frame);
  ng_dictionary_t *j_spriteSourceSize = ng_dict_dict(j_spritesheet, "spriteSourceSize");
  _ng_read_spritesheet_rect(j_spriteSourceSize, &spritesheet->spriteSourceSize);
  ng_dictionary_t *j_sourceSize = ng_dict_dict(j_spritesheet, "sourceSize");
  _ng_read_spritesheet_size(j_sourceSize, &spritesheet->sourceSize);
}

static void ng_load_ktx_data(ng_pack_data data, const char *label, sg_image image) {
  /* the file data has been fetched, since we provided a big-enough
  buffer we can be sure that all data has been loaded here
  */
  const uint8_t ktx1Identifier[12] = {0xAB, 0x4B, 0x54, 0x58, 0x20, 0x31,
                                0x31, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};
  int size = 0;
  char *ptr = (char *)(data.data);
  if (strncmp((char *)ktx1Identifier, ptr, 12)) {
    ptr = stbi_zlib_decode_noheader_malloc(ptr + 2, (int)(data.size), &size);
  } else {
    size = (int)data.size;
  }
  KTXTextureHeader *header = (KTXTextureHeader *)ptr;
  ptr = (char *)ptr + sizeof(KTXTextureHeader);
  bool isKTX1 =strncmp((char *)ktx1Identifier, (char *)header->identifier, 12) == 0;
  if (isKTX1) {
    assert(header->glInternalFormat == 0x8E8C);
    size_t kvBytesRead = 0;
    while (kvBytesRead < header->bytesOfKeyValueData) {
      uint32_t kvCount = *(uint32_t *)ptr;
      ptr += 4;
      // Align to 4 bytes boundary.
      if (kvCount & 0x03)
        kvCount = (kvCount + 0x04) & (uint8_t)~0x03;
      ptr += kvCount;
    }

    sg_image_data img_data = {0};
    for (uint32_t mip_index = 0; mip_index < header->numberOfMipmapLevels; mip_index++) {
      // The first four bytes of each mipmap level holds the size of the level
      // image data.
      uint32_t levelSizeInBytes = *(uint32_t *)ptr;
      ptr += 4;
      // But this size must also align to a four byte boundary.
      if (levelSizeInBytes & 0x03)
        levelSizeInBytes = (levelSizeInBytes + 0x04) & 0x03;

      img_data.subimage[0][mip_index] = (sg_range){.ptr = ptr, .size = (size_t)(levelSizeInBytes)};
      ptr += levelSizeInBytes;
    }

    sg_init_image(image, &(sg_image_desc){
                             .width = (int)(header->pixelWidth),
                             .height = (int)(header->pixelHeight),
                             .num_mipmaps = (int)(header->numberOfMipmapLevels),
                             .pixel_format = SG_PIXELFORMAT_BC7_RGBA,
                             .data = img_data,
                             .label = label});
  }
}

void ng_load_ktx(arena_t* arena, ng_packs *packs, const char *entry, sg_image image) {
  ng_pack_data data = ng_packs_read(arena, packs, entry);
  ng_load_ktx_data(data, entry, image);
}

static void _ng_read_spritesheet(ng_dictionary_t *j_spritesheet, ng_spritesheet *spritesheet) {
  spritesheet->image = sg_alloc_image();
  spritesheet->images.count = 0;
  ng_dictionary_t *j_frames = ng_dict_dict(j_spritesheet, "frames");
  ng_dict_iter_t iter = ng_dict_iter(j_frames);
  const char *key;
  while((key = ng_dict_next(&iter))) {
    ng_dictionary_t *j_frame = ng_dict_dict(j_frames, key);
    NG_ASSERT(spritesheet->images.count<MAX_SPRITESHEET_IMAGES);
    ng_spritesheet_image* image = &spritesheet->images.data[spritesheet->images.count++];
    image->name.data = (uint8_t*)key;
    image->name.size = strlen(key);
    _ng_spritesheet_read_image(image, j_frame);
  }
}

static ng_spritesheet_image * _ng_get_atlas_image(ng_room* room, const char *name) {
  if (!name || !strcmp(name, "null"))
    return 0;

  for (int n = 0; n < room->spritesheets.count; n++) {
    ng_spritesheet *spritesheet = &room->spritesheets.data[n];
    for (uint8_t i = 0; i < spritesheet->images.count; i++) {
      if (!spritesheet->images.data[i].name.size)
        break;
      if (!strcmp(spritesheet->images.data[i].name.data, name)) {
        return &spritesheet->images.data[i];
      }
    }
  }
  NG_ASSERT(0 && "name not found in any spritesheets");
  return 0;
}

static void _ng_read_images(ng_room *room, ng_value_t *j_background, vec_image_ptr_t *background) {
  if (j_background->type == NGArray) {
    ng_array_t *j_background_arr = ng_arr(j_background);
    for (uint32_t i = 0; i < ng_arr_count(j_background_arr); i++) {
      ng_spritesheet_image *image = _ng_get_atlas_image(room, ng_arr_str(j_background_arr, i));
      if (image) {
        vec_push(background, image);
      }
    }
  } else {
    ng_spritesheet_image *image = _ng_get_atlas_image(room, ng_str(j_background).data);
    if (image) {
      vec_push(background, image);
    }
  }
}

static ng_fvec2 _ng_read_point(ng_value_t *json) {
  float x, y;
  ng_string_t value = ng_str(json);
  sscanf(value.data, "(%f,%f)", &x, &y);
  return (ng_fvec2){x, y};
}

static ng_fvec2 _ng_read_parallax(ng_dictionary_t *j_layer) {
  ng_value_t *j_parallax = ng_dict_get(j_layer, "parallax");
  if (j_parallax->type == NGString) {
    return _ng_read_point(j_parallax);
  }

  float value = ng_flt(j_parallax);
  return (ng_fvec2){value, value};
}

static void _ng_read_layer(ng_room* room, ng_dictionary_t *jLayer, ng_layer *layer) {
  ng_value_t *j_name = ng_dict_get(jLayer, "name");
  _ng_read_images(room, j_name, &layer->images);
  layer->parallax = _ng_read_parallax(jLayer);
  layer->zsort = ng_dict_float(jLayer, "zsort");
  ng_value_t* j_offset = ng_dict_get(jLayer, "offset");
  if (j_offset) {
    layer->offset = _ng_read_point(j_offset);
  }
  layer->fit = ng_dict_str(jLayer, "fit");
  layer->visible = 1;
  layer->valid = 1;
}

static bool _ng_object_bool(ng_dictionary_t *j_obj, const char *name) {
  return ng_dict_get(j_obj, name) != 0;
}

static ng_object_type _ng_object_get_type(ng_dictionary_t *j_obj) {
  if (_ng_object_bool(j_obj, "prop"))
    return OT_PROP;
  if (_ng_object_bool(j_obj, "spot"))
    return OT_SPOT;
  if (_ng_object_bool(j_obj, "emitter"))
    return OT_EMITTER;
  if (_ng_object_bool(j_obj, "trigger"))
    return OT_TRIGGER;
  return OT_OBJECT;
}

static void _ng_object_init(ng_object *obj) {
  switch (obj->type) {
  case OT_OBJECT:
    obj->obj.anims.count = 0;
    break;
  case OT_PROP:
    obj->prop.anims.count = 0;
    break;
  case OT_SPOT:
  case OT_EMITTER:
  case OT_TRIGGER:
  default:
    break;
  }
  obj->visible = true;
}

static void _ng_anim_init(ng_anim *anim) {
  vec_init(&anim->frames, "frames");
  anim->loop = false;
}

static void _ng_anim_read(ng_room *room, ng_anim *anim, ng_dictionary_t *jAnim) {
  anim->name = ng_dict_str(jAnim, "name");
  anim->loop = ng_dict_int(jAnim, "loop");
  ng_array_t *j_frames = ng_dict_arr(jAnim, "frames");
  for (uint32_t i = 0; i < ng_arr_count(j_frames); i++) {
    const char* frame = ng_arr_str(j_frames, i);
    vec_push(&anim->frames, _ng_get_atlas_image(room, frame));
  }
}

static void _ng_read_rect(ng_string_t value, ng_hotspot *rect) {
  sscanf(value.data, "((%d,%d),(%d,%d),(%d,%d),(%d,%d))", &rect->top_left.x,
         &rect->top_left.y, &rect->bottom_left.x, &rect->bottom_left.y,
         &rect->bottom_right.x, &rect->bottom_right.y, &rect->top_right.x,
         &rect->top_right.y);
}

static void _ng_object_read(ng_room *room, ng_packs *packs, ng_object *obj, ng_dictionary_t *j_obj) {
  obj->name = ng_dict_str(j_obj, "name");
  obj->type = _ng_object_get_type(j_obj);
  _ng_object_init(obj);
  obj->pos = _ng_parse_vec(ng_dict_str(j_obj, "pos"));
  obj->origin = obj->pos;
  obj->shader = ng_dict_str(j_obj, "shader");
  switch (obj->type) {
  case OT_OBJECT: {
    ng_array_t *j_anims = ng_dict_arr(j_obj, "animations");
    for (uint32_t i = 0; i < ng_arr_count(j_anims); i++) {
      ng_dictionary_t *j_anim = ng_arr_dict(j_anims, i);
      NG_ASSERT(room->anims.count < MAX_ANIMS);
      ng_anim* pAnim = &room->anims.data[room->anims.count];
      NG_ASSERT(obj->obj.anims.count < MAX_ANIMS_BY_OBJ);
      obj->obj.anims.data[obj->obj.anims.count].index = room->anims.count;
      room->anims.count++;
      obj->obj.anims.count++;
      _ng_anim_init(pAnim);
      _ng_anim_read(room, pAnim, j_anim);
    }
    _ng_read_rect(ng_dict_str(j_obj, "hotspot"), &obj->obj.hotspot);
    obj->obj.use_pos = _ng_parse_vec(ng_dict_str(j_obj, "usepos"));
    obj->obj.target_pos = _ng_parse_vec(ng_dict_str(j_obj, "targetPos"));
    obj->scale = _ng_parse_fvec(ng_dict_str(j_obj, "scale"));
    obj->zsort = ng_dict_float(j_obj, "zsort");
    if (_ng_object_bool(j_obj, "spine")) {
      obj->obj.spine.spine_file = ng_dict_str(j_obj, "spinefile");
      //TODO: _ng_object_load_spine(packs, &obj->obj.anims, &obj->obj.spine);
    }
    obj->obj.use_dir = ng_dict_int(j_obj, "usedir");
    break;
  }
  case OT_SPOT:
    obj->spot.use_dir = ng_dict_int(j_obj, "usedir");
    break;
  case OT_PROP: {
    ng_array_t *j_anims = ng_dict_arr(j_obj, "animations");
    for (uint32_t i = 0; i < ng_arr_count(j_anims); i++) {
      ng_dictionary_t *j_anim = ng_arr_dict(j_anims, i);
      NG_ASSERT(room->anims.count < MAX_ANIMS);
      ng_anim* pAnim = &room->anims.data[room->anims.count];
      NG_ASSERT(obj->prop.anims.count < MAX_ANIMS_BY_OBJ);
      obj->prop.anims.data[obj->prop.anims.count].index = room->anims.count;
      room->anims.count++;
      obj->prop.anims.count++;
      _ng_anim_init(pAnim);
      _ng_anim_read(room, pAnim, j_anim);
    }
    obj->zsort = ng_dict_float(j_obj, "zsort");
    if (_ng_object_bool(j_obj, "spine")) {
      obj->prop.spine.spine_file = ng_dict_str(j_obj, "spinefile");
      //TODO: _ng_object_load_spine(packs, &obj->prop.anims, &obj->prop.spine);
    }
    obj->prop.render_group = ng_dict_int(j_obj, "renderGroup");
    obj->layer = ng_dict_int(j_obj, "layer");
    obj->scale = _ng_parse_fvec(ng_dict_str(j_obj, "scale"));
    break;
  }
  case OT_TRIGGER: {
    _ng_read_rect(ng_dict_str(j_obj, "hotspot"),
                  &obj->trigger.hotspot);
    obj->trigger.use_pos =
        _ng_parse_vec(ng_dict_str(j_obj, "usepos"));
    obj->zsort = ng_dict_float(j_obj, "zsort");
    obj->trigger.use_dir = ng_dict_int(j_obj, "usedir");
    break;
  }
  case OT_EMITTER:
    /* TODO: emitter */
    break;
  default:
    break;
  }
}

static int sort_object(const void *o1, const void *o2) {
  const ng_object_id * id1 = (const ng_object_id *)o1;
  const ng_object_id * id2 = (const ng_object_id *)o2;
  const ng_object * obj1 = &room_state.room->objects.data[id1->index];
  const ng_object * obj2 = &room_state.room->objects.data[id2->index];
  int result = obj2->zsort - obj1->zsort;
  if(result != 0) {
    return result;    
  }
  return obj2->index - obj1->index;
}

ng_room* ng_room_read(arena_t *arena, ng_packs *packs, ng_string_t room_name) {
  ng_room *room = &room_state.rooms.data[room_state.rooms.count++];
  room_state.room = room;
  room->layers[5].valid = 1;
  room->layers[5].visible = 1;
  room->spritesheets.count = 0;;
  vec_init(&room->background, "background");

  char name[64];
  sprintf(name, "%.*s.wimpy", (int)room_name.size, room_name.data);

  ng_value_t *j_room = ng_packs_read_dict(arena, packs, name);
  ng_dictionary_t *j_room_obj = ng_dict(j_room);

  // load sprite sheet
  ng_string_t sheet = ng_dict_str(j_room_obj, "sheet");
  for (int i = 0; i < 6; i++) {
    const char *spritesheet_name = cstr_format("%.*s%d-hd.json", (int)sheet.size, sheet.data, i);
    ng_value_t *j_spritesheet = ng_packs_read_dict(arena, packs, spritesheet_name);
    if (!j_spritesheet)
      break;

    ng_dictionary_t *j_spritesheet_obj = ng_dict(j_spritesheet);
    NG_ASSERT(room->spritesheets.count<MAX_SPRITESHEETS);
    ng_spritesheet* ssheet = &room->spritesheets.data[room->spritesheets.count++];
    _ng_read_spritesheet(j_spritesheet_obj, ssheet);

    // load texture
    ng_load_ktx(arena, packs, cstr_format("%.*s%d-hd.ktxbz", (int)sheet.size, sheet.data, i), ssheet->image);
  }

  room->name = ng_dict_str(j_room_obj, "name");
  ng_value_t *j_background = ng_dict_get(j_room_obj, "background");
  _ng_read_images(room, j_background, &room->background);
  ng_string_t room_size = ng_dict_str(j_room_obj, "room_size");
  if (!room_size.size)
    return 0;
  room->room_size = _ng_parse_vec(room_size);

  // layers
  ng_array_t *j_layers = ng_dict_arr(j_room_obj, "layers");
  for (size_t i = 0; i < ng_arr_count(j_layers); i++) {
    ng_dictionary_t *j_layer = ng_arr_dict(j_layers, i);
    ng_layer layer = {0};
    vec_init(&layer.images, "images");
    _ng_read_layer(room, j_layer, &layer);
    room->layers[layer.zsort + 5] = layer;
  }
  int w = 0; 
  int h = 0;
  for(int i=0; i<room->background.length; i++) {
    w += room->background.data[i]->sourceSize.x;
    if(i == 0) {
      h += room->background.data[i]->sourceSize.y;
    }
  }
  room->room_source_size = (ng_ivec2) {w, h};

  // objects
  ng_array_t *j_objects = ng_dict_arr(j_room_obj, "objects");
  uint32_t objs_count = ng_arr_count(j_objects);
  NG_ASSERT(objs_count<MAX_OBJECTS);
  for (uint32_t i = 0; i < objs_count; i++) {
    ng_dictionary_t *j_object = ng_arr_dict(j_objects, i);
    const int layer = ng_dict_int(j_object, "layer") + 5;
    NG_ASSERT(layer>=0 && layer<MAX_LAYERS);
    ng_object* pObj = &room->objects.data[i];
    _ng_object_read(room, packs, pObj, j_object);
    uint32_t layer_obj_count = room->layers[layer].obj_ids.count;
    NG_ASSERT(layer_obj_count<MAX_OBJECTS_BY_LAYER);
    pObj->index = i;
    room->layers[layer].obj_ids.data[layer_obj_count].index = i;
    room->layers[layer].obj_ids.count++;
  }
  room->objects.count = objs_count;

  for (int i = 0; i < MAX_LAYERS; i++) {
    qsort(room->layers[i].obj_ids.data, room->layers[i].obj_ids.count, sizeof(ng_object_id), sort_object);
  }
  return room;
}
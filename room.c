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

// static void ng_load_ktx_data(ng_pack_data data, const char *label, sg_image image) {
//   /* the file data has been fetched, since we provided a big-enough
//   buffer we can be sure that all data has been loaded here
//   */
//   const uint8_t ktx1Identifier[12] = {0xAB, 0x4B, 0x54, 0x58, 0x20, 0x31,
//                                 0x31, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};
//   int size = 0;
//   char *ptr = (char *)(data.data);
//   if (strncmp((char *)ktx1Identifier, ptr, 12)) {
//     ptr = stbi_zlib_decode_noheader_malloc(ptr + 2, (int)(data.size), &size);
//   } else {
//     size = (int)data.size;
//   }
//   struct KTXTextureHeader *header = (struct KTXTextureHeader *)ptr;
//   ptr = (char *)ptr + sizeof(struct KTXTextureHeader);
//   bool isKTX1 =
//       strncmp((char *)ktx1Identifier, (char *)header->identifier, 12) == 0;
//   if (isKTX1) {
//     assert(header->glInternalFormat == 0x8E8C);
//     size_t kvBytesRead = 0;
//     while (kvBytesRead < header->bytesOfKeyValueData) {
//       uint32_t kvCount = *(uint32_t *)ptr;
//       ptr += 4;
//       // Align to 4 bytes boundary.
//       if (kvCount & 0x03)
//         kvCount = (kvCount + 0x04) & (uint8_t)~0x03;
//       ptr += kvCount;
//     }

//     sg_image_data img_data;
//     for (uint32_t mip_index = 0; mip_index < header->numberOfMipmapLevels;
//          mip_index++) {
//       // The first four bytes of each mipmap level holds the size of the level
//       // image data.
//       uint32_t levelSizeInBytes = *(uint32_t *)ptr;
//       ptr += 4;
//       // But this size must also align to a four byte boundary.
//       if (levelSizeInBytes & 0x03)
//         levelSizeInBytes = (levelSizeInBytes + 0x04) & 0x03;

//       img_data.subimage[0][mip_index] =
//           (sg_range){.ptr = ptr, .size = (size_t)(levelSizeInBytes)};
//       ptr += levelSizeInBytes;
//     }

//     sg_init_image(image, &(sg_image_desc){
//                              .width = (int)(header->pixelWidth),
//                              .height = (int)(header->pixelHeight),
//                              .num_mipmaps = (int)(header->numberOfMipmapLevels),
//                              .pixel_format = SG_PIXELFORMAT_BC7_RGBA,
//                              .data = img_data,
//                              .label = label});
//   }
// }

// void ng_load_ktx(arena_t* arena, ng_packs *packs, const char *entry, sg_image image) {
//   ng_pack_data data = ng_packs_read(arena, packs, entry);
//   ng_load_ktx_data(data, entry, image);
// }

static void _ng_read_spritesheet(ng_dictionary_t *j_spritesheet, ng_spritesheet *spritesheet) {
//   spritesheet->image = sg_alloc_image();
//   spritesheet->smp = sg_alloc_sampler();
//   sg_init_sampler(spritesheet->smp,
//                   &(sg_sampler_desc){.min_filter = SG_FILTER_LINEAR,
//                                      .mag_filter = SG_FILTER_LINEAR});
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
    // image->image = spritesheet->image;
    // image->smp = spritesheet->smp;
    _ng_spritesheet_read_image(image, j_frame);
  }
}

ng_room* ng_room_read(arena_t *arena, ng_packs *packs, ng_string_t room_name) {
  ng_room *room = ARENA_ALLOC(arena, ng_room);
//   state.room.layers[5].valid = true;
//   state.room.layers[5].visible = true;
//   state.room.spritesheets.count = 0;;
//   vec_init(&state.room.background, "background");

  char name[64];
  sprintf(name, "%.*s.wimpy", (int)room_name.size, room_name.data);

  ng_value_t *j_room = ng_packs_read_dict(arena, packs, name);
  ng_dictionary_t *j_room_obj = ng_dict(j_room);

  // load sprite sheet
  ng_string_t sheet = ng_dict_str(j_room_obj, "sheet");
  for (int i = 0; i < 6; i++) {
    const char *spritesheet_name = cstr_format("%.*s%d-hd.json",  (int)sheet.size, sheet.data, i);
    ng_value_t *j_spritesheet = ng_packs_read_dict(arena, packs, spritesheet_name);
    if (!j_spritesheet)
      break;

    ng_dictionary_t *j_spritesheet_obj = ng_dict(j_spritesheet);
    // printf("%s\n", json_serialize_to_string_pretty(j_spritesheet));
    NG_ASSERT(room->spritesheets.count<MAX_SPRITESHEETS);
    ng_spritesheet* ssheet = &room->spritesheets.data[room->spritesheets.count++];
    _ng_read_spritesheet(j_spritesheet_obj, ssheet);

    // load texture
    //ng_load_ktx(packs, cstr_format("%s%d-hd.ktxbz", sheet, i), ssheet->image);
  }

//   state.room.name = json_object_get_string(jRoom, "name");
//   const JSON_Value *jBackground = json_object_get_value(jRoom, "background");
//   _ng_read_images(jBackground, &state.room.background);
//   const char *room_size = json_object_get_string(jRoom, "room_size");
//   if (room_size == NULL)
//     return NULL;
//   state.room.room_size = _ng_parse_vec(room_size);

//   // layers
//   const JSON_Array *jLayers = json_object_get_array(jRoom, "layers");
//   for (size_t i = 0; i < json_array_get_count(jLayers); i++) {
//     const JSON_Object *jLayer = json_array_get_object(jLayers, i);
//     ng_layer layer = {0};
//     vec_init(&layer.images, "images");
//     _ng_read_layer(jLayer, &layer);
//     state.room.layers[layer.zsort + 5] = layer;
//   }
//   int w = 0; 
//   int h = 0;
//   for(int i=0; i<state.room.background.length; i++) {
//     w += state.room.background.data[i]->sourceSize.x;
//     if(i == 0) {
//       h += state.room.background.data[i]->sourceSize.y;
//     }
//   }
//   state.room.room_source_size = (ng_ivec2) {w, h};

//   // objects
//   const JSON_Array *jObjects = json_object_get_array(jRoom, "objects");
//   size_t objs_count = json_array_get_count(jObjects);
//   NG_ASSERT(objs_count<MAX_OBJECTS);
//   for (size_t i = 0; i < objs_count; i++) {
//     const JSON_Object *jObject = json_array_get_object(jObjects, i);
//     const int layer = json_object_get_number(jObject, "layer") + 5;
//     NG_ASSERT(layer>=0 && layer<MAX_LAYERS);
//     ng_object* pObj = &state.room.objects.data[i];
//     _ng_object_read(packs, pObj, jObject);
//     size_t layer_obj_count = state.room.layers[layer].obj_ids.count;
//     NG_ASSERT(layer_obj_count<MAX_OBJECTS_BY_LAYER);
//     pObj->index = i;
//     state.room.layers[layer].obj_ids.data[layer_obj_count].index = i;
//     state.room.layers[layer].obj_ids.count++;
//   }
//   state.room.objects.count = objs_count;

//   for (int i = 0; i < MAX_LAYERS; i++) {
//     qsort(state.room.layers[i].obj_ids.data, state.room.layers[i].obj_ids.count, sizeof(ng_object_id), sort_object);
//   }
  // TODO: json_value_free(jRoomValue);
    // return &state.room;
}
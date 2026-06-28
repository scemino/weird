#define MAX_ANIMS               (254)
#define MAX_ANIMS_BY_OBJ        (32)
#define MAX_ROOMS               (300)

typedef struct ng_image_entry {
  char* key;
  sg_view  value;
} ng_image_entry;

static struct {
  ng_dictionary_t spritesheets;
  ng_image_entry* images;
} state_cache;

char* to_cstr(ng_string_t str);
ng_room* scene_get_room(void);
void ng_room_exit(arena_t *arena, ng_room* room);
void scene_set_room(ng_room* room);
static entity_t* scene_get_actor();

typedef struct ng_rooms {
  ng_room data[MAX_ROOMS];
  uint32_t count;
} ng_rooms;

static struct {
  ng_room* room;
  ng_id next_room_id;
  ng_rooms rooms;
} room_state = {0, {0x3d0900, 0x7fffffff, 0x3d0900}, {0}};

ng_id* ng_room_next_id(void) {
    return &room_state.next_room_id;
}

ng_room* ng_room_by_id(uint32_t id) {
  for (uint32_t i = 0; i < room_state.rooms.count; i++) {
    ng_dictionary_t* table = ng_dict(room_state.rooms.data[i].table);
    ng_value_t v_id = ng_dict_get(table, "_id");
    if(v_id.type == NGInteger && ng_int(v_id) == id) {
      return &room_state.rooms.data[i]; 
    }
  }
  return 0;
}

ng_room* ng_room_by_name(ng_string_t name) {
  for (uint32_t i = 0; i < room_state.rooms.count; i++) {
    ng_string_t key = room_state.rooms.data[i].key;
    if(key.size == name.size && !memcmp(key.data, name.data, name.size)) {
      return &room_state.rooms.data[i]; 
    }
  }
  return 0;
}

ng_room* ng_room_by_table(ng_value_t table) {
  for (uint32_t i = 0; i < room_state.rooms.count; i++) {
    if(ng_dict(room_state.rooms.data[i].table) == ng_dict(table)) {
      return &room_state.rooms.data[i]; 
    }
  }
  return 0;
}

static ng_point_t _ng_parse_vec(ng_string_t str) {
  if (!str.size)
    return (ng_point_t){0, 0};
  int x, y;
  sscanf(to_cstr(str), "(%d,%d)", &x, &y);
  return (ng_point_t){x, y};
}

static ng_rect _ng_parse_rect(ng_string_t str) {
  if (!str.size)
    return (ng_rect){0, 0, 0, 0};
  int x, y, w, h;
  sscanf(to_cstr(str), "((%d,%d),(%d,%d))", &x, &y, &w, &h);
  return (ng_rect){.pos = {x, y}, .size = {w, h}};
}

static void ng_load_ktx_data(ng_pack_data data, const char *label, sg_view view) {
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

      img_data.mip_levels[mip_index] = (sg_range){.ptr = ptr, .size = (size_t)(levelSizeInBytes)};
      ptr += levelSizeInBytes;
    }

    sg_image image = sg_alloc_image();
    sg_init_image(image, &(sg_image_desc){
      .width = (int)(header->pixelWidth),
      .height = (int)(header->pixelHeight),
      .num_mipmaps = (int)(header->numberOfMipmapLevels),
      .pixel_format = SG_PIXELFORMAT_BC7_RGBA,
      .data = img_data,
      .label = label});
    sg_init_view(view, &(sg_view_desc){
          .texture = { .image = image },
      });
  }
}

static void ng_load_png_data(ng_pack_data data, const char *label, sg_view view) {
  int x, y, comp;
  uint8_t* pixels = stbi_load_from_memory(data.data, data.size, &x, &y, &comp, 4);
  sg_image image = sg_alloc_image();
  sg_image_data img_data = {0};
  img_data.mip_levels[0].ptr = pixels;
  img_data.mip_levels[0].size = 4*x*y;
  sg_init_image(image, &(sg_image_desc){
    .width = x,
    .height = y,
    .pixel_format = SG_PIXELFORMAT_RGBA8,
    .data = img_data,
    .label = label});
  sg_init_view(view, &(sg_view_desc){
    .texture = { .image = image },
  });
  free(pixels);
}

void ng_load_ktx(arena_t* arena, const char *entry, sg_view view) {
  ng_pack_data data = ng_packs_read(entry);
  ng_load_ktx_data(data, entry, view);
}

static ng_point_t _ng_read_parallax(ng_dictionary_t *j_layer) {
  ng_value_t j_parallax = ng_dict_get(j_layer, "parallax");
  if (j_parallax.type == NGString) {
    return str_parse_point(ng_str(j_parallax));
  }

  float value = to_float(j_parallax);
  return (ng_point_t){value, value};
}

ng_image *room_image(arena_t *arena, ng_string_t name) {
  char* ss_image_name = cstr_format("%.*s-hd.ktxbz", (int)name.size, name.data);
  ng_image_entry* entry = stbds_shgetp_null(state_cache.images, ss_image_name);
  sg_view view = sg_alloc_view();
  if(!entry) {
    ng_load_ktx(arena, ss_image_name, view);
    stbds_shput(state_cache.images, ss_image_name, view);
  } else {
    view = entry->value;
  }
  sg_image view_img =  sg_query_view_image(view);
  sg_image_desc view_img_desc = sg_query_image_desc(view_img);
  
  ng_rect frame = (ng_rect){.pos = {0,0}, .size = {view_img_desc.width, view_img_desc.height}};
  ng_spritesheet_image* img = ARENA_ALLOC(arena, ng_spritesheet_image);
  *img = (ng_spritesheet_image){
    .name = name,
    .frame = frame,
    .spriteSourceSize = frame,
    .sourceSize = frame.size
  };
  ng_image* image = ARENA_ALLOC(arena, ng_image);
  image->ss_img = img;
  image->view = view;
  return image;
}

ng_image *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name) {
  if(name.size == 0)
    return 0;

  // TODO: put in cache the spritesheets already loaded
  for (int n = 0; n < 9; n++) {
    const char *spritesheet_name = cstr_format("%.*s%d-hd.json", (int)sheet.size, sheet.data, n);
    // check in cache first
    ng_spritesheet* spritesheet = ng_ptr(ng_dict_get(&state_cache.spritesheets, spritesheet_name));
    if(!spritesheet) {
      // not in cache, load it
      ng_value_t j_spritesheet = ng_packs_read_dict(spritesheet_name);
      if(j_spritesheet.type == NGNull) continue;
      ng_dictionary_t *j_spritesheet_obj = ng_dict(j_spritesheet);
      spritesheet = ng_read_spritesheet(j_spritesheet_obj);
      ng_dict_set(state_vm.vm->arena, &state_cache.spritesheets, (char*)spritesheet_name, ng_pointer(spritesheet));
    }
    
    // TODO: check settings to use the correct quality: sd, hd, 4k
    char* ss_image_name = cstr_format("%.*s%d-hd.ktxbz", (int)sheet.size, sheet.data, n);
    ng_image_entry* entry = stbds_shgetp_null(state_cache.images, ss_image_name);
    if(!entry) {
      ng_pack_data data = ng_packs_read(ss_image_name);
      if(data.size) {
        ng_load_ktx_data(data, ss_image_name, spritesheet->view);
      } else {
        ss_image_name = cstr_format("%.*s%d-hd.png", (int)sheet.size, sheet.data, n);
        ng_pack_data data = ng_packs_read(ss_image_name);
        if(data.size) {
          ng_load_png_data(data, ss_image_name, spritesheet->view);
        }
      }
      stbds_shput(state_cache.images, ss_image_name, spritesheet->view);
    } else {
      spritesheet->view = entry->value;
    }

    for (uint16_t i = 0; i < spritesheet->images.count; i++) {
      if (ng_str_eq(spritesheet->images.data[i].name, name)) {
        ng_spritesheet_image* img = &spritesheet->images.data[i];
        ng_image* image = ARENA_ALLOC(arena, ng_image);
        image->ss_img = img;
        image->view = spritesheet->view;
        return image;
      }
    }
  }
  return 0;
}

void _ng_image_add(ng_image **image1, ng_image *image2) {
  if(!(*image1)) {
    *image1 = image2;
    return;
  }
  ng_image *current = *image1;
  while(current->next) {
    current = current->next;
  }
  current->next = image2;
}

void ng_room_create_images(arena_t *arena, ng_room *room) {
  ng_array_t *j_layers = ng_dict_arr(ng_dict(room->j_room), "layers");

  for (size_t i = 0; i < MAX_LAYERS; i++) {
    room->layer_parallax[i] = (ng_point_t){1.0f, 1.0f};
  }
  
  // create images for layers
  for (uint32_t i = 0; i < ng_arr_count(j_layers); i++) {
    ng_value_t j_layer = ng_arr_v(j_layers, i);
    ng_string_t layer_name = ng_dict_str(ng_dict(j_layer), "name");
    ng_string_t layer_fit = ng_dict_str(ng_dict(j_layer), "fit");
    int zsort = ng_dict_int(ng_dict(j_layer), "zsort");
    room->layer_fit[zsort+5] = str_cequals(layer_fit, "x") ? FIT_X : FIT_NONE;
    ng_value_t j_offset = ng_dict_get(ng_dict(j_layer), "offset");
    if(j_offset.type != NGNull) {
      room->layer_offset[zsort+5] = str_parse_point(ng_str(j_offset));
    }
    room->layer_hidden[zsort+5] = ng_dict_int(ng_dict(j_layer), "hidden");
    if(ng_dict_get(ng_dict(j_layer), "parallax").type != NGNull) {
      room->layer_parallax[zsort+5] = _ng_read_parallax(ng_dict(j_layer));
    }
    ng_image *layer_image = room_get_image(arena, room->sheet, layer_name);
    if(!layer_image)
      continue;
    _ng_image_add(&room->layer_images[zsort+5], layer_image);
  }
  
  // create main layer
  room->layer_images[5] = room_get_image(arena, room->sheet, room->background1);
  if(room->background2.size) {
    _ng_image_add(&room->layer_images[5], room_get_image(arena, room->sheet, room->background2));
  }
  int w = 0; 
  int h = 0;
  ng_image *img = room->layer_images[5];
  while(img) {
    w += img->ss_img->sourceSize.x;
    h = MAX(h, img->ss_img->sourceSize.y);
    img = img->next;
  }
  room->room_source_size = (ng_point_t){w, h};
}

typedef struct sort_entity_t {
  entity_t* e;
  uint32_t index;
} sort_entity_t;

static int _sort_objects(const void* a, const void* b) {
  sort_entity_t* e1 = (sort_entity_t*)a;
  sort_entity_t* e2 = (sort_entity_t*)b;

  if(e1->e->layer == e2->e->layer) {
    if(e1->e->zsort == e2->e->zsort) {
      return e1->index - e2->index;
    }
    return (e2->e->zsort - e1->e->zsort);
  }
  return (e2->e->layer - e1->e->layer);
}

static ng_point_t ng_use_pos(entity_t* e) {
  if(e->type != ENTITY_TYPE_ACTOR) {
    float x = e->pos.x + e->use_pos.x + e->offset.x;
    float y = e->pos.y + e->use_pos.y + e->offset.y;
    return (ng_point_t){x, y};
  }
  NG_ASSERT(0 && "use_pos not supported for type ENTITY_TYPE_ACTOR");
  return (ng_point_t){0, 0};
}

void ng_room_create_objects(arena_t *arena, ng_room *room) {
  ng_dictionary_t* j_room_obj = ng_dict(room->j_room);
  if(!j_room_obj)
    return;

  ng_array_t *j_objects = ng_dict_arr(j_room_obj, "objects");
  uint32_t objs_count = ng_arr_count(j_objects);
  for (uint32_t i = 0; i < objs_count; i++) {
    ng_dictionary_t *j_object = ng_arr_dict(j_objects, i);
    int layer = ng_dict_int(j_object, "layer") + 5;
    NG_ASSERT(layer>=0 && layer<MAX_LAYERS);
    ng_string_t key = ng_dict_str(j_object, "name");
    ng_value_t j_entt = ng_arr_v(j_objects, i);
    ng_value_t obj_table = ng_dict_get(ng_dict(room->table), to_cstr(key));
    if(obj_table.type == NGNull) {
      obj_table = ng_dictionary(arena);
      ng_dict_set(arena, ng_dict(room->table), to_cstr(key), obj_table);
    }
    entity_t *obj = ntt_new_from_table(key, obj_table, room->sheet);
    obj->j_dict = j_entt;
    ng_dict_set(state_vm.vm->arena, ng_dict(obj_table), "_id", ng_integer(obj->id));

    ntt_set_room(obj, room);
    ng_dict_set(arena, ng_dict(obj_table), "_key", ng_string(arena, key.data, key.size));

    obj->zsort = ng_dict_int(ng_dict(j_entt), "zsort");

    ng_string_t tmp_key = ng_dict_str(ng_dict(obj_table), "_key");
    ng_log("Creating object 0x%x %.*s (%.*s) in layer %d\n", obj->id, (int)key.size, key.data, (int)tmp_key.size, tmp_key.data, layer);

    obj->type = ENTITY_TYPE_OBJECT;
    if(ng_int(ng_dict_get(j_object, "prop"))) {
      obj->type = ENTITY_TYPE_PROP;
    } else if(ng_int(ng_dict_get(j_object, "spot"))) {
      obj->type = ENTITY_TYPE_SPOT;
      ng_point_t use_pos = ng_use_pos(obj);
      ng_dict_set(arena, ng_dict(obj_table), "point", ng_point(use_pos.x, use_pos.y));
    } else if(ng_int(ng_dict_get(j_object, "trigger"))) {
      obj->type = ENTITY_TYPE_TRIGGER;
    } else if(ng_int(ng_dict_get(j_object, "emitter"))) {
      obj->type = ENTITY_TYPE_EMITTER;
    }

    NG_ASSERT(room->layer_entities.count<MAX_OBJECTS_BY_LAYER);
    room->layer_entities.data[room->layer_entities.count++] = obj;
    obj->layer = layer;
  }
}

ng_room* ng_room_read(arena_t *arena, ng_string_t room_name) {
  NG_ASSERT(room_state.rooms.count < MAX_ROOMS);
  ng_room *room = &room_state.rooms.data[room_state.rooms.count++];
  room->key = room_name;
  room->sheet = room_name;
  room_state.room = room;

  if(room_name.size == 4 && !strncmp((char*)room_name.data, "Void", 4))
    return room;

  char name[64];
  snprintf(name, sizeof(name), "%.*s.wimpy", (int)room_name.size, room_name.data);

  ng_value_t j_room = ng_packs_read_dict(name);
  if(j_room.type == NGNull) {
    j_room = ng_packs_read_dict(name);
  }
  room->j_room = j_room;
  ng_dictionary_t *j_room_obj = ng_dict(j_room);

  room->name = ng_dict_str(j_room_obj, "name");
  ng_value_t j_background = ng_dict_get(j_room_obj, "background");
  if (j_background.type == NGArray) {
    ng_array_t *j_background_arr = ng_arr(j_background);
    uint32_t count = ng_arr_count(j_background_arr);
    if(count == 1) {
      room->background1 = ng_arr_str(j_background_arr, 0);
    } else if(count == 2) {
      room->background1 = ng_arr_str(j_background_arr, 0);
      room->background2 = ng_arr_str(j_background_arr, 1);
    } else {
      NG_ASSERT(0 && "unsupported background count");
    }
  } else {
    room->background1 = ng_str(j_background);
  }
  ng_string_t room_size = ng_dict_str(j_room_obj, "room_size");
  if (!room_size.size)
    return room;
  room->room_size = _ng_parse_vec(room_size);
  room->room_bounds = _ng_parse_rect(ng_dict_str(j_room_obj, "room_bounds"));

  // TODO: objects
  return room;
}

void ng_entity_enter_room(entity_t* e) {
  if (e->type == ENTITY_TYPE_SPOT)
    return;

  if(e->type == ENTITY_TYPE_ACTOR) {
    vm_run_with_args2("_receiveEnterActor", state_vm.vm->root_table, e->table, 0);
  } else {
    vm_run_with_args2("_receiveEnterObject", state_vm.vm->root_table, e->table, 0);
  }
  if(e->type != ENTITY_TYPE_TRIGGER) {
    // TODO: play default state animation
  }
}

void ng_room_enter(arena_t *arena, ng_room* room) {
  ng_room* current_room = scene_get_room();
  if(current_room == room)
    return;

  state.hover_entity = 0;

  if(current_room) {
    ng_room_exit(arena, current_room);
  }

  if(scene_get_actor()) {
    // TODO: reset_animation(scene_state.actor);
  }

  // TODO: stop motors

  scene_set_room(room);

  // sets delegate for each object in the room table if not already defined
  ng_dictionary_t* room_table = ng_dict(room->table);
  ng_dict_iter_t iter = ng_dict_iter(room_table);
  const char* key;
  while ((key = ng_dict_next(&iter))) {
      ng_value_t val = ng_dict_get(room_table, key);
      if(val.type == NGDictionary) {
        ng_dictionary_t* obj_table = ng_dict(val);
        ng_value_t delegate = obj_table->delegate_table;
        if(delegate.type == NGNull) {
          obj_table->delegate_table = room->table;
        }
      }
  }

  // TODO: remove all triggers
  ng_room_create_images(arena, room);
  // TODO: build walkboxgraph

  // for each actor: set room pos + reset animation

  // call receiveEnterRoom(1)
  ng_log("Entering room stage 1\n");
  vm_run_with_args2("_receiveEnterRoom", room->table, room->table, ng_integer(1), 0);

  gfx_state.camera_pos = (ng_point_t){ room->room_size.x * .5f, room->room_size.y * .5f };

  // create images for all objects
  for (uint32_t i = 0; i < room->layer_entities.count; i++) {
    ng_log("Creating images for entity %.*s 0x%x\n", (int)room->layer_entities.data[i]->key.size, room->layer_entities.data[i]->key.data, room->layer_entities.data[i]->id);
    // dump(room->layer_entities[layer].data[i]->table);
    // ng_log("\n");
    ntt_create_images(arena, room->layer_entities.data[i]);
  }

  for (uint32_t i = 0; i < room->layer_entities.count; i++) {
    ng_entity_enter_room(room->layer_entities.data[i]);
  }

  ng_log("Entering room stage 2\n");
  vm_run_with_args2("_receiveEnterRoom", room->table, room->table, ng_integer(2), 0);

  // TODO: create images for all actors
  for (uint32_t layer = 0; layer < MAX_LAYERS; layer++) {
    for (uint32_t i = 0; i < room->layer_entities.count; i++) {
      ng_log("Creating images for entity %.*s 0x%x\n", (int)room->layer_entities.data[i]->key.size, room->layer_entities.data[i]->key.data, room->layer_entities.data[i]->id);
      // dump(room->layer_entities.data[i]->table);
      // ng_log("\n");
      ntt_create_sprite(room->layer_entities.data[i]);
    }
  }

  // for (uint32_t layer = 0; layer < MAX_LAYERS; layer++) {
  //   for (uint32_t i = 0; i < room->layer_entities[layer].count; i++) {
  //         ng_entity_enter_room(room->layer_entities[layer].data[i]);
  //   }
  // }

  // TODO: actors
  vm_run_with_args2("_receiveEnterRoom", room->table, room->table, ng_integer(3), 0);
  
  // TODO: ...
}

void stop_local_threads() {
  for (uint32_t i = 0; i < state_vm.vm->threads.count; i++) {
    dink_thread_t* t = &state_vm.vm->threads.data[i];
    if(!t->global) {
      t->dying = 1;
    }
  }
}

void ng_room_exit(arena_t *arena, ng_room* room) {
  // stop local threads
  stop_local_threads();
  
  // release images
  for (size_t i = 0; i < MAX_LAYERS; i++) {
    room->layer_images[i] = 0;
  }

  // call receiveExitRoom(1)
  dink_thread_t* thread = vm_new_thread();
  dink_func_closure_t * func =_vm_find_table_func(thread, "_receiveExitRoom");
  thread->state = RUNNING;
  func->pc = 0;
  func->table = room->table;
  ng_log("Exiting room stage 1\n");
  func->locals.data[1] = room->table;
  func->locals.data[2] = ng_integer(1);
  vm_run_function(arena, thread, func);

  // for all objects:
  // - stop emitter if any
  // - detach from layer
  // - release images
  // - exit room
  for (uint32_t i = 0; i < room->layer_entities.count; i++) {
    entity_t* e = room->layer_entities.data[i];
    if (e->type == ENTITY_TYPE_ACTOR) continue;
    dink_func_closure_t * func =_vm_find_table_func(thread, "_receiveExitObject");
    thread->state = RUNNING;
    func->pc = 0;
    func->table = room->table;
    func->locals.data[1] = e->table;
    vm_run_function(arena, thread, func);

    if(e->temporary) {
      e->deleted = 1;
    }
  }
  
  
  // for all actors:
  // - detach from layer
  // - stop walking
  // - exit room
  for (uint32_t i = 0; i < room->layer_entities.count; i++) {
    entity_t* e = room->layer_entities.data[i];
    if (e->type != ENTITY_TYPE_ACTOR) continue;
    dink_func_closure_t * func =_vm_find_table_func(thread, "_receiveExitActor");
    thread->state = RUNNING;
    func->pc = 0;
    func->table = room->table;
    func->locals.data[1] = e->table;
    vm_run_function(arena, thread, func);

    if(e->temporary) {
      e->deleted = 1;
    }
  }

  // call receiveExitRoom(2)
  func =_vm_find_table_func(thread, "_receiveExitRoom");
  thread->state = RUNNING;
  func->pc = 0;
  func->table = room->table;
  ng_log("Exiting room stage 2\n");
  func->locals.data[1] = room->table;
  func->locals.data[2] = ng_integer(2);
  vm_run_function(arena, thread, func);

  // clean rendering list
  // etc.
}

void _ng_room_add_to_render_list(ng_image* image) {
  ng_image* render_list = room_state.room->render_list;
  if(!render_list) {
    room_state.room->render_list = image;
    return;
  }
  ng_image* curr = render_list;
  while(curr->next) {
    curr = curr->next;
  }
  curr->next = image;
}

void img_update(ng_game_image* img, float elapsed_s) {
  if(img->frozen) return;
    if(img->alpha_motor.enabled) {
        ng_motor_update(&img->alpha_motor, elapsed_s);
        img->color.a = img->alpha_motor.float_value;
    }
    if(img->pos_motor.enabled) {
        ng_motor_update(&img->pos_motor, elapsed_s);
        img->pos = img->pos_motor.point_value;
    }
}

void ng_entity_update(entity_t* entity, float elapsed_s) {
  if(entity->sprite && entity->sprite->type == IMG_SPINE && sspine_instance_valid(entity->sprite->spine.instance)) {
    sspine_update_instance(entity->sprite->spine.instance, elapsed_s);
  }
}

void ng_room_update(ng_room* room, float elapsed_s) {
  if(!room)
    return;
  for (uint32_t i = 0; i < room->layer_entities.count; i++) {
    entity_t* entity = room->layer_entities.data[i];
    if(entity->sprite && !entity->deleted) {
      img_update(entity->sprite, elapsed_s);
    }
    if(entity->offset_motor.enabled) {
      ng_motor_update(&entity->offset_motor, elapsed_s);
      entity->offset = entity->offset_motor.point_value;
    }
    ng_entity_update(entity, elapsed_s);
  }
}

void ng_room_render(ng_room* room, ng_point_t camera_pos) {
  if(!room)
    return;

  sfons_set_flags(font_state.fons, SFONS_ZERO_TOPLEFT);

  float aw = room->room_source_size.x;
  float ah = room->room_source_size.y;
  float dh = room->room_size.y > 0.f ? room->room_size.y : 1.f;
  float hd_scale = ah / dh;

  sgl_matrix_mode_projection();
  sgl_load_identity();
  sgl_ortho(0.0f, aw, ah, 0.0f, -1.0f, +1.0f);

  sgl_matrix_mode_modelview();
  sgl_load_identity();

  float cam_tl_x = camera_pos.x * hd_scale - aw * 0.5f;
  float cam_tl_y = (ah - camera_pos.y * hd_scale) - ah * 0.5f;

  float zoom = gfx_state.zoom_motor.float_value <= 0.f ? 1.0f : gfx_state.zoom_motor.float_value;
  sgl_scale(zoom, zoom, 1.0f);

  sgl_translate(-cam_tl_x, -cam_tl_y, 0);

  // sort objects
  sort_entity_t* nodes = malloc(sizeof(sort_entity_t)*room->layer_entities.count);
  NG_ASSERT(nodes);
  for (uint32_t i = 0; i < room->layer_entities.count; i++) {
    entity_t* e = room->layer_entities.data[i];
    nodes[i].e = e;
    nodes[i].index = i;
  }
  qsort(nodes, room->layer_entities.count, sizeof(nodes[0]), _sort_objects);

  for (int32_t layer = MAX_LAYERS-1; layer >= 0; layer--) {
    sgl_layer(layer);
    if(room->layer_hidden[layer]) continue;

    ng_point_t px = room->layer_parallax[layer];

    float px_off_x = cam_tl_x * (1.f - px.x);
    float px_off_y = cam_tl_y * (1.f - px.y);

    ng_point_t auth_off = room->layer_offset[layer];
    float auth_off_x =  auth_off.x * hd_scale;
    float auth_off_y = -auth_off.y * hd_scale;

    sgl_push_matrix();
    sgl_translate(px_off_x + auth_off_x, px_off_y + auth_off_y, 0);

    // draw layer
    ng_image* layer_image = room->layer_images[layer];
    if(layer_image) {
      float tile_origin_x = 0.f;
      do {
        ng_spritesheet_image* ss = layer_image->ss_img;
        float sw = ss->sourceSize.x;
        float sh = ss->sourceSize.y;
        // fit:"x": stretch the layer to the full width.
        float scale_x = (room->layer_fit[layer] == FIT_X && sw > 1.f) ? (aw / sw) : 1.0f;
        float cx = tile_origin_x * scale_x + sw * scale_x * 0.5f;
        float cy = ah - sh * 0.5f;
        sgl_push_matrix();
        sgl_translate(cx, cy, 0);
        if(scale_x != 1.0f) sgl_scale(scale_x, 1.0f, 1.0f);
        gfx_draw_sprite(layer_image, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
        sgl_pop_matrix();
        tile_origin_x += sw;
        layer_image = layer_image->next;
      } while(layer_image);
    }

    // draw objects
    for (uint32_t i = 0; i < room->layer_entities.count; i++) {
      entity_t* entity = nodes[i].e;
      if(entity->layer != layer || entity->hidden || entity->deleted) continue;
      ng_game_image* image = entity->sprite;
      if(image) {
        float art_x = (entity->pos.x + entity->offset.x) * hd_scale;
        float art_y = ah - (entity->pos.y + entity->offset.y) * hd_scale;
        sgl_push_matrix();
        sgl_translate(art_x, art_y, 0);
        float sx = entity->scale.x ? entity->scale.x : 1.0f;
        float sy = entity->scale.y ? entity->scale.y : 1.0f;
        sgl_scale(sx, sy, 1.0f);
        gfx_draw_image(image, layer);
        if(image->type == IMG_SPINE) {
          if(sspine_instance_valid(image->spine.instance)) {
            color_t color = image->color;
            sspine_set_color(image->spine.instance, (sg_color){color.r, color.g, color.b, color.a});
            sspine_set_scale(image->spine.instance, (sspine_vec2){sx, sy});
            sspine_set_position(image->spine.instance, (sspine_vec2){art_x, art_y});
            sspine_draw_instance_in_layer(image->spine.instance, layer);
          }
        }
        sgl_pop_matrix();
      }
    }

    sgl_pop_matrix();
  }
  free(nodes);
}

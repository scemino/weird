static ng_image *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name);
static ng_room* scene_get_room(void);
static void ng_load_ktx(arena_t* arena, const char *entry, sg_view view);
static ng_point_t rect_center(ng_rect rect);
static ng_point_t img_size(ng_game_image* img);
static void scene_detach_image(ng_game_image* image);
static void ntt_load_spine(arena_t* arena, ng_string_t spine_file, entity_t* entity);
static void vm_run_with_args2(char* name, ...);

static entity_t *ntt_new_from_table(ng_string_t key, ng_value_t table, ng_string_t sheet) {
    NG_ASSERT(state->entities.count < MAX_ENTITIES);
    entity_t *entity = &state->entities.data[state->entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(state->entities.object_id.next_id < state->entities.object_id.end);
    entity->id = state->entities.object_id.next_id;
    entity->table = table;
    entity->key = key;
    entity->layer = ng_dict_int(ng_dict(table), "layer");
    entity->sheet = sheet;
    state->entities.object_id.next_id++;
    return entity;
}

static void ntt_create_sprite(entity_t* entity) {
    if(entity->spine) {
        if(entity->costume_name.size > 0) {
            ntt_load_spine(state->arena, entity->costume_name, entity);
            // TODO: vm_run_with_args2("receiveCreatedSpine", entity->table, 0);
        }
    }
    // TODO:
}

static void ntt_play_stand(entity_t* entity, uint32_t dir, uint8_t force) {
    // TODO:
}

static void ntt_stop_all_motors(entity_t* entity) {
    entity->alpha_motor.enabled = 0;
    entity->rotate_motor.enabled = 0;
    entity->scale_motor.enabled = 0;
    entity->offset_motor.enabled = 0;
}

static uint8_t ntt_is_in_current_room(entity_t* entity) {
    ng_room* current_room = scene_get_room();
    return entity->room && entity->room == current_room;
}

static void ntt_set_costume(entity_t* entity, ng_string_t filename, uint8_t spine) {
    if(filename.size > 0) {
        ntt_stop_all_motors(entity);
        entity->offset = (ng_point_t){0, 0};
        
        if(!spine) {
            entity->spine = 0;
            entity->is_animated_sprite = 1;

            str_find_result_t res = str_find(filename, ':');
            if(res.found) {
                entity->costume_name = (ng_string_t){filename.data, res.index};
                entity->costume_sheet = (ng_string_t){filename.data+res.index, filename.size - res.index};
                entity->sprite = 0;
            } else {
                entity->costume_name = filename;
                entity->costume_sheet = (ng_string_t){0, 0};
                entity->sprite = 0;
            }
        } else {
            entity->spine = 1;
            entity->is_animated_sprite = 0;
            entity->costume_name = filename;
            entity->costume_sheet = (ng_string_t){0, 0};
        }

        entity->render_offset = (ng_point_t){0, 0};
        entity->spine_skin = (ng_string_t){0, 0};

        if(ntt_is_in_current_room(entity) || entity->screen_space) {
            ntt_create_sprite(entity);
        }
    } else {
        entity->costume_name = (ng_string_t){0, 0};
        entity->costume_sheet = (ng_string_t){0, 0};
        entity->spine_skin = (ng_string_t){0, 0};
        entity->sprite = 0;
        ntt_stop_all_motors(entity);
        ntt_play_stand(entity, 0, 1);
    }
}

static entity_t *ntt_new_with_anim(ng_string_t key, ng_string_t filename, uint8_t spine) {
    NG_ASSERT(state->entities.count < MAX_ENTITIES);
    entity_t *entity = &state->entities.data[state->entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(state->entities.actor_id.next_id < state->entities.actor_id.end);
    entity->id = state->entities.actor_id.next_id;
    entity->key = key;
    state->entities.actor_id.next_id++;
    ntt_set_costume(entity, filename, spine);
    return entity;
}

static entity_t *ntt_new_with_text(arena_t* arena, ng_font* font, ng_string_t text, uint32_t flags) {
    NG_ASSERT(state->entities.count < MAX_ENTITIES);
    entity_t *entity = &state->entities.data[state->entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(state->entities.actor_id.next_id < state->entities.actor_id.end);
    entity->id = state->entities.actor_id.next_id;
    uint8_t* buf = ARENA_ALLOC_ARRAY(arena, uint8_t, 64);
    snprintf((char*)buf, 64, "text-%u", entity->id);
    entity->key = NG_STRING((char*)buf);
    ng_game_image* game_image = ARENA_ALLOC(arena, ng_game_image);
    game_image->type = IMG_TEXT;
    game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
    game_image->text = font_text(arena, font, translate_text(arena, text), flags);
    game_image->origin = (ng_point_t){ game_image->text->bounds_w * 0.5f, game_image->text->bounds_h * 0.5f };
    entity->sprite = game_image;
    entity->type = ENTITY_TYPE_OBJECT;
    state->entities.actor_id.next_id++;
    entity->table = ng_dictionary(arena);
    ng_dict_set(arena, ng_dict(entity->table), "_id", ng_integer(entity->id));
    ng_dict_set(arena, ng_dict(entity->table), "_key", ng_string(arena, entity->key.data, entity->key.size));
    ng_dict_set(arena, ng_dict(entity->table), "_type", ng_integer((int)entity->type));
    return entity;
}

static void ntt_set_room(entity_t* entity, ng_room* room) {
    if(entity->room == room) 
        return;
    if(room) {
        entity->room = room;
        entity->room_id = room->id;
    } else {
        entity->room = 0;
        entity->room_id = 0;
    }
}

static entity_t* ntt_from_id(uint32_t id) {
    if((id >= state->entities.object_id.start && id < state->entities.object_id.next_id) || (id >= state->entities.actor_id.start && id < state->entities.actor_id.next_id)) {
        for (uint32_t i = 0; i < state->entities.count; i++) {
            if(state->entities.data[i].id == id) {
                return &state->entities.data[i];
            }
        }
    }
    NG_ASSERT(0 && "Invalid entity id");
    return 0;
}

static void ntt_load_spine(arena_t* arena, ng_string_t spine_file, entity_t* entity) {
  entity->spine = 1;
  str_find_result_t res = str_find(spine_file, ':');
  ng_string_t skin_name = {0};
  if (res.found) {
    skin_name = (ng_string_t){spine_file.data+res.index, spine_file.size - res.index};
    spine_file = (ng_string_t){spine_file.data, res.index - 1};
  }
  const char *atlas = cstr_format("%.*s-hd.atlas", spine_file.size, spine_file.data);
  ng_pack_data atlas_data = ng_packs_read(atlas);

  // create atlas from file data
  entity->sprite = ARENA_ALLOC(arena, ng_game_image);
  entity->sprite->type = IMG_SPINE;
  entity->sprite->spine.atlas = sspine_make_atlas(&(sspine_atlas_desc){
      .data = (sspine_range){atlas_data.data, atlas_data.size},
  });
  entity->sprite->color = (color_t){1.f, 1.f, 1.f, 1.f};
  NG_ASSERT(sspine_atlas_valid(entity->sprite->spine.atlas));
  // create a skeleton object, the skeleton data might be either JSON or binary
  const char *skel_json = cstr_format("%.*s.anim", spine_file.size, spine_file.data);
  ng_pack_data skel_json_data = ng_packs_read(skel_json);
  entity->sprite->spine.skeleton = sspine_make_skeleton(&(sspine_skeleton_desc){
      .atlas = entity->sprite->spine.atlas,
      .json_data = (char*)skel_json_data.data,
  });
  NG_ASSERT(sspine_skeleton_valid(entity->sprite->spine.skeleton));

  // create a skeleton instance
  entity->sprite->spine.instance = sspine_make_instance(&(sspine_instance_desc){
      .skeleton = entity->sprite->spine.skeleton,
  });
  NG_ASSERT(sspine_instance_valid(entity->sprite->spine.instance));

  if (skin_name.size) {
    sspine_skin skin = sspine_skin_by_name(entity->sprite->spine.skeleton, to_cstr(skin_name));
    sspine_set_skin(entity->sprite->spine.instance, skin);
  }

  // load atlas images
  const int num_images = sspine_num_images(entity->sprite->spine.atlas);
  for (int img_index = 0; img_index < num_images; img_index++) {
    const sspine_image img = sspine_image_by_index(entity->sprite->spine.atlas, img_index);
    sspine_image_info img_info = sspine_get_image_info(img);
    NG_ASSERT(img_info.valid);
    NG_ASSERT(!img_info.filename.truncated);

    const char *path = cstr_n(img_info.filename.cstr, strlen(img_info.filename.cstr) - 4);
    ng_load_ktx(arena, cstr_format("%s.ktxbz", path), img_info.sgview);
    sg_init_sampler(img_info.sgsampler,
        &(sg_sampler_desc){
            .min_filter = img_info.min_filter,
            .mag_filter = img_info.mag_filter,
            .mipmap_filter = img_info.mipmap_filter,
            .wrap_u = img_info.wrap_u,
            .wrap_v = img_info.wrap_v,
            .label = img_info.filename.cstr,
        });
  }

  // load 1st animation if any
    sspine_anim anim = sspine_anim_by_index(entity->sprite->spine.skeleton, 0);
    if (sspine_anim_valid(anim)) {
        sspine_set_animation(entity->sprite->spine.instance, anim, 0, true);
    } else {
        printf("anim not found in spine\n");
    }
}

static void set_anim(arena_t* arena, entity_t* entity, ng_string_t anim) {
    if(!entity->sprite || entity->spine)
        return;
    if(anim.size == 0) {
        anim = NG_STRING("default");
    }
    ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), "animations");
    if(!ng_arr_count(j_animations)) {
        entity->sprite = 0;
        return;
    }
    for (uint32_t i = 0; i < ng_arr_count(j_animations); i++) {
        ng_dictionary_t *j_animation = ng_arr_dict(j_animations, i);
        ng_string_t name = ng_dict_str(j_animation, "name");
        if(str_equals(name, anim)) {
            ng_array_t *j_frames = ng_dict_arr(j_animation, "frames");
            if(ng_arr_count(j_frames)) {
                ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
                entity->sprite->image.image = room_get_image(arena, entity->sheet, j_frame);
                return;
            }    
        }
    }
    entity->sprite->image.image = 0;
}

static void set_anim_index(arena_t* arena, entity_t* entity, int anim) {
    if(!entity->sprite || entity->spine)
        return;
    ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), "animations");
    if(!ng_arr_count(j_animations)) {
        entity->sprite = 0;
        return;
    }
    ng_dictionary_t *j_animation = ng_arr_dict(j_animations, anim);
    ng_string_t name = ng_dict_str(j_animation, "name");

    if(name.size == 0) {
        name = NG_STRING("default");
    }

    ng_dict_set(arena, ng_dict(entity->table), "state", ng_string(arena, name.data, name.size));
    
    ng_array_t *j_frames = ng_dict_arr(j_animation, "frames");
    if(ng_arr_count(j_frames)) {
        ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
        entity->sprite->image.image = room_get_image(arena, entity->sheet, j_frame);
        return;
    }    
    entity->sprite->image.image = 0;
}

static ng_rect obj_hotspot(entity_t* entity) {
    // TODO: apply transformation: pos, scale, offset
    return entity->hotspot;
}

static ng_point_t obj_target_pos(entity_t* entity) {
    if(entity->type == ENTITY_TYPE_ACTOR || entity->type == ENTITY_TYPE_SPOT) {
        ng_rect rect = obj_hotspot(entity);
        return rect_center(rect);
    }
    // TODO:
    return (ng_point_t){entity->pos.x + entity->offset.x, entity->pos.y + entity->offset.y};
}

static void obj_attach_image(entity_t* entity, ng_game_image* image, uint32_t flags, ng_point_t offset) {
    for (int i = 0; i < MAX_ATTACHED_IMAGES; i++) {
        if(entity->attached_images[i].image == 0) {
            entity->attached_images[i].image = image;
            entity->attached_images[i].image_size = img_size(image);
            entity->attached_images[i].offset = offset;
            entity->attached_images[i].flags = flags;
            entity->attachment_types |= flags;
            scene_detach_image(image);
            return;
        }
    }
    fprintf(stderr, "No free slot for attached image\n");
}

static uint8_t obj_has_animation(entity_t* entity, ng_string_t anim) {
    if(entity->sprite == 0)
        return 0;

    if(entity->sprite->type == IMG_SPINE) {
        sspine_anim info = sspine_anim_by_name(entity->sprite->spine.skeleton, to_cstr(anim));
        return sspine_anim_valid(info);
    }
    if(entity->j_dict.type != NGDictionary)
        return 0;
    ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), "animations");
    if(!ng_arr_count(j_animations)) {
        return 0;
    }
    for (uint32_t i = 0; i < ng_arr_count(j_animations); i++) {
        ng_dictionary_t *j_animation = ng_arr_dict(j_animations, i);
        ng_string_t name = ng_dict_str(j_animation, "name");
        if(str_equals(name, anim)) {
            return 1;
        }
    }
    return 0;
}

static uint8_t obj_is_animation_playing_spine(entity_t* e, ng_string_t anim, int track_index) {
    if(!e->sprite || e->sprite->type != IMG_SPINE) return 0;
    if(!sspine_instance_valid(e->sprite->spine.instance)) return 0;
    const char* current_name = sspine_get_track(e->sprite->spine.instance, track_index);
    if(!current_name || anim.size == 0) return 0;
    if(!str_cequals(anim, current_name)) return 0;
    return !sspine_track_is_complete(e->sprite->spine.instance, track_index);
}

static uint8_t obj_animation_playing(entity_t* entity, ng_string_t anim) {
    if(!entity) return 0;
    if(!entity->sprite) return 0;
    if(entity->sprite->type == IMG_SPINE) {
        return obj_is_animation_playing_spine(entity, anim, 0);
    }
    if(entity->j_dict.type != NGDictionary)
        return 0;
    ng_string_t current_anim = ng_str(ng_dict_get(ng_dict(entity->table), "state"));
    return str_equals(current_anim, anim);
}

static void actor_set_skin(entity_t* e, ng_string_t skin) {
    if(!e->sprite || e->sprite->type != IMG_SPINE) return;
    sspine_skin s = sspine_skin_by_name(e->sprite->spine.skeleton, to_cstr(skin));
    if(!sspine_skin_valid(s)) return;
    sspine_set_skin(e->sprite->spine.instance, s);
    e->spine_skin = skin;
}

static void obj_play_anim(arena_t* arena, entity_t* e, ng_string_t anim_name, int flags, float start_frac, float end_frac) {
  if(!e->sprite) return;
  ng_game_image* img = e->sprite;
  if(img->type == IMG_IMAGE) {
    img->image.image = room_get_image(arena, e->room->sheet, anim_name);
  } else if(img->type == IMG_SPINE) {
    sspine_anim a = sspine_anim_by_name(img->spine.skeleton, to_cstr(anim_name));
    if(!sspine_anim_valid(a)) return;
    int loop = (flags >> 8) & 1; // bit 8 is loop flag
    int track_index = 0;
    float duration = sspine_get_anim_info(a).duration;
    float start_time = start_frac * duration;
    float end_time = end_frac * duration;
    sspine_set_animation_ex(img->spine.instance, a, track_index, loop, start_time, end_time, 0.f);
  }
}

static void obj_play_anims(arena_t* arena, entity_t* e, ng_array_t* anim_names, int flags, float start_frac, float end_frac) {
    // TODO: check this
    if(!e->sprite) {
        fprintf(stderr, "Animation %.*s not a Spine sprite\n", e->key.size, e->key.data);
        return;
    }
    ng_game_image* img = e->sprite;
    if(img->type == IMG_SPINE) {
        uint32_t count = ng_arr_count(anim_names);
        if(count == 0) return;

        ntt_create_sprite(e);
        ng_string_t first_anim_name = ng_str(anim_names->data[0]);
        sspine_anim first_anim = sspine_anim_by_name(img->spine.skeleton, to_cstr(first_anim_name));
        if(!sspine_anim_valid(first_anim)) return;
        
        int loop = (flags >> 8) & 1; // bit 8 is loop flag
        int track_index = 0;
        float duration = sspine_get_anim_info(first_anim).duration;
        float start_time = start_frac * duration;
        float end_time = end_frac * duration;
        sspine_set_animation_ex(img->spine.instance, first_anim, track_index, 0, start_time, end_time, 0.f);

        for(uint32_t i = 1; i < count; i++) {
            ng_string_t anim_name = ng_str(anim_names->data[i]);
            sspine_anim a = sspine_anim_by_name(img->spine.skeleton, to_cstr(anim_name));
            if(!sspine_anim_valid(a)) {
                fprintf(stderr, "Animation %.*s not found in Spine sprite %.*s\n", anim_name.size, anim_name.data, e->key.size, e->key.data);
                continue;
            }
            uint8_t is_last = i == count - 1;
            sspine_add_animation(img->spine.instance, a, track_index, is_last && loop, 0.f);
        }
    }
}
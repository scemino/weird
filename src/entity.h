#define MAX_ENTITIES            (1024*10)
#define MAX_LAYERS              (11)
#define MAX_OBJECTS_BY_LAYER    (200)

typedef struct ng_room ng_room;

static void ng_log(const char *format, ...);
ng_image *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name);
void dump(ng_value_t value, int type);
ng_room* scene_get_room(void);

typedef enum entity_type_t {
    ENTITY_TYPE_ACTOR = 1,
    ENTITY_TYPE_OBJECT = 2,
    ENTITY_TYPE_PROP = 3,
    ENTITY_TYPE_SPOT = 4,
    ENTITY_TYPE_TRIGGER = 5,
    ENTITY_TYPE_CODE = 6,
    ENTITY_TYPE_EMITTER = 7,
} entity_type_t;

typedef enum fit_type_t {
    FIT_NONE = 0,
    FIT_X = 1,
} fit_type_t;

typedef struct entity_t {
    ng_value_t table;
    entity_type_t type;
    ng_value_t j_dict;
    uint32_t id;
    ng_string_t key;
    ng_string_t sheet;
    uint32_t room_id;
    ng_room *room;
    int32_t layer;
    ng_game_image* sprite;
    ng_point_t pos;
    ng_point_t use_pos;
    ng_point_t origin;
    ng_point_t offset;
    ng_point_t render_offset;
    uint8_t use_walkbox_set;
    uint8_t hidden;
    uint8_t untouchable;
    uint8_t temporary; // 1: temporary object (deleted when exit room)
    uint8_t deleted;
    uint8_t is_animated_sprite;
    uint8_t spine;
    uint8_t screen_space;
    ng_string_t spine_skin;
    ng_string_t costume_name;
    ng_string_t costume_sheet;
    int zsort;
    uint8_t zsort_fixed;
    uint32_t state;
    ng_point_t scale;
    ng_motor offset_motor;
    ng_motor scale_motor;
    ng_motor alpha_motor;
    ng_motor rotate_motor;
    float controller_dist;
    float turn_time;
    float rotation;
    ng_point_t talk_dist;
    ng_point_t give_dist;
    ng_point_t walk_speed;
    ng_point_t master_scale;
    ng_rect hotspot;
} entity_t;

typedef struct ng_entities_t {
    entity_t* data[MAX_OBJECTS_BY_LAYER];
    uint32_t count;
} ng_entities_t;

typedef struct ng_room {
    uint32_t id;
    ng_string_t key;
    ng_string_t name;
    ng_string_t sheet;
    ng_string_t background1;
    ng_string_t background2;
    ng_point_t room_size;
    ng_point_t room_source_size;
    ng_rect room_bounds;
    uint8_t layer_hidden[MAX_LAYERS];
    ng_point_t layer_parallax[MAX_LAYERS];
    ng_point_t layer_offset[MAX_LAYERS];
    ng_image* layer_images[MAX_LAYERS];
    fit_type_t layer_fit[MAX_LAYERS];
    ng_entities_t layer_entities;
    ng_value_t table;
    ng_value_t j_room;
    ng_image *render_list;
} ng_room;

typedef struct ng_id {
    uint32_t start;
    uint32_t end;
    uint32_t next_id;
} ng_id;

static struct {
    entity_t data[MAX_ENTITIES];
    uint32_t count;
    ng_id object_id;
    ng_id actor_id;
} entities = {{0}, 0, (ng_id){0x5b8d80, 0x7fffffff, 0x5b8d80}, (ng_id){0x4c4b40, 0x7fffffff, 0x4c4b40}};

entity_t *ntt_new_from_table(ng_string_t key, ng_value_t table, ng_string_t sheet) {
    NG_ASSERT(entities.count < MAX_ENTITIES);
    entity_t *entity = &entities.data[entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(entities.object_id.next_id < entities.object_id.end);
    entity->id = entities.object_id.next_id;
    entity->table = table;
    entity->key = key;
    entity->layer = ng_dict_int(ng_dict(table), "layer");
    entity->sheet = sheet;
    entities.object_id.next_id++;
    return entity;
}

void ntt_create_sprite(entity_t* entity) {
    // TODO:
}

void ntt_play_stand(entity_t* entity, uint32_t dir, uint8_t force) {
    // TODO:
}

void ntt_stop_all_motors(entity_t* entity) {
    entity->alpha_motor.enabled = 0;
    entity->rotate_motor.enabled = 0;
    entity->scale_motor.enabled = 0;
    entity->offset_motor.enabled = 0;
}

uint8_t ntt_is_in_current_room(entity_t* entity) {
    ng_room* current_room = scene_get_room();
    return entity->room == current_room;
}

void ntt_set_costume(entity_t* entity, ng_string_t filename, uint8_t spine) {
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

entity_t *ntt_new_with_anim(ng_string_t key, ng_string_t filename, uint8_t spine) {
    NG_ASSERT(entities.count < MAX_ENTITIES);
    entity_t *entity = &entities.data[entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(entities.actor_id.next_id < entities.actor_id.end);
    entity->id = entities.actor_id.next_id;
    entity->key = key;
    entities.actor_id.next_id++;
    ntt_set_costume(entity, filename, spine);
    return entity;
}

entity_t *ntt_new_with_text(arena_t* arena, ng_font* font, ng_string_t text, uint32_t flags) {
    NG_ASSERT(entities.count < MAX_ENTITIES);
    entity_t *entity = &entities.data[entities.count++];
    memset(entity, 0, sizeof(entity_t));
    NG_ASSERT(entities.actor_id.next_id < entities.actor_id.end);
    entity->id = entities.actor_id.next_id;
    uint8_t* buf = ARENA_ALLOC_ARRAY(arena, uint8_t, 64);
    snprintf((char*)buf, 64, "text-%u", entity->id);
    entity->key = NG_STRING((char*)buf);
    ng_game_image* game_image = ARENA_ALLOC(arena, ng_game_image);
    game_image->type = IMG_TEXT;
    game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
    game_image->text.font = font;
    game_image->text.text = translate_text(arena, text);
    game_image->text.flags = flags;
    game_image->origin = (ng_point_t){0, 0};
    entity->sprite = game_image;
    entity->type = ENTITY_TYPE_OBJECT;
    entities.actor_id.next_id++;
    entity->table = ng_dictionary(arena);
    ng_dict_set(arena, ng_dict(entity->table), "_id", ng_integer(entity->id));
    ng_dict_set(arena, ng_dict(entity->table), "_key", ng_string(arena, entity->key.data, entity->key.size));
    ng_dict_set(arena, ng_dict(entity->table), "_type", ng_integer((int)entity->type));
    return entity;
}

void ntt_set_room(entity_t* entity, ng_room* room) {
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

entity_t* ntt_from_id(uint32_t id) {
    if((id >= entities.object_id.start && id < entities.object_id.next_id) || (id >= entities.actor_id.start && id < entities.actor_id.next_id)) {
        for (uint32_t i = 0; i < entities.count; i++) {
            if(entities.data[i].id == id) {
                return &entities.data[i];
            }
        }
    }
    NG_ASSERT(0 && "Invalid entity id");
    return 0;
}

void ng_load_ktx(arena_t* arena, const char *entry, sg_view view);
char* to_cstr(ng_string_t str);

static void load_spine(arena_t* arena, ng_string_t spine_file, entity_t* entity) {
  entity->spine = 1;
  str_find_result_t res = str_find(spine_file, ':');
  ng_string_t skin_name = {0};
  if (res.found) {
    skin_name = (ng_string_t){spine_file.data+res.index, spine_file.size - res.index};
    spine_file = (ng_string_t){spine_file.data, res.index - 1};
  }
  char* spine_file_c = to_cstr(spine_file);
  const char *atlas = cstr_format("%s-hd.atlas", spine_file_c);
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
  const char *skel_json = cstr_format("%s.anim", spine_file_c);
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

void set_anim(arena_t* arena, entity_t* entity, ng_string_t anim) {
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
        if(ng_str_eq(name, anim)) {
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

void set_anim_index(arena_t* arena, entity_t* entity, int anim) {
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

ng_rect obj_hotspot(entity_t* entity) {
    // TODO: apply transformation: pos, scale, offset
    return entity->hotspot;
}

ng_point_t obj_target_pos(entity_t* entity) {
    if(entity->type == ENTITY_TYPE_ACTOR) {
        ng_rect rect = obj_hotspot(entity);
        return (ng_point_t){(rect.pos.x + rect.pos.x + rect.size.x) * 0.5f, (rect.pos.y + rect.pos.y + rect.size.y) * 0.5f};
    } else {
        // TODO:
        return (ng_point_t){entity->pos.x + entity->offset.x, entity->pos.y + entity->offset.y};
    }
}
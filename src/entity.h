static ng_value_t savegame_load_value(ng_value_t obj);
static void remove_saveable_vars(ng_dictionary_t* dict);
static ng_room* room_by_key(ng_string_t name);
static void room_add_actor(ng_room* this, entity_t* actor);
static void room_remove_actor(ng_room* this, entity_t* actor);
static void scene_delete_image(ng_game_image* image);
static void room_find_walk_path(ng_polygon_t* result, ng_room* this, int32_t set, ng_point_t start, ng_point_t end, uint32_t options);
static void obj_walk_to(entity_t* this, ng_point_t target_pos, int32_t dest_dir);
static void _obj_walk_to(entity_t* e, ng_point_t dest_pos, int32_t final_dir);
static void ps_particle_system_fast_forward(particle_system_t* self, float seconds);

#define FLAG_CLAMP_SAYLINE_MARGIN   (0x100000)
#define DEG_TO_RAD                  (0.0174532924f)

enum Direction {
    DIR_NONE  = 0,
    DIR_RIGHT = 1,
    DIR_LEFT  = 2,
    DIR_FRONT = 4,
    DIR_BACK  = 8,
    DIR_FLIP = 0x10,
};

static void img_update(ng_game_image* img, float elapsed_s);
static void obj_clear_animation(entity_t* e, uint8_t track_index, float mix_duration);
static ng_string_t obj_get_animation_real_name(entity_t* e, ng_string_t anim_name);
static void obj_set_costume(entity_t *e, ng_string_t filename, ng_string_t sheetname, uint8_t spine);
static void gfx_draw_image(ng_game_image* img, ng_point_t ro, uint8_t flip_x);
static ng_image *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name);
static void ng_load_ktx(ng_string_t entry, sg_view view);
static ng_point_t img_size(ng_game_image* img);
static void scene_detach_image(ng_game_image* image);
static void obj_load_spine(arena_t* arena, ng_string_t spine_file, entity_t* entity);
static ng_value_t vm_call_root_func(ng_string_t name, ...);
static ng_value_t vm_call_table_func(ng_value_t table, ng_string_t name, ...);
static uint8_t obj_play_anim(entity_t* e, ng_string_t anim_name, int flags, float start_frac, float end_frac);
static void obj_play_stand(entity_t* e, uint8_t dir);
static void dump(ng_value_t value, int type);
static void qd_normalize(ng_quad_t* quad);
static ng_point_t* room_parallax_offset(const entity_t* entity, ng_point_t* out_offset);
static uint8_t obj_has_animation(entity_t* entity, ng_string_t anim);
static void spine_set_animation_ex(ng_spine_t* instance, int anim_index, int track_index, bool loop, float start_time, float end_time, float mix_duration);
static float room_scale_at_pos(ng_room* room, ng_point_t pos);
static void stop_talking(entity_t* actor);
static void obj_spine_sprite_set_skin(entity_t *e, ng_string_t skin);
static uint8_t quad_contains_point(ng_quad_t* quad, ng_point_t point, float tolerance);
static particle_system_t* ps_new_with_name(ng_string_t name, uint8_t no_cache);
static void ps_render_group(particle_system_t* self, uint32_t render_group);
static void ps_particle_system_color(particle_system_t* self, color_t color);
static void particle_emitter_setup_arrays(particle_emitter_t* e);
static void ps_particle_system_render(particle_system_t* self, ng_point_t pos);
static int32_t ps_emitter_type(particle_system_t* self, int32_t type);
static float room_wind_rotation(const ng_room* self, const ng_point_t* factor);
static void ps_particle_system_position(particle_system_t* self, ng_point_t pos, ng_point_t scale, float angle);
static void ps_particle_system_wind(particle_system_t* self, ng_point_t wind);
static uint8_t ps_particle_system_is_stopped(particle_system_t* self);
static void attached_emitter_free(attached_emitter_t* self);
static void ps_particle_system_die(particle_system_t* self, uint8_t state);
static void ps_particle_system_update(particle_system_t* self, float delta);
static void ps_particle_system_restart(particle_system_t* self);
static void ps_particle_system_fast_forward(particle_system_t* self, float seconds);
static void ps_particle_system_stop(particle_system_t* self);
static uint8_t obj_play_spine_anim_with_track(entity_t* e, int track_index, ng_string_t anim_name, float start_frac, float end_frac, int flags, float mix_duration);
static void obj_update_zsort(entity_t* e);
static void obj_check_triggers(entity_t* self, uint8_t do_callback);

static void obj_init_defaults(entity_t *e) {
    memset(e, 0, sizeof(*e));
    e->room_scale = (ng_point_t){1.0f, 1.0f};
    e->color = (color_t){1.0f, 1.0f, 1.0f, 1.0f};
    e->scale = (ng_point_t){1.0f, 1.0f};
    e->master_scale = (ng_point_t){1.0f, 1.0f};
    e->fps = 15;
    e->use_walkbox_set = true;
}

static entity_t *obj_new_from_table(ng_string_t key, ng_value_t table, ng_string_t sheet) {
    NG_ASSERT(state->entities.count < MAX_ENTITIES);
    entity_t *e = &state->entities.data[state->entities.count++];
    obj_init_defaults(e);

    NG_ASSERT(state->object_id.next_id < state->object_id.end);
    e->id = state->object_id.next_id;
    state->object_id.next_id++;
    e->key = key;

    if (table.type == NGDictionary) {
        ng_dictionary_t* d = ng_dict(table);
        e->table = table;
        e->sheet = ng_dict_str_or(d, NG_STRING("sheet"), sheet);

        e->pos = ng_dict_point_or(d, NG_STRING("pos"), (ng_point_t){0, 0});
        e->room_scale = ng_dict_point_or(d, NG_STRING("scale"), (ng_point_t){1, 1});
        e->room_rotation = ng_dict_float_or(d, NG_STRING("rotation"), 0.0f);
        e->timescale = ng_dict_float_or(d, NG_STRING("timescale"), 1.0f);
        e->room_windfactor = ng_dict_point_or(d, NG_STRING("windfactor"), (ng_point_t){0, 0});

        e->zsort = ng_dict_int_or(d, NG_STRING("zsort"), (int)e->pos.y);
        e->raw_zsort = ng_dict_int_or(d, NG_STRING("zsort"), -123456789);

        e->use_pos = ng_dict_point_or(d, NG_STRING("usepos"), (ng_point_t){0, 0});
        e->use_dir = ng_dict_int_or  (d, NG_STRING("usedir"), 0);
        e->use_pos2 = ng_dict_point_or(d, NG_STRING("usepos2"), (ng_point_t){0, 0});
        e->use_dir2 = ng_dict_int_or  (d, NG_STRING("usedir2"), 0);

        e->hotspot = ng_dict_quad_or(d, NG_STRING("hotspot"), (ng_quad_t){0});

        e->layer = ng_dict_int_or(d, NG_STRING("layer"), 0);
        NG_ASSERT(e->layer >= -5 && e->layer < (MAX_LAYERS - 5));

        e->color.a = ng_dict_float_or(d, NG_STRING("alpha"), 1.0f);
        e->hidden = false;
        //TODO:
        // e->use_lighting = (uint8_t)ng_dict_int_or(d, NG_STRING("lighting"), 0);
        // e->shader       = ng_dict_get(d, NG_STRING("shader"));
        e->render_group = ng_dict_int_or(d, NG_STRING("renderGroup"), 0);

        // e->type = 2;
        e->spine = ng_dict_int_or(d, NG_STRING("spine"), 0);

        //TODO:
        // if (e->spine)
        //     e->spinefile = ng_dict_string_or(d, NG_STRING("spinefile"), (ng_string_t){0});

        // if (ng_dict_int_or(d, NG_STRING("prop"),    0)) e->type = 3;
        // if (ng_dict_int_or(d, NG_STRING("spot"),    0)) e->type = 4;
        // if (ng_dict_int_or(d, NG_STRING("trigger"), 0)) e->type = 5;

        if (ng_dict_int_or(d, NG_STRING("emitter"), 0)) {
            // e->type = 7;
            ng_emitter_data_t *em = &e->emitter_data;
            em->name = ng_dict_str_or(d, NG_STRING("emitterName"), (ng_string_t){0});
            em->type = ng_dict_int_or  (d, NG_STRING("emitterType"), 0);
            em->autostart = (uint8_t)ng_dict_int_or(d, NG_STRING("emitterAutostart"), 1);
            em->prime = ng_dict_float_or(d, NG_STRING("emitterPrime"), 0.0f);
            em->count_factor = ng_dict_float_or(d, NG_STRING("emitterCountFactor"), 1.0f);
            em->lifetime_factor= ng_dict_float_or(d, NG_STRING("emitterLifetimeFactor"), 1.0f);
            if (em->count_factor >= 0.0f) em->count_factor = 1.0f;
            if (em->lifetime_factor >= 0.0f) em->lifetime_factor = 1.0f;
        } else {
            qd_normalize(&e->hotspot);
        }

        e->untouchable = (e->type == ENTITY_TYPE_EMITTER);

        if (!ng_dict_has_key(d, NG_STRING("targetPos"))) {
            e->target_pos.x = (e->hotspot.p2.x + e->hotspot.p1.x + e->hotspot.p3.x + e->hotspot.p4.x) * 0.25f;
            e->target_pos.y = (e->hotspot.p2.y + e->hotspot.p1.y + e->hotspot.p3.y + e->hotspot.p4.y) * 0.25f;
        } else {
            e->target_pos = ng_dict_point_or(d, NG_STRING("targetPos"), (ng_point_t){0, 0});
        }

        e->init_state = (ng_string_t){0};
        ng_value_t anims = ng_dict_get(d, NG_STRING("animations"));
        if (anims.type == NGArray && ng_arr_count(ng_arr(anims)) > 0) {
            ng_value_t first = ng_arr_v(ng_arr(anims), 0);
            if (first.type == NGDictionary) {
                e->init_state = ng_dict_str(ng_dict(first), NG_STRING("name"));
            }
        }
    }

    return e;
}

// static entity_t *obj_new_from_table(ng_string_t key, ng_value_t table, ng_string_t sheet) {
//     NG_ASSERT(state->entities.count < MAX_ENTITIES);
//     entity_t *entity = &state->entities.data[state->entities.count++];
//     memset(entity, 0, sizeof(entity_t));
//     entity->color = (color_t){1.0f, 1.0f, 1.0f, 1.0f};
//     NG_ASSERT(state->entities.object_id.next_id < state->entities.object_id.end);
//     entity->id = state->entities.object_id.next_id;
//     entity->table = table;
//     entity->key = key;
//     entity->layer = ng_dict_int(ng_dict(table), NG_STRING("layer"));
//     NG_ASSERT(entity->layer>=-5 && entity->layer<(MAX_LAYERS-5));
//     entity->sheet = sheet;
//     ng_point_t default_scale = {1.0f, 1.0f};
//     entity->room_scale = ng_dict_point_or(ng_dict(table), NG_STRING("scale"), default_scale);
//     state->entities.object_id.next_id++;
//     return entity;
// }

static void obj_create_sprite(entity_t* this) {
    // Synchronize entity transition count with current room state
    // TODO: this->transition_count = Room::_room_transition_count;

    if (!this->spine) {
        if (!this->sprite) {
            if (!this->costume_name.size)
                return;

            ng_string_t file = str_format(state->arena, "%.*s.json", (int)this->costume_name.size, this->costume_name.data);
            this->sprite = anim_sprite_new_with_animations_file(15, file, (ng_string_t){0}, this->costume_sheet, 1);
            if (!this->sprite) {
                fprintf(stderr, "Can't load costume '%.*s'\n", (int)file.size, file.data);
                return;
            }
            this->sprite->anim_sprite.user_object = this;
            // TODO: shader (GGShaderLibrary::get(shaders, 2))
            obj_play_stand(this, 0);
        }
    } else {
        if (!this->sprite && this->costume_name.size) {
            obj_load_spine(state->vm.vm->arena, this->costume_name, this);

            if (this->spine_skin.size) {
                obj_spine_sprite_set_skin(this, this->spine_skin);
            }
            this->flags &= 0xfffeffff;

            ng_string_t emptyAnimName = NG_STRING("empty");
            this->has_empty_anim = obj_has_animation(this->sprite, emptyAnimName);
            if (this->has_empty_anim) {
                // Play "empty" animation on track 1 with a 0.4s mix time
                uint32_t anim_index = spine_anim_by_name(&this->sprite->spine, emptyAnimName);
                spine_set_animation_ex(&this->sprite->spine,
                    anim_index,
                    1, 
                    0,      // loop
                    1.0f,   // speed
                    0,      // start time
                    0.4f    // mix/blend duration
                );
            }

            vm_call_table_func(this->table, NG_STRING("receiveCreatedSpine"), 0);

            obj_play_stand(this, 0);
        }
    }
}

static void obj_start_talking_animation(entity_t* self, uint8_t force) {
    if (!force && self->talking_flag == 1)
        return;

    if (!self->no_talk_anim && self->spine) {
        ng_string_t name = obj_get_animation_real_name(self, NG_STRING("talk"));

        if (name.size) {
            obj_play_spine_anim_with_track(self, 1, name, 0.0f, 1.0f, 0x100, 0.2f);
        }
    }

    self->talking_flag = 1;
    self->talk_counter = 0.0f;
    self->talk_frame = 0xFFFFFFFF; /* -1 / Unset */
}

static void obj_show_layer(entity_t* this, ng_string_t layerName, bool state, bool persistent) {
    // TODO: obj_show_layer
    fprintf(stderr, "TODO: obj_show_layer\n");
    // // Aseprite sprites do not support layer visibility toggling
    // if (this->isAseprite)
    //     return;

    // // Update persistent hidden layer dictionary if requested
    // if (persistent) {
    //     // Lazy initialization of the hidden layer dictionary
    //     if (this->hideLayerNameDict.type == NGNull) {
    //         this->hideLayerNameDict = ng_dictionary(state->arena);
    //     }

    //     if (layerName.size) {
    //         if (state) {
    //             this->hideLayerNameDict->removeObjectForKey(layerName);
    //         } else {
    //             this->hideLayerNameDict->addKeyInt(layerName, 1);
    //         }
    //     } else if (this->currentAnimation) {
    //         // Apply persistence setting across all layers in the current animation
    //         for (GGAnimationLayer* layer : this->currentAnimation->layers) {
    //             if (state) {
    //                 this->hideLayerNameDict->removeObjectForKey(nullptr);
    //             } else {
    //                 this->hideLayerNameDict->addKeyInt(layer->_name, 1);
    //             }
    //         }
    //     }
    // }

    // // Apply visibility changes to live animation layers
    // if (!this->currentAnimation)
    //     return;

    // for (GGAnimationLayer* layer : this->currentAnimation->layers) {
    //     // If layerName is nullptr, toggle all layers; otherwise match by name
    //     if (!layerName || (layer->_name && layer->_name->isEqualTo(layerName))) {
    //         layer->_hidden = !state;
    //     }
    // }
}

static void obj_set_attachment(entity_t* this, const char* slot, const char* name) {
    // Clear bit 2 (0x4) flag
    this->flags &= ~0x4;

    // Spine String representations
    const char* slotName = slot ? slot : "";
    const char* attachmentName = name ? name : "";

    // If an attachment name is specified, verify its existence before assigning
    if (name) {
        spAttachment* attachment = spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, slotName, attachmentName);
        if (!attachment) {
            fprintf(stderr, "Atachment %s:%s doesn't exist. (3)\n", slot, name);
            return;
        }
    }

    // Apply attachment (passing an empty string name clears the slot attachment in Spine)
    spSkeleton_setAttachment(this->sprite->spine.sp_skel, slotName, attachmentName);
}

static uint8_t obj_set_mouth_frames(entity_t* this, ng_string_t mouth) {
    if (!mouth.size) {
        return false;
    }

    strncpy(this->mouth_prefix, (char*)mouth.data, mouth.size);
    this->mouth_prefix_offset = mouth.size - 1;

    if (spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, "FRONT_MOUTH", this->mouth_prefix)) {
        this->flags |= 0x100; // Bit 8: Front mouth attachment exists
    }

    if (spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, "BACK_MOUTH", this->mouth_prefix)) {
        this->flags |= 0x200; // Bit 9: Back mouth attachment exists
    }

    if (spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, "SIDE_MOUTH", this->mouth_prefix)) {
        this->flags |= 0x400; // Bit 10: Side mouth attachment exists
    }

    return true; // Success (s = 0)
}

static void obj_set_mouth(entity_t* this, int32_t frame) {
    // Bitmask 0x700 checks if any mouth slot is enabled (Front: 0x100, Back: 0x200, Side: 0x400)
    uint32_t MOUTH_SLOT_MASK = 0x700;
    if ((this->flags & MOUTH_SLOT_MASK) == 0)
        return;

    if (frame >= 7) {
        frame = 1;
    }

    this->mouth_prefix[this->mouth_prefix_offset] = '0' + frame;

    const uint32_t flags = this->flags;

    // Bit 8 (0x100): Front-facing mouth slot
    if (NG_TEST_BIT(flags, 8)) {
        obj_set_attachment(this, "FRONT_MOUTH", this->mouth_prefix);
    }

    // Bit 10 (0x400): Side-facing mouth slot
    if (NG_TEST_BIT(flags, 10)) {
        obj_set_attachment(this, "SIDE_MOUTH", this->mouth_prefix);
    }

    // Bit 9 (0x200): Back-facing mouth slot
    if (NG_TEST_BIT(flags, 9)) {
        obj_set_attachment(this, "BACK_MOUTH", this->mouth_prefix);
    }
}

static void obj_show_layer1(entity_t* this, int32_t layerFlag, bool state) {
    // TODO: obj_show_layer
    // Early exit if no active animation is assigned
    // if (!this->current_animation)
    //     return;

    // // Iterate through all layers of the current animation
    // for (GGAnimationLayer* layer : this->current_animation->layers) {
    //     // Toggle visibility if the layer's flag bitmask matches the target layerFlag
    //     if (layer && (layer->_flags & layerFlag) != 0) {
    //         layer->_hidden = !state;
    //     }
    // }
}

static void obj_set_talk_frame(entity_t* this, int32_t frame) {
    int32_t talkFrame = frame;

    if(!this->sprite) return;

    // entity uses Spine skeletal animation
    if (this->spine) {
        if (talkFrame != this->talk_frame) {
            this->talk_frame = talkFrame;

            // check flag 0x800 (bit 11): Use explicit named animation tracks for mouths
            if (NG_TEST_BIT(this->flags, 11)) {
                ng_string_t mouthAnimName = str_format(state->arena, "mouths/%d", talkFrame);
                ng_string_t realAnimName = obj_get_animation_real_name(this, mouthAnimName);

                // Play mouth animation on track 2 (no loop, 1.0x speed, 0 delay, 0.0s mix)
                obj_play_spine_anim_with_track(this, 2, realAnimName, 0.0f, 1.0f, 0, 0.0f);
                return;
            }

            // standard Spine mouth slot update
            obj_set_mouth(this, talkFrame);
        }
        return;
    }

    // entity uses classic 2D frame-based GGAnimatedSprite
    int32_t targetFrame = 1;
    obj_show_layer1(this, 1, false);

    // if frame is 0, reuse previous talk frame
    if (talkFrame == 0) {
        talkFrame = this->talk_frame;
    }

    // frames 1 through 6 map to specific head/mouth layers (GGSTR_head1 .. GGSTR_head6)
    if (talkFrame >= 1 && talkFrame <= 6) {
        obj_show_layer(this, NG_STRING("head"), true, false);
        targetFrame = talkFrame;

        const char* const HEAD_LAYERS[] = {
            "head1", "head2", "head3",
            "head4", "head5", "head6"
        };

        obj_show_layer(this, NG_STRING(HEAD_LAYERS[talkFrame - 1]), true, false);
    } else {
        // default / Out-of-bounds fallback frame
        obj_show_layer(this, NG_STRING("head"), true, false);
        obj_show_layer(this, NG_STRING("head1"), true, false);
    }

    this->talk_frame = targetFrame;
}

static void obj_stop_talking_animation(entity_t* this) {
    // Early exit if the entity is not currently talking
    if (this->talking_flag != 1)
        return;

    // Reset talking state and audio handle
    this->talking_flag = 0;
    this->talk_counter = 0.0f;
    this->talkie_id = 0;

    // Reset talk frame to default resting position unless special animation suppressed it
    if (!this->no_talk_anim) {
        obj_set_talk_frame(this, 1);
    }
    this->no_talk_anim = 0;

    // Spine sprite validation
    if (!this->sprite)
        return;

    // If entity relies on explicit "empty" animation pose, blend into track 1
    if (this->has_empty_anim) {
        obj_play_spine_anim_with_track(this, 1, NG_STRING("empty"), 0.0f, 1.0f, 0, 0.5f);
        return;
    }

    // Otherwise, clear tracks 1 and 2 with a 0.2s fade out
    obj_clear_animation(this, 1, 0.2f);
    obj_clear_animation(this, 2, 0.2f);
}

static void obj_fast_walk(entity_t* e, uint8_t fast) {
    e->fast_walk_stop_timer = 0.0f;

    if (fast == 0) {
        e->fast_walk = 0;

        if (e->sprite && e->spine) {
            obj_clear_animation(e, 3, 0);
        }
        return;
    }

    e->fast_walk = fast;
    if (e->sprite == NULL) {
        return;
    }

    ng_string_t anim_name = obj_get_animation_real_name(e, NG_STRING("walk_lean"));
    if (obj_has_animation(e, anim_name)) {
        obj_play_spine_anim_with_track(e, 3, anim_name, 0.0f, 1.0f, 0x100, 0.f);
    }
}

static void obj_play_stand(entity_t* e, uint8_t dir) {
    if (!dir)
        dir = e->facing_dir;

    e->facing_dir = dir;
    obj_fast_walk(e, 0);
    if(!obj_play_anim(e, NG_STRING("stand"), 0x100, 0.f, 1.f) && e->talking_flag) {
        obj_start_talking_animation(e, 1);
    }
}

static void obj_play_walk(entity_t* e, uint8_t dir) {
    if(e->walking_flag && e->facing_dir == dir)
        return;

    if(!dir)
        dir = e->facing_dir;

    e->facing_dir = dir;
    if(!obj_play_anim(e, NG_STRING("walk"), 0x100, 0.f, 1.f) && e->talking_flag) {
        obj_start_talking_animation(e, 1);
    }
}

static uint8_t obj_is_in_current_room(entity_t* entity) {
    ng_room* current_room = state->scene.room;
    return entity->room && entity->room == current_room;
}

static entity_t *obj_new_with_anim(ng_string_t key, ng_string_t filename, uint8_t spine) {
    NG_ASSERT(state->entities.count < MAX_ENTITIES);
    entity_t *entity = &state->entities.data[state->entities.count++];
    memset(entity, 0, sizeof(entity_t));
    entity->color = (color_t){1.0f, 1.0f, 1.0f, 1.0f};
    NG_ASSERT(state->actor_id.next_id < state->actor_id.end);
    entity->id = state->actor_id.next_id;
    entity->key = key;
    entity->scale = (ng_point_t){1.0f, 1.0f};
    entity->room_scale = (ng_point_t){1.0f, 1.0f};
    entity->master_scale = (ng_point_t){1.0f, 1.0f};
    entity->walk_speed = (ng_point_t){30.0f, 15.0f};
    state->actor_id.next_id++;
    obj_set_costume(entity, filename, (ng_string_t){0, 0}, spine);
    obj_play_stand(entity, 0);
    return entity;
}

static entity_t *obj_new_with_text(arena_t* arena, ng_font* font, ng_string_t text, uint32_t flags) {
    NG_ASSERT(state->entities.count < MAX_ENTITIES);
    entity_t *entity = &state->entities.data[state->entities.count++];
    memset(entity, 0, sizeof(entity_t));
    entity->color = (color_t){1.0f, 1.0f, 1.0f, 1.0f};
    NG_ASSERT(state->actor_id.next_id < state->actor_id.end);
    entity->id = state->actor_id.next_id;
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
    state->actor_id.next_id++;
    entity->table = ng_dictionary(arena);
    ng_dict_set(arena, ng_dict(entity->table), NG_STRING("_id"), ng_integer(entity->id));
    ng_dict_set(arena, ng_dict(entity->table), NG_STRING("_key"), ng_string(arena, entity->key.data, entity->key.size));
    ng_dict_set(arena, ng_dict(entity->table), NG_STRING("_type"), ng_integer((int)entity->type));
    return entity;
}

static void obj_set_room(entity_t* entity, ng_room* room) {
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

static entity_t* obj_from_id(uint32_t id) {
    if((id >= state->object_id.start && id < state->object_id.next_id) || (id >= state->actor_id.start && id < state->actor_id.next_id)) {
        for (uint32_t i = 0; i < state->entities.count; i++) {
            if(state->entities.data[i].id == id) {
                return &state->entities.data[i];
            }
        }
    }
    NG_ASSERT(0 && "Invalid entity id");
    return 0;
}

static entity_t* obj_from_key(ng_string_t key) {
    for (uint32_t i = 0; i < state->entities.count; i++) {
        entity_t* e = &state->entities.data[i];
        if(str_equals(e->key, key)) {
            return e;
        }
    }
    return 0;
}

// j_GGSpineSprite::newWithName
static void obj_load_spine(arena_t* arena, ng_string_t spine_file, entity_t* entity) {
  entity->spine = 1;
  str_find_result_t res = str_find(spine_file, ':');
  ng_string_t skin_name = {0};
  if (res.found) {
    skin_name = (ng_string_t){spine_file.data+res.index+1, spine_file.size - res.index-1};
    spine_file = (ng_string_t){spine_file.data, res.index};
  }
  ng_string_t atlas = str_format(arena, "%.*s-hd.atlas", (int)spine_file.size, spine_file.data);
  ng_pack_data atlas_data = ng_packs_read(atlas);

  // create atlas from file data
  entity->sprite = ARENA_ZALLOC(arena, ng_game_image);
  entity->sprite->spine.actor = entity;
  entity->sprite->type = IMG_SPINE;
  entity->sprite->spine.sp_atlas = spine_make_atlas(arena, atlas_data);
  entity->sprite->spine.name = spine_file;

  entity->sprite->color = (color_t){1.f, 1.f, 1.f, 1.f};
  spine_make_skeleton(&entity->sprite->spine, arena, spine_file);
  spine_make_instance(&entity->sprite->spine);
  entity->sprite->spine.sp_skel->x = 0.0f;
  entity->sprite->spine.sp_skel->y = 0.0f;
  obj_spine_sprite_set_skin(entity, res.found ? skin_name: spine_file);
  // TODO: ng_string_t filename = str_format(arena, "%.*s.blend", (int)spine_file.size, spine_file.data);
  // obj_spine_sprite_set_blend_array(entity, entity->sprite->spine.blend);
}

static void set_anim(arena_t* arena, entity_t* entity, ng_string_t anim) {
    if(!entity->sprite)
        return;
    if(anim.size == 0) {
        anim = NG_STRING("default");
    }
    if(entity->sprite->type == IMG_ANIM_SPRITE) {
        anim_sprite_play_animation(&entity->sprite->anim_sprite, anim, 0);
    } else if(!entity->spine) {
        ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), NG_STRING("animations"));
        if(!ng_arr_count(j_animations)) {
            entity->sprite = 0;
            return;
        }
        for (uint32_t i = 0; i < ng_arr_count(j_animations); i++) {
            ng_dictionary_t *j_animation = ng_arr_dict(j_animations, i);
            ng_string_t name = ng_dict_str(j_animation, NG_STRING("name"));
            if(str_equals(name, anim)) {
                ng_array_t *j_frames = ng_dict_arr(j_animation, NG_STRING("frames"));
                if(ng_arr_count(j_frames)) {
                    ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
                    entity->sprite->image.image = room_get_image(arena, entity->sheet, j_frame);
                    return;
                }    
            }
        }
        entity->sprite->image.image = 0;
    } else {
        uint8_t loop = ng_dict_int_or(ng_dict(entity->state_loop_dict), anim, 0);
        int anim_index = spine_anim_by_name(&entity->sprite->spine, anim);
        if(anim_index == -1) {
            loop = ng_dict_int_or(ng_dict(entity->state_loop_dict), NG_STRING("default"), 0);
            anim_index = spine_anim_by_name(&entity->sprite->spine, NG_STRING("default"));
        }
        if(anim_index != -1) {
            spine_set_anim_index(&entity->sprite->spine, 0, anim_index, loop);
        }
    }
}

static void set_anim_index(arena_t* arena, entity_t* entity, int anim) {
    if(!entity->sprite) return;

    if(entity->sprite->type == IMG_ANIM_SPRITE) {
        ng_anim_sprite* as = &entity->sprite->anim_sprite;
        if(anim < 0 || anim >= as->animation_count) return;
        ng_string_t name = as->animations[anim].name;
        if(name.size == 0) {
            name = NG_STRING("default");
        }
        ng_dict_set(arena, ng_dict(entity->table), NG_STRING("state"), ng_string(arena, name.data, name.size));
        anim_sprite_play_animation(as, as->animations[anim].name, 0);
    } else if(!entity->spine) {
        ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), NG_STRING("animations"));
        if(!ng_arr_count(j_animations)) {
            entity->sprite = 0;
            return;
        }
        ng_dictionary_t *j_animation = ng_arr_dict(j_animations, anim);
        ng_string_t name = ng_dict_str(j_animation, NG_STRING("name"));

        if(name.size == 0) {
            name = NG_STRING("default");
        }

        ng_dict_set(arena, ng_dict(entity->table), NG_STRING("state"), ng_string(arena, name.data, name.size));
        ng_array_t *j_frames = ng_dict_arr(j_animation, NG_STRING("frames"));
        if(ng_arr_count(j_frames)) {
            ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
            entity->sprite->image.image = room_get_image(arena, entity->sheet, j_frame);
            return;
        }    
        entity->sprite->image.image = 0;
    } else {
        uint8_t loop = ng_dict_int_or(ng_dict(entity->state_loop_dict), NG_STRING("default"), 0);
        int anim_index = spine_anim_by_name(&entity->sprite->spine, NG_STRING("default"));
        if(anim_index != -1) {
            spine_set_anim_index(&entity->sprite->spine, 0, anim_index, loop);
        }
    }
}

static ng_quad_t* obj_hotspot(const entity_t* e, ng_quad_t* out_quad) {
    if (!e || !out_quad) return NULL;

    // 1. Copy base local-space hotspot coordinates
    *out_quad = e->hotspot;

    // 2. Scale each vertex of the quad relative to entity scale
    out_quad->p1.x *= e->scale.x;
    out_quad->p1.y *= e->scale.y;
    out_quad->p2.x *= e->scale.x;
    out_quad->p2.y *= e->scale.y;
    out_quad->p3.x *= e->scale.x;
    out_quad->p3.y *= e->scale.y;
    out_quad->p4.x *= e->scale.x;
    out_quad->p4.y *= e->scale.y;

    // 3. Compute total world translation vector:
    //    world_offset = (object_offset * entity_scale) + room_position
    float world_offset_x = (e->offset.x * e->scale.x) + e->pos.x;
    float world_offset_y = (e->offset.y * e->scale.y) + e->pos.y;

    // 4. Translate all scaled vertices into world space
    out_quad->p1.x += world_offset_x;
    out_quad->p1.y += world_offset_y;

    out_quad->p2.x += world_offset_x;
    out_quad->p2.y += world_offset_y;

    out_quad->p3.x += world_offset_x;
    out_quad->p3.y += world_offset_y;

    out_quad->p4.x += world_offset_x;
    out_quad->p4.y += world_offset_y;

    return out_quad;
}

static ng_point_t* obj_target_pos(entity_t* e, ng_point_t* out_point) {
    if (!e || !out_point) return NULL;

    if (e->type == ENTITY_TYPE_ACTOR) {
        ng_quad_t quad;
        obj_hotspot(e, &quad);

        out_point->x = (quad.p1.x + quad.p2.x + quad.p3.x + quad.p4.x) * 0.25f;
        out_point->y = (quad.p1.y + quad.p2.y + quad.p3.y + quad.p4.y) * 0.25f;
        return out_point;
    }

    out_point->x = e->target_pos.x + e->pos.x + e->offset.x;
    out_point->y = e->target_pos.y + e->pos.y + e->offset.y;

    if (e->layer) {
        ng_point_t parallax_offset = {0};
        room_parallax_offset(e, &parallax_offset);

        out_point->x += parallax_offset.x;
        out_point->y += parallax_offset.y;
    }

    return out_point;
}

static void obj_attach_image(entity_t* entity, ng_game_image* image, uint32_t flags, ng_point_t offset) {
    for (int i = 0; i < MAX_ATTACHED_IMAGES; i++) {
        if(!entity->attached_images[i].image) {
            entity->attached_images[i].image = image;
            entity->attached_images[i].image_size = img_size(image);
            entity->attached_images[i].offset = offset;
            entity->attached_images[i].flags = flags;
            entity->attachment_types |= flags;
            image->detached = 1;
            scene_detach_image(image);
            return;
        }
    }
    fprintf(stderr, "No free slot for attached image\n");
}

static uint32_t obj_find_attachment_types(entity_t* e) {
    int32_t flags = 0;

    // Aggregate flags from active attached images
    for (size_t i = 0; i < MAX_ATTACHED_IMAGES; ++i) {
        if (e->attached_images[i].image) {
            flags |= e->attached_images[i].flags;
        }
    }

    // TODO: Aggregate flags from active attached sprites
    // for (size_t i = 0; i < 5; ++i) {
    //     if (e->attached_sprites[i].sprite) {
    //         flags |= e->attached_sprites[i].flags;
    //     }
    // }

    // Aggregate flags from active attached particle emitters
    for (size_t i = 0; i < MAX_ATTACHED_EMITTERS; ++i) {
        if (e->attached_emitters[i].emitter) {
            flags |= e->attached_emitters[i].flags;
        }
    }

    return flags;
}

static void obj_detach_image(entity_t* entity, ng_game_image* image) {
    for (int i = 0; i < MAX_ATTACHED_IMAGES; i++) {
        if(entity->attached_images[i].image == image) {
            scene_delete_image(image);
            entity->attached_images[i].image = NULL;
            entity->attachment_types = obj_find_attachment_types(entity);
            return;
        }
    }
}

static uint8_t obj_has_animation(entity_t* entity, ng_string_t anim) {
    if(entity->sprite == 0)
        return 0;

    if(entity->sprite->type == IMG_SPINE) {
        return spine_anim_by_name(&entity->sprite->spine, anim) != -1;
    }
    if(entity->sprite->type == IMG_ANIM_SPRITE) {
        return ng_shgetp_null(entity->sprite->anim_sprite.anim_dict, anim) != NULL;
    }
    if(entity->j_dict.type != NGDictionary)
        return 0;
    ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), NG_STRING("animations"));
    if(!ng_arr_count(j_animations)) {
        return 0;
    }
    for (uint32_t i = 0; i < ng_arr_count(j_animations); i++) {
        ng_dictionary_t *j_animation = ng_arr_dict(j_animations, i);
        ng_string_t name = ng_dict_str(j_animation, NG_STRING("name"));
        if(str_equals(name, anim)) {
            return 1;
        }
    }
    return 0;
}

static uint8_t obj_is_animation_playing_spine(entity_t* e, ng_string_t anim, int track_index) {
    if(!e->sprite || e->sprite->type != IMG_SPINE) return 0;
    ng_string_t current_name = spine_get_track(&e->sprite->spine, track_index);
    if(current_name.size == 0) return 0;
    if(!str_equals(anim, current_name)) return 0;
    return !spine_track_is_complete(&e->sprite->spine, track_index);
}

static uint8_t obj_animation_playing(entity_t* entity, ng_string_t anim) {
    if(!entity) return 0;
    if(!entity->sprite) return 0;
    if(entity->sprite->type == IMG_SPINE) {
        return obj_is_animation_playing_spine(entity, anim, 0);
    }
    if(entity->j_dict.type != NGDictionary)
        return 0;
    ng_string_t current_anim = ng_str(ng_dict_get(ng_dict(entity->table), NG_STRING("state")));
    return str_equals(current_anim, anim);
}

static uint8_t clamp_facing_dir(entity_t* e, uint8_t dir) {
    if (!e->lock_facing_dir || (dir & e->lock_facing_dir)) {
        return dir ? dir : 4;
    }

    if (e->lock_facing_dir & 4) return 4;
    if (e->lock_facing_dir & 1) return 1;
    if (e->lock_facing_dir & 2) return 2;
    if (e->lock_facing_dir & 8) return 8;

    return 4;
}

static ng_string_t obj_get_animation_real_name(entity_t* e, ng_string_t anim_name) {
    ng_string_t result = anim_name;

    if ((!e->sprite) || (!e->is_animated_sprite && !e->spine) || anim_name.size == 0) {
        return (ng_string_t){0, 0};
    }

    if (e->anim_name_remap.type == NGDictionary) {
        ng_value_t v = ng_dict_get(ng_dict(e->anim_name_remap), result);
        if(v.type != NGNull) {
            result = ng_str(v);
        }
    }

    uint8_t has_anim = obj_has_animation(e, result);

    if (e->type == ENTITY_TYPE_ACTOR && !has_anim) {
        uint8_t direction = clamp_facing_dir(e, e->facing_dir);
        const char* dir_suffix = 0;

        switch (direction) {
            case 1: // Right
                e->entity_flipped_x = 0;
                dir_suffix = "right";
                break;

            case 2: // Left
                e->entity_flipped_x = !e->no_flip;
                dir_suffix = "left";
                break;

            case 4: // Front
                e->entity_flipped_x = 0;
                dir_suffix = "front";
                break;

            case 8: // Back
                e->entity_flipped_x = 0;
                dir_suffix = "back";
                break;

            default:
                fprintf(stderr, "%.*s: dir 0x%08x is illegal.\n", e->key.size, e->key.data, direction);
                break;
        }

        if (dir_suffix) {
            if (e->anim_name_remap.type == NGDictionary) {
                ng_value_t dir_suffix_v = ng_dict_get(ng_dict(e->anim_name_remap), NG_STRING(dir_suffix));
                if(dir_suffix_v.type != NGNull) {
                    dir_suffix = to_cstr(ng_str(dir_suffix_v));
                }
            }

            if (e->spine) {
                // Spine : "direction/anim_name" (ex: "right/walk")
                result = str_format(state->arena, "%s/%.*s", dir_suffix, result.size, result.data);
            } else {
                // AnimatedSprite : "anim_name_direction" (ex: "walk_right")
                result = str_format(state->arena, "%.*s_%s", result.size, result.data, dir_suffix);
            }
        }
    }

    if (e->anim_name_remap.type == NGDictionary && result.size > 0) {
        ng_value_t remapped = ng_dict_get(ng_dict(e->anim_name_remap), result);
        if(remapped.type != NGNull) {
            result = ng_str(remapped);
        }
    }

    return result;
}

static uint8_t obj_play_spine_anim_with_track(entity_t* e, int track_index, ng_string_t name, float start_frac, float end_frac, int flags, float mix_duration) {
    ng_game_image* img = e->sprite;
    int anim_index = spine_anim_by_name(&img->spine, name);
    if(anim_index == -1) {
        fprintf(stderr, "Animation %.*s not found in Spine sprite %.*s\n", name.size, name.data, e->key.size, e->key.data);
        fprintf(stderr, "Available animations:\n");
        for (int i = 0; i < img->spine.sp_skel->data->animationsCount; i++) {
            char* anim = img->spine.sp_skel->data->animations[i]->name;
            fprintf(stderr, "  %s\n", anim);
        }
        return 0;
    }

    if(obj_is_animation_playing_spine(e, name, track_index)) {
        return 0;
    }

    int loop = (flags >> 8) & 1; // bit 8 is loop flag
    NG_ASSERT(anim_index >= 0 && anim_index < img->spine.sp_skel->data->animationsCount);
    float duration = img->spine.sp_skel->data->animations[anim_index]->duration;
    float start_time = start_frac * duration;
    float end_time = end_frac * duration;
    if (!(flags & (1 << 9))) { 
        // Bit 9 NOT set: Normalized time inputs (0.0f to 1.0f)
        start_time = start_frac * duration;
        end_time = end_frac * duration;
    } else {
        // Bit 9 set: Absolute/Offset time inputs
        if (end_time == 0.0f) {
            end_time = duration;
        } else if (end_time < 0.0f) {
            end_time = duration + end_time; // Negative value specifies offset from total duration
        }
    }
    spine_set_animation_ex(&img->spine, anim_index, track_index, loop, start_time, end_time, mix_duration);
    return 1;
}

static uint8_t obj_play_spine_anim(entity_t* e, ng_string_t name, float start, float end, int flags, float mix) {
    int32_t track = flags & 0xf;
    if (!(flags & 0x200000)) {
        track = 0;
    }
    return obj_play_spine_anim_with_track(e, track, name, start, end, flags, mix);
}

static uint8_t obj_play_anim(entity_t* e, ng_string_t anim_name, int flags, float start_frac, float end_frac) {
  if (obj_is_in_current_room(e))
        obj_create_sprite(e);
  
  if(!e->sprite) return 0;

  uint8_t result = 0;
  ng_game_image* img = e->sprite;
  if(img->type == IMG_ANIM_SPRITE) {
    ng_string_t real_name = obj_get_animation_real_name(e, anim_name);
    if(real_name.size && obj_has_animation(e, real_name)) {
      anim_sprite_play_animation(&img->anim_sprite, real_name, (flags >> 8) & 1);
      result = 1;
    }
  } else if(img->type == IMG_IMAGE) {
    img->image.image = room_get_image(state->arena, e->room->sheet, anim_name);
  } else if(img->type == IMG_SPINE) {
    ng_string_t real_name = obj_get_animation_real_name(e, anim_name);
    if(!obj_has_animation(e, real_name)) {
        return 0;
    }
    vm_call_root_func(NG_STRING("_receiveStartedAnimation"), e->table, ng_string(state->arena, real_name.data, real_name.size), 0);
    result = obj_play_spine_anim(e, real_name, start_frac, end_frac, flags, 0.0f);
    spine_update_state(&img->spine);
    e->last_anim = anim_name;
  }
  return result;
}

static void obj_play_anims(arena_t* arena, entity_t* e, ng_array_t* anim_names, int flags, float start_frac, float end_frac, float mix_duration) {
    if (obj_is_in_current_room(e))
        obj_create_sprite(e);

    if(!e->sprite) {
        fprintf(stderr, "Animation %.*s not a Spine sprite\n", e->key.size, e->key.data);
        return;
    }
    ng_game_image* img = e->sprite;
    if(img->type == IMG_SPINE) {
        uint32_t count = ng_arr_count(anim_names);
        if(count == 0) return;

        ng_string_t first_anim_name = ng_str(anim_names->data[0]);
        ng_string_t real_first_anim_name = obj_get_animation_real_name(e, first_anim_name);
        int first_anim = spine_anim_by_name(&img->spine, real_first_anim_name);
        if(first_anim == -1) return;
        
        int loop = (flags >> 8) & 1; // bit 8 is loop flag
        int track_index = 0;
        NG_ASSERT(first_anim >= 0 && first_anim < img->spine.sp_skel->data->animationsCount);
        float duration = img->spine.sp_skel->data->animations[first_anim]->duration;
        float start_time = start_frac * duration;
        float end_time = end_frac * duration;
        spine_set_animation_ex(&img->spine, first_anim, track_index, loop, start_time, end_time, mix_duration);

        for(uint32_t i = 1; i < count; i++) {
            ng_string_t anim_name = ng_str(anim_names->data[i]);
            ng_string_t real_anim_name = obj_get_animation_real_name(e, anim_name);
            int anim_index = spine_anim_by_name(&img->spine, real_anim_name);
            if(anim_index == -1) {
                fprintf(stderr, "Animation %.*s not found in Spine sprite %.*s\n", real_anim_name.size, real_anim_name.data, e->key.size, e->key.data);
                continue;
            }
            uint8_t is_last = i == count - 1;
            spine_add_animation(&img->spine, anim_index, track_index, is_last && loop, 0.f);
        }
    }
}

static void obj_remap_animation_name(entity_t* e, ng_value_t remap_table, uint8_t no_stand) {
    if(!e->spine) return;
    if(remap_table.type != NGDictionary) {
        if(e->anim_name_remap.type == NGDictionary) {
            // reset to default if remap_table is not a dictionary
            ng_dict_clear(ng_dict(e->anim_name_remap));
        }
        return;
    }

    if(e->anim_name_remap.type == NGNull) {
        e->anim_name_remap = ng_dictionary(state->arena);
    }

    ng_dictionary_t* remap_dict = ng_dict(remap_table);
    ng_dict_iter_t iter = ng_dict_iter(remap_dict);
    ng_string_t key;
    while(ng_dict_next(&iter, &key)) {
        ng_value_t value = ng_dict_get(remap_dict, key);
        ng_dict_set(state->arena, ng_dict(e->anim_name_remap), key, value);
    }

    if (no_stand) {
        return;
    }

    if (e->walking_flag) {
        obj_play_walk(e, 0);
    } else {
        obj_play_stand(e, 0);
    }
}

static void obj_stop_walking(entity_t* self) {
    self->walking_flag = 0;
    self->walk_path.count = 0;
    self->full_walk_path.count = 0;

    self->walk_dest_dir = 0;
    self->turn_to_dir = 0;
    self->turn_timer = 0.0f;

    if (self->type == ENTITY_TYPE_ACTOR) {
        obj_play_stand(self, 0);
    }

    obj_fast_walk(self, 0);
}

static void obj_clear_animation(entity_t* e, uint8_t track_index, float mix_duration) {
    e->flags = e->flags & 0xfffffffb;
    
    if (e->sprite && e->sprite->spine.sp_anim_state) {
        spAnimationState_setEmptyAnimation(e->sprite->spine.sp_anim_state, track_index, mix_duration);
    }
}

static void obj_turn_update(entity_t* self) {
    uint8_t facing = self->facing_dir;
    uint8_t turn_to = self->turn_to_dir;

    if (facing == turn_to) {
        self->turn_to_dir = DIR_NONE;
        self->turn_timer = 0.0f;
        return;
    }

    if (turn_to == DIR_NONE)
        return;

    if ((facing == DIR_FRONT && turn_to == DIR_BACK) || (facing == DIR_BACK && turn_to == DIR_FRONT)) {
        uint8_t intermediate_dir = rnd_choose(DIR_RIGHT, DIR_LEFT);
        obj_play_stand(self, intermediate_dir);
    } else if ((facing == DIR_LEFT && turn_to == DIR_RIGHT) || (facing == DIR_RIGHT && turn_to == DIR_LEFT)) {
        obj_play_stand(self, DIR_FRONT);
    } else {
        if (!self->walking_flag)
            obj_play_stand(self, turn_to);
        else
            obj_play_walk(self, turn_to);
    }

    self->turn_timer = self->turn_time;
    if (self->facing_dir == self->turn_to_dir) {
        self->turn_to_dir = DIR_NONE;
        self->turn_timer = 0.0f;
    }
}

static void obj_face_dir(entity_t* e, uint8_t dir, uint8_t do_turn) {
    int32_t target_dir = dir;

    if (dir == DIR_NONE) {
        return obj_stop_walking(e);
    }

    if (target_dir == DIR_FLIP) {
        uint8_t current_dir = e->turn_to_dir ? e->turn_to_dir : e->facing_dir;

        switch (current_dir) {
            case DIR_RIGHT:  target_dir = DIR_LEFT; break;
            case DIR_FRONT:  target_dir = DIR_BACK; break;
            case DIR_LEFT:  target_dir = DIR_RIGHT; break;
            default: target_dir = DIR_LEFT; break;
        }
    }

    if (e->spine) {
        obj_clear_animation(e, 1, 0);
        obj_clear_animation(e, 2, 0);
    }

    if (do_turn == 2 && e->turn_time > 0.0f) {
        e->turn_to_dir = target_dir;
        obj_turn_update(e);
    } else {
        e->facing_dir = target_dir;
        e->turn_to_dir = DIR_NONE;
        e->turn_timer = 0.0f;

        if (!e->walking_flag) {
            obj_play_stand(e, target_dir);
        } else {
            obj_play_walk(e, target_dir);
        }
    }

    if (!e->talking_flag) {
        obj_stop_talking_animation(e);
    } else {
        obj_start_talking_animation(e, 0);
    }
}

static float* obj_attach_matrix(entity_t* self, float* outMatrix) {
    // Compute absolute translation position in world space
    float posX = (self->render_offset.x + self->offset.x) + self->pos.x;
    float posY = (self->offset.y + self->render_offset.y) * self->scale.y + self->pos.y;

    // Retrieve wind influence on rotation if room context exists
    float windAngle = 0.0f;
    if (self->room) {
        windAngle = room_wind_rotation(self->room, &self->room_windfactor);
    }

    // Compute total combined rotation angle in radians
    float totalRotationDeg = self->rotate_motor.float_value + self->room_rotation + windAngle;
    float rotationRad = totalRotationDeg * DEG_TO_RAD;

    // Compute combined horizontal scale (apply X flipping sign bit if flag is set)
    float scaleX = self->scale.x;
    if (self->entity_flipped_x) {
        scaleX = -scaleX;
    }
    scaleX *= self->room_scale.x * self->master_scale.x;

    // Compute combined vertical scale
    float scaleY = self->scale.y * self->room_scale.y * self->master_scale.y;

    float cosA = cosf(rotationRad);
    float sinA = sinf(rotationRad);

    outMatrix[0]  = scaleX * cosA;
    outMatrix[1]  = scaleX * sinA;
    outMatrix[2]  = 0.0f;
    outMatrix[3]  = 0.0f;

    outMatrix[4]  = -scaleY * sinA;
    outMatrix[5]  = scaleY * cosA;
    outMatrix[6]  = 0.0f;
    outMatrix[7]  = 0.0f;

    outMatrix[8]  = 0.0f;
    outMatrix[9]  = 0.0f;
    outMatrix[10] = 1.0f;
    outMatrix[11] = 0.0f;

    outMatrix[12] = posX;
    outMatrix[13] = posY;
    outMatrix[14] = 0.0f;
    outMatrix[15] = 1.0f;

    return outMatrix;
}

static uint8_t obj_sprite_spine_sprite_attach_position(ng_spine_t* self, ng_string_t name, ng_point_t* outPos) {
    // TODO:
    if (!name.size) {
        outPos->x = 0.0f;
        outPos->y = 0.0f;
        return 0;
    }

    // int lockResult = mtx_lock(&self->_mutex);
    // if (lockResult != 0) {
    //     std_Throw_C_error(lockResult);
    // }

    uint8_t success = 0;
    // GGDictionary* attachPointsDict = self->_ggspine_data ? self->_ggspine_data->_attach_points : NULL;
    // GGObject* attachEntry = NULL;

    // if (attachPointsDict) {
    //     attachEntry = GGDictionary_objectForKey(attachPointsDict, name, NULL);
    // }

    // if (!attachPointsDict || !attachEntry) {
    //     success = GGSpineSprite_slotPos(self, name, outPos, false);
    // } 
    // else if (GGObject_baseType(attachEntry->_objectType) == 3) {
    //     GGObject** iter = *(GGObject***)((char*)attachEntry + 0x18); // Array begin
    //     GGObject** end  = *(GGObject***)((char*)attachEntry + 0x20); // Array end

    //     while (iter != end) {
    //         GGObject* item = *iter;
    //         int32_t itemType = GGObject_baseType(item->_objectType);

    //         // Item is String (Type 1) or Name/Symbol (Type 2)
    //         if (itemType == 1 || itemType == 2) {
    //             if (GGSpineSprite_slotPos(self, (GGString*)item, outPos, false)) {
    //                 success = 1;
    //                 break;
    //             }
    //         } 
    //         // Item is Dictionary definition (Type 4) with extended properties
    //         else if (itemType == 4) {
    //             GGString* slotName = GGDictionary_stringForKey(item, "slot", NULL);
    //             bool alwaysVisible = GGDictionary_boolForKey(item, "alwaysVisible", false);

    //             if (GGSpineSprite_slotPos(self, slotName, outPos, alwaysVisible)) {
    //                 // Apply offset specified in dictionary entry
    //                 GGPoint offset = { 0.0f, 0.0f };
    //                 GGPoint zeroDefault = { 0.0f, 0.0f };
    //                 GGDictionary_pointForKey(item, &offset, "offset", zeroDefault);

    //                 outPos->x += offset.x;
    //                 outPos->y += offset.y;
    //                 success = 1;
    //                 break;
    //             }
    //         } 
    //         else {
    //             break;
    //         }

    //         iter++;
    //     }

    //     // If array iteration ended without finding a valid slot fallback
    //     if (iter == end && !success) {
    //         success = GGSpineSprite_slotPos(self, name, outPos, false);
    //     }
    // } else {
    //     fprintf(stderr, "GGSpineSprite: Invalid attachments for '%.*s'\n", name.size, name.data);
    //     outPos->x = 0.0f;
    //     outPos->y = 0.0f;
    //     success = 0;
    // }

    // Unlock thread mutex
    // mtx_unlock(&self->_mutex);

    return success;
}

static void ps_attached_emitter_position(attached_emitter_t* self, ng_point_t pos, ng_point_t scale, float rotation) {
    particle_system_t* emitter = self->emitter;
    if (!emitter) {
        return;
    }

    ng_point_t effectiveScale;
    effectiveScale.x = scale.x * self->size;
    effectiveScale.y = scale.y * self->size;

    float effectiveRotation = rotation + self->angle;

    ng_point_t finalPos;
    finalPos.x = pos.x + (self->offset.x * effectiveScale.x);
    finalPos.y = pos.y + (self->offset.y * effectiveScale.y);

    ps_particle_system_position(emitter, finalPos, effectiveScale, effectiveRotation);
}

static void attached_emitter_wind(attached_emitter_t* this, ng_point_t wind) {
    particle_system_t* emitter = this->emitter;
    if (emitter)
        ps_particle_system_wind(emitter, wind);
}


static ng_point_t* obj_attach_position(entity_t* self, ng_point_t* outPos, ng_string_t attachPoint, const float* matrix, uint8_t* attachPointActive) {
    outPos->x = self->pos.x;
    outPos->y = self->pos.y;
    
    bool isActive = true;

    if (self->sprite && self->spine && attachPoint.size) {
        ng_point_t localPos = (ng_point_t){ 0.0f, 0.0f };
        
        isActive = obj_sprite_spine_sprite_attach_position(&self->sprite->spine, attachPoint, &localPos);

        if (isActive) {
            outPos->x = (localPos.x * matrix[0]) + (localPos.y * matrix[4]) + matrix[12];
            outPos->y = (localPos.x * matrix[1]) + (localPos.y * matrix[5]) + matrix[13];
        }
    }

    if (attachPointActive) {
        *attachPointActive = (uint8_t)isActive;
    }

    return outPos;
}

static void attached_emitter_update(attached_emitter_t* self, float delta, uint8_t alive) {
    particle_system_t* emitter = self->emitter;
    if (!emitter) {
        return;
    }

    if (ps_particle_system_is_stopped(emitter)) {
        attached_emitter_free(self);
        return;
    }

    ps_particle_system_die(self->emitter, !alive);
    ps_particle_system_update(self->emitter, delta);
}

static void obj_update_emitter_with_matrix(entity_t* self, int32_t slot, float delta, const float* matrix, ng_point_t wind) {
    attached_emitter_t* attachedEmitter = &self->attached_emitters[slot];

    if (!attachedEmitter->emitter)
        return;

    ng_point_t attachPos;
    uint8_t isVisible;
    obj_attach_position(self, &attachPos, attachedEmitter->attach_point, matrix, &isVisible);

    ng_point_t combinedScale;
    combinedScale.x = self->room_scale.x * self->scale.x;
    combinedScale.y = self->room_scale.y * self->scale.y;

    float roomRotation = self->room_rotation;
    ps_attached_emitter_position(attachedEmitter, attachPos, combinedScale, roomRotation);
    attached_emitter_wind(attachedEmitter, wind);
    attached_emitter_update(attachedEmitter, delta, isVisible);
}

static void obj_update_emitter(entity_t* self, int32_t slot, float delta) {
    if (!self->attached_emitters[slot].emitter) {
        return;
    }

    float transformMatrix[16];
    obj_attach_matrix(self, transformMatrix);

    ng_point_t wind = (ng_point_t){ 0.0f, 0.0f };

    if (self->room) {
        float windAngleRad = self->room->wind_angle * DEG_TO_RAD;
        float windSpeed    = self->room->wind_speed;

        wind.x = cosf(windAngleRad) * windSpeed * self->room_windfactor.x;
        wind.y = sinf(windAngleRad) * windSpeed * self->room_windfactor.y;
    }

    obj_update_emitter_with_matrix(self, slot, delta, transformMatrix, wind);
}

static void obj_create_emitter(entity_t* e, uint32_t slot) {
    if (e->attached_emitters[slot].emitter) {
        return;
    }

    particle_system_t* particle_system = ps_new_with_name(e->emitter_data.name, 0);
    e->attached_emitters[slot].emitter = particle_system;

    ps_render_group(particle_system, e->render_group);
    ps_emitter_type(particle_system, e->emitter_data.type);

    uint32_t emitter_count = ng_arrlenu(particle_system->emitters);
    for (uint32_t i = 0; i < emitter_count; ++i)  {
        particle_emitter_t* emitter = particle_system->emitters[i];
        if (!emitter) continue;

        emitter->line_position.p1 = e->hotspot.p1;
        emitter->line_position.p2 = e->hotspot.p2;

        emitter->max_particles = (float)(emitter->max_particles) * e->emitter_data.count_factor;
        particle_emitter_setup_arrays(emitter); // the arrays must fit the scaled max_particles

        emitter->particle_lifespan.x *= e->emitter_data.lifetime_factor;
        emitter->particle_lifespan.y *= e->emitter_data.lifetime_factor;
    }

    e->attached_emitters[slot].flags = 0x1000;
    e->attached_emitters[slot].size = 1.0f;
    e->attachment_types |= 0x1000;
    obj_update_emitter(e, slot, 0);

}

static void obj_start_emitter(entity_t* e) {
    if (e->type != ENTITY_TYPE_EMITTER) {
        return;
    }

    for (uint32_t slot = 0; slot < MAX_ATTACHED_EMITTERS; ++slot) {
        attached_emitter_t* attached = &e->attached_emitters[slot];
        if (!attached->emitter) {
            obj_create_emitter(e, slot);
            if (attached->emitter) {
                attached->flags = 0x1000;
                ps_particle_system_restart(attached->emitter);
                ps_particle_system_fast_forward(attached->emitter, e->emitter_data.prime);
                break;
            }
        }
    }
}

static void obj_set_room_position(entity_t* this, ng_point_t new_pos, uint8_t skip_scale_and_triggers) {
    this->pos = new_pos;

    if (skip_scale_and_triggers) {
        return;
    }

    if (this->type == ENTITY_TYPE_ACTOR) {
        float current_scale = 1.0f;

        if (this->room) {
            current_scale = room_scale_at_pos(this->room, new_pos);
        }

        if (current_scale <= 0.0f) {
            current_scale = 1.0f;
        }

        this->scale.x = current_scale;
        this->scale.y = current_scale;

        obj_check_triggers(this, true);
    }

    obj_update_zsort(this);
}

static ng_point_t* obj_room_position(const entity_t* e, ng_point_t* out_point) {
    if (!e || !out_point) return NULL;

    if (e->type == ENTITY_TYPE_TRIGGER) {
        ng_quad_t quad;
        obj_hotspot(e, &quad);

        out_point->x = (quad.p1.x + quad.p2.x + quad.p3.x + quad.p4.x) * 0.25f;
        out_point->y = (quad.p1.y + quad.p2.y + quad.p3.y + quad.p4.y) * 0.25f;
        return out_point;
    }

    *out_point = e->pos;
    return out_point;
}

static ng_point_t obj_camera_offset(entity_t* e) {
    return (ng_point_t) {
        e->camera_offset.x * e->scale.x,
        e->camera_offset.y * e->scale.y
    };
}

static void obj_create_images(arena_t* arena, entity_t* entity) {
    // type: 3: prop, 4: spot, trigger: 5, emitter: 7
    int is_spine = ng_dict_int(ng_dict(entity->j_dict), NG_STRING("spine"));
    int is_emitter = ng_dict_int(ng_dict(entity->j_dict), NG_STRING("emitter"));

    entity->sprite = NULL;

    ng_array_t *anims = ng_dict_arr(ng_dict(entity->j_dict), NG_STRING("animations"));
    if(!anims) {
        return;
    }

    if (is_spine) {
        entity->flags &= 0xfffeffff;
        ng_string_t spine_file = ng_dict_str(ng_dict(entity->j_dict), NG_STRING("spinefile"));
        if(!spine_file.size) {
            return;
        }
        obj_load_spine(arena, spine_file, entity);

        float spine_scale = ng_dict_float(ng_dict(entity->j_dict), NG_STRING("spinescale"));
        if(spine_scale > 0.f) {
            entity->room_scale.x = spine_scale;
            entity->room_scale.y = spine_scale;
        }

        // Only looping animations are registered
        for(uint32_t i = 0; i < ng_arr_count(anims); i++) {
            ng_dictionary_t *anim = ng_arr_dict(anims, i);
            ng_string_t name = ng_dict_str(anim, NG_STRING("name"));
            if(!name.size || !ng_dict_int(anim, NG_STRING("loop"))) {
                continue;
            }
            if(entity->state_loop_dict.type == NGNull) {
                entity->state_loop_dict = ng_dictionary(arena);
            }
            ng_dict_set(arena, ng_dict(entity->state_loop_dict), name, ng_integer(1));
        }
        // TODO: add to render group, spine timeScale(room_timescale)
    } else if(!is_emitter) {
        ng_value_t v_anims = ng_dict_get(ng_dict(entity->j_dict), NG_STRING("animations"));
        float fps = entity->fps > 0 ? (float)entity->fps : 15.f;
        entity->sprite = anim_sprite_new_with_animations_array(fps, v_anims, entity->sheet, (ng_string_t){0});
        entity->is_animated_sprite = 1;
        entity->sprite->anim_sprite.user_object = entity;
        // TODO: shader from shader_descriptor, add to render group
    }
}

static void obj_render_attachments(entity_t* e, uint32_t type, color_t room_color) {
    if (e->hidden || !(e->attachment_types & type))
        return;

    sgl_push_matrix();
    sgl_push_matrix();

    // Calculate world translation
    ng_point_t entity_pos;
    entity_pos.x = e->offset.x + e->render_offset.x + e->pos.x;
    entity_pos.y = e->offset.y + e->render_offset.y + e->pos.y;
    sgl_translate(entity_pos.x, entity_pos.y, 0.0f);

    // Calculate rotation
    float total_rotation = e->rotate_motor.float_value + e->room_rotation;
    sgl_rotate(total_rotation, 0.0f, 0.0f, 1.0f);

    // Calculate composite scale
    ng_point_t total_scale;
    total_scale.x = e->room_scale.x * e->scale.x * e->master_scale.x;
    total_scale.y = e->scale.y * e->room_scale.y * e->master_scale.y;
    sgl_scale(total_scale.x, total_scale.y, 1.0f);

    // -------------------------------------------------------------------------
    // TODO: Render Attached Sprites (Render Nodes)
    // -------------------------------------------------------------------------
    // for (int i = 0; i < 4; ++i)  {
    //     AttachedSprite* att = &e->attached_sprites[i];
    //     if (att->sprite && (att->flags & type)) 
    //     {
    //         sgl_push_matrix();
    //         sgl_translate(att->offset);

    //         // Blend room color with entity alpha
    //         ng_color_t color = {
    //             room_color.red, 
    //             room_color.green, 
    //             room_color.blue, 
    //             e->entity_color.alpha
    //         };

    //         att->sprite->setColor(&color); // vtable + 0x118
    //         att->sprite->render();         // vtable + 0x0a0

    //         sgl_pop_matrix();
    //     }
    // }

    sgl_pop_matrix();

    for (int i = 0; i < MAX_ATTACHED_EMITTERS; ++i)  {
        attached_emitter_t* att = &e->attached_emitters[i];
        if (att->emitter && (att->flags & type))  {
            sgl_push_matrix();

            // components below 1/255 or above 254/255 are snapped to 0 or 1
            float comps[4] = { room_color.r, room_color.g, room_color.b, e->color.a };
            for (int k = 0; k < 4; ++k) {
                if (!(0.00392156886f <= comps[k])) comps[k] = 0.0f;
                else if (!(comps[k] <= 0.996078432f)) comps[k] = 1.0f;
            }

            ps_particle_system_color(att->emitter, (color_t){comps[0], comps[1], comps[2], comps[3]});
            ps_particle_system_render(att->emitter, (ng_point_t){0.0f, 0.0f});

            sgl_pop_matrix();
        }
    }

    // -------------------------------------------------------------------------
    // Render Attached UI / Speech Images (GameImage)
    // -------------------------------------------------------------------------
    ng_point_t scr_size;
    scene_screen_size(&scr_size, LAYOUT_POINTS);

    for (int i = 0; i < MAX_ATTACHED_IMAGES; ++i) {
        attached_image_t* att = &e->attached_images[i];
        if (att->image && (att->flags & type)) {
            // Calculate image world position
            ng_point_t img_pos;
            img_pos.x = e->offset.x + e->pos.x + e->render_offset.x + att->offset.x;
            img_pos.y = e->offset.y + e->pos.y + e->render_offset.y + (att->offset.y * e->scale.y);

            // Project to screen space
            ng_point_t screen_pos = room_to_screen(img_pos, CAM_OPT_TRANSLATE);

            // Clamp position inside safe sayline margins if flag 0x100000 is active
            if (att->flags & FLAG_CLAMP_SAYLINE_MARGIN) {
                float half_w = att->image_size.x * 0.5f;
                float half_h = att->image_size.y * 0.5f;

                float min_x = state->settings.SAFE_SAYLINE_MARGIN.x;
                float max_x = scr_size.x - state->settings.SAFE_SAYLINE_MARGIN.x;
                screen_pos.x = NG_CLAMP(screen_pos.x, min_x + half_w, max_x - half_w);

                float min_y = state->settings.SAFE_SAYLINE_MARGIN.y;
                float max_y = scr_size.y - state->settings.SAFE_SAYLINE_MARGIN.y;
                screen_pos.y = NG_CLAMP(screen_pos.y, min_y + half_h, max_y - half_h);
            }

            // Set matrix to screen space translation & render
            sgl_push_matrix();
            sgl_load_identity();
            sgl_translate(screen_pos.x, screen_pos.y, 0.0f);
            gfx_draw_image(att->image, (ng_point_t){0, 0}, e->entity_flipped_x);
            sgl_pop_matrix();
        }
    }

    sgl_pop_matrix();
}

static void obj_stop_all_motors(entity_t* e) {
    e->alpha_motor.enabled = 0;
    e->rotate_motor.enabled = 0;
    e->rotate_motor.float_value = 0.0f;
    e->scale_motor.enabled = 0;
    e->offset_motor.enabled = 0;
    e->pos_motor.enabled = 0;
}

static void obj_set_costume(entity_t *e, ng_string_t filename, ng_string_t sheetname, uint8_t spine) {
    if (!filename.size) {
        // GGRelease(this->costume_sheet);
        // GGRelease(this->costume_name); 
        // GGRelease(this->sprite);       
        // GGRelease(this->spine_skin);   
        e->costume_sheet = (ng_string_t){0,0};
        e->costume_name = (ng_string_t){0,0};
        e->sprite = 0;
        e->spine_skin = (ng_string_t){0,0};

        obj_stop_all_motors(e);
        obj_play_stand(e, 0);
        return;
    }

    // CASE 2: Apply a new costume
    obj_stop_all_motors(e);
    e->offset.x = 0.0f;
    e->offset.y = 0.0f;

    ng_string_t costumeName = filename;

    if (!spine) {
        e->spine = 0;
        e->is_animated_sprite = 1;

        if (filename.size) {
            str_find_result_t res = str_find(filename, ':');
            if (res.found) {
                costumeName = (ng_string_t){filename.data + res.index + 1, filename.size - res.index - 1};
            } else {
                costumeName = (ng_string_t){0, 0};
            }
        }

        // Update names with reference counting (Retain/Release)
        // GGRetainRelease(&this->costume_name, costumeName);
        // GGRetainRelease(&this->costume_sheet, sheetName);

        // GGRelease(this->sprite);
        e->sprite = 0;
    } else {
        // Mode 2: Spine Animation (Skeletal 2D)
        e->spine = 1;
        e->is_animated_sprite = 0;

        // GGRetainRelease(&this->costume_name, costumeName);
        e->costume_name = costumeName;

        // GGRelease(this->spine_skin);
        e->spine_skin = (ng_string_t){0,0};
    }

    // Reset render offsets and clean up previous Spine sprite
    e->render_offset.x = 0.0f;
    e->render_offset.y = 0.0f;

    // GGRelease(this->spine_skin);
    e->spine_skin = (ng_string_t){0,0};

    // GGRelease(this->spine_sprite);
    e->sprite = 0;

    // Recreate sprite visually if entity is active in the current room
    if (obj_is_in_current_room(e) || e->screen_space) {
        obj_create_sprite(e);
    }
}

static void obj_find_mouth(entity_t* this) {
    // Clear mouth-related bitflags (bits 8-11: 0xFFFFF0FF)
    this->flags &= 0xFFFFF0FF;

    if (obj_has_animation(this, NG_STRING("front/mouths/1")) || 
        obj_has_animation(this, NG_STRING("back/mouths/1"))  || 
        obj_has_animation(this, NG_STRING("right/mouths/1"))) {
        this->flags |= 0x800; // Flag bit 11: Uses animated mouth clips
        return;
    }

    bool hasMissingAttachment = false;

    obj_set_mouth_frames(this, NG_STRING("MOUTH1"));

    // Check if FRONT_MOUTH attachments 1 through 6 exist
    bool hasFrontMouth1 = (spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, "FRONT_MOUTH", "MOUTH1") != NULL);
    if (hasFrontMouth1) {
        for (int i = 2; i <= 6; ++i) {
            char mouthName[16];
            snprintf(mouthName, sizeof(mouthName), "MOUTH%d", i);
            if (!spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, "FRONT_MOUTH", mouthName)) {
                fprintf(stderr, "%.*s missing FRONT_MOUTH:%s\n", (int)this->sprite->spine.skin_name.size, this->sprite->spine.skin_name.data, mouthName);
                hasMissingAttachment = true;
            }
        }

        if (!hasMissingAttachment) {
            this->flags |= 0x100; // Flag bit 8: Valid complete front mouth set
        }
    }

    // Check if SIDE_MOUTH attachments 1 through 5 (or 6) exist
    bool hasSideMouth1 = (spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, "SIDE_MOUTH", "MOUTH1") != NULL);
    if (hasSideMouth1) {
        for (int i = 2; i <= 6; ++i) {
            char mouthName[16];
            snprintf(mouthName, sizeof(mouthName), "MOUTH%d", i);
            if (!spSkeleton_getAttachmentForSlotName(this->sprite->spine.sp_skel, "SIDE_MOUTH", mouthName)) {
                fprintf(stderr, "%.*s missing SIDE_MOUTH:%s\n", (int)this->sprite->spine.skin_name.size, this->sprite->spine.skin_name.data, mouthName);
                hasMissingAttachment = true;
            }
        }
    }
}

static void obj_spine_sprite_set_skin(entity_t *e, ng_string_t skin) {
    e->flags &= 0xfffffffb;
    if(!e->sprite || e->sprite->type != IMG_SPINE) return;
    spSkeleton_setSkin(e->sprite->spine.sp_skel, 0);
    
    spSkin* sp_skin = spine_get_skin_by_name(&e->sprite->spine, skin);
    if(sp_skin) {
        spSkeleton_setSkin(e->sprite->spine.sp_skel, sp_skin);
        spSkeleton_setSlotsToSetupPose(e->sprite->spine.sp_skel);
        spAnimationState_apply(e->sprite->spine.sp_anim_state, e->sprite->spine.sp_skel);
    }

    e->sprite->spine.skin_name = skin;

    obj_find_mouth(e);
    // TODO: this->_init_drawables();

    // TODO: Look up specific transform constraint for head pivot adjustments
    // spine::String constraintName("PUTRA_FRONT_HEAD_PIVOT_ADJ");
    // this->_skeleton->findTransformConstraint(constraintName);
}

// GGSpineSprite::_setSkinName
static void obj_set_skin(entity_t *e, ng_string_t skin) {
    e->spine_skin = skin;

    if(e->spine && e->sprite) {
        obj_spine_sprite_set_skin(e, skin);
    }
}

static void obj_render(entity_t* entity) {
    sgl_layer(entity->layer + 5);
    float sx = (entity->scale.x ? entity->scale.x : 1.0f) * (entity->entity_flipped_x ? -1.f : 1.f);
    float sy = entity->scale.y ? entity->scale.y : 1.0f;

    float x = (entity->pos.x + entity->offset.x);
    float y = (entity->pos.y + entity->offset.y * sy);

    sx *= state->scene.room->room_scale;
    sy *= state->scene.room->room_scale;
    sx *= entity->master_scale.x ? entity->master_scale.x : 1.0f;
    sy *= entity->master_scale.y ? entity->master_scale.y : 1.0f;
    sx *= entity->room_scale.x ? entity->room_scale.x : 1.0f;
    sy *= entity->room_scale.y ? entity->room_scale.y : 1.0f;
    
    
    sgl_push_matrix();
    sgl_translate(x, y, 0);
    sgl_scale(sx, sy, 1.0f);
    sgl_rotate(sgl_rad(entity->rotate_motor.float_value + entity->room_rotation), 0, 0, 1);

    if(!entity->hidden && !entity->deleted && entity->sprite) {
        gfx_draw_image(entity->sprite, (ng_point_t){0, 0}, entity->entity_flipped_x);
    }

    if(state->debug.show_hotspot)  {
        sgl_disable_texture();
        sgl_c3f(1.0f, 0.0f, 0.0f);
        sgl_begin_line_strip();
        sgl_v2f(entity->hotspot.p1.x, entity->hotspot.p1.y);
        sgl_v2f(entity->hotspot.p2.x, entity->hotspot.p2.y);
        sgl_v2f(entity->hotspot.p3.x, entity->hotspot.p3.y);
        sgl_v2f(entity->hotspot.p4.x, entity->hotspot.p4.y);
        sgl_v2f(entity->hotspot.p1.x, entity->hotspot.p1.y);
        sgl_end();
        sgl_enable_texture();
    }

    sgl_pop_matrix();
}

static void obj_set_blend(entity_t* this, ng_string_t anim_in, ng_string_t anim_out, float duration) {
    if (!obj_has_animation(this, anim_in)) {
        fprintf(stderr, "Blend animation %.*s not found.\n", (int)anim_in.size, anim_in.data);
        return;
    }

    if (!obj_has_animation(this, anim_out)) {
        fprintf(stderr, "Blend animation %.*s not found.\n", (int)anim_out.size, anim_out.data);
        return;
    }

    if (this->blend_dict.type == NGNull) {
        this->blend_dict = ng_dictionary(state->arena);
    }

    ng_value_t sub_dict = ng_dict_get(ng_dict(this->blend_dict), anim_in);
    if (sub_dict.type == NGNull) {
        sub_dict = ng_dictionary(state->arena);
        ng_dict_set(state->arena, ng_dict(this->blend_dict), anim_in, sub_dict);
    }

    ng_dict_set(state->arena, ng_dict(sub_dict), anim_out, ng_float(duration));

    char* spine_from = to_cstr(anim_in);
    char* spine_to = to_cstr(anim_out);

    spAnimation* from_anim = spSkeletonData_findAnimation(this->sprite->spine.sp_skel_data, spine_from);
    NG_ASSERT(from_anim != NULL);
    spAnimation* to_anim = spSkeletonData_findAnimation(this->sprite->spine.sp_skel_data, spine_to);
    NG_ASSERT(to_anim != NULL);
    spAnimationStateData_setMix(this->sprite->spine.sp_anim_data, spine_from, spine_to, duration);
}

static int32_t dir_from_angle(int32_t angle) {
    if ((uint32_t)(angle - 45) <= 90)
        return 1;

    if ((uint32_t)(angle - 135) <= 90)
        return 4;

    if ((uint32_t)(angle - 225) <= 90)
        return 2;

    return 8;
}

// Converts a 360-degree angle to a cardinal direction bitmask (1, 2, 4, 8),
// using hysteresis (side_cone) to prevent rapid direction flickering near sector boundaries.
static int32_t dir_from_angle2(int32_t angle, int32_t current_dir, int32_t side_cone) {
    // ------------------------------------------------------------------
    // Sector 1: [45° .. 135°] (around 90° - RIGHT)
    // ------------------------------------------------------------------
    if ((uint32_t)(angle - 45) <= 90) {
        if (angle >= (90 - side_cone) || !(current_dir & DIR_BACK)) {
            if (angle <= (90 + side_cone))
                return DIR_RIGHT;

            if (current_dir & DIR_FRONT)
                return DIR_FRONT;

            return DIR_RIGHT;
        }
        return DIR_BACK;
    }

    // ------------------------------------------------------------------
    // Sector 2: [135° .. 225°] (around 180° - FRONT)
    // ------------------------------------------------------------------
    if ((uint32_t)(angle - 135) <= 90) {
        if (angle >= (180 - side_cone) || !(current_dir & DIR_RIGHT)) {
            if (angle <= (180 + side_cone))
                return DIR_FRONT;

            if (current_dir & DIR_LEFT)
                return DIR_LEFT;

            return DIR_FRONT;
        }
        return DIR_RIGHT;
    }

    // ------------------------------------------------------------------
    // Sector 4: [< 45° or > 315°] (around 0°/360° - BACK)
    // ------------------------------------------------------------------
    if ((uint32_t)(angle - 225) > 90) {
        if (angle > 315 && angle < (360 - side_cone) && (current_dir & DIR_LEFT))
            return DIR_LEFT;

        if (angle <= side_cone || angle >= 45 || !(current_dir & DIR_RIGHT))
            return DIR_BACK;

        return DIR_RIGHT;
    }

    // ------------------------------------------------------------------
    // Sector 3: [225° .. 315°] (around 270° - LEFT)
    // ------------------------------------------------------------------
    if (angle < (270 - side_cone) && (current_dir & DIR_BACK))
        return DIR_BACK;

    if (angle <= (270 + side_cone) || !(current_dir & DIR_FRONT))
        return DIR_LEFT;

    return DIR_FRONT;
}

static void obj_lock_facing(entity_t* self, uint8_t dir) {
    if (self->lock_facing_dir == dir)
        return;

    self->lock_facing_dir = dir;

    if (dir) {
        uint8_t d = (uint8_t)dir;
        if (d & 4)
            self->facing_dir = 4;
        else if (d & 1)
            self->facing_dir = 1;
        else if (d & 2)
            self->facing_dir = 2;
        else if (d & 8)
            self->facing_dir = 8;

        self->walk_dest_dir = 0;
    }

    if (!self->walking_flag) {
        obj_play_stand(self, 0);
        return;
    }

    float angle = atan2f(self->walk_dest.x - self->pos.x,
                         self->walk_dest.y - self->pos.y) * 57.2957764f;

    if (angle < 0.0f) {
        angle += 360.0f;
    }

    self->facing_dir = dir_from_angle((int32_t)angle);
    obj_play_walk(self, 0);
}

static void obj_face_angle(entity_t* e, int32_t angle, int32_t do_turn) {
    return obj_face_dir(e, dir_from_angle(angle), do_turn);
}

static void obj_face_position(entity_t* e, ng_point_t pos, int32_t flag) {
    float dx = pos.x - e->pos.x;
    float dy = pos.y - e->pos.y;

    float dist_sq = (dx * dx) + (dy * dy);
    float dist = sqrtf(dist_sq);

    if (dist <= 1.0f) {
        return;
    }

    float angle = atan2f(dx, dy) * 57.2957764f;
    if (angle < 0.0f) {
        angle += 360.0f;
    }

    obj_face_angle(e, (int32_t)angle, flag);
}

static ng_point_t obj_use_pos(entity_t* e) {
    if (e->type != ENTITY_TYPE_ACTOR) {
        return (ng_point_t){
            e->pos.x + e->use_pos.x + e->offset.x,
            e->pos.y + e->use_pos.y + e->offset.y
        };
    }

    if (e->use_pos.x == 0.0f && e->use_pos.y == 0.0f) {
        return (ng_point_t){
            e->pos.x + e->offset.x,
            e->pos.y + e->offset.y
        };
    }

    return e->use_pos;
}

static ng_point_t obj_use_pos_from(entity_t* e, ng_point_t for_talking, uint8_t offset_mode, int32_t* out_facing_dir) {
    float dx = for_talking.x - e->pos.x;
    float dy = for_talking.y - e->pos.y;

    float angle_deg = atan2f(dx, dy) * 57.2957764f;
    if (angle_deg < 0.0f) {
        angle_deg += 360.0f;
    }

    if (fabsf(dx) < 1.0f && fabsf(dy) < 1.0f) {
        return for_talking;
    }

    uint32_t mode_index = (uint32_t)offset_mode ^ 1;
    ng_point_t offset = mode_index == 0 ? e->talk_dist : e->give_dist;

    // determine relative cardinal direction sector from the computed angle
    int32_t sector_dir = dir_from_angle((int32_t)angle_deg);
    ng_point_t result = for_talking;

    // calculate target position and set opposite facing direction (*out_facing_dir)
    switch (sector_dir) {
        case 8: // Target is South -> Stand South of entity, face North (4)
            if (out_facing_dir) *out_facing_dir = 4;
            result.x = e->pos.x;
            result.y = e->pos.y + offset.y;
            break;

        case 4: // Target is North -> Stand North of entity, face South (8)
            if (out_facing_dir) *out_facing_dir = 8;
            result.x = e->pos.x;
            result.y = e->pos.y - offset.y;
            break;

        case 1: // Target is West -> Stand West of entity, face East (2)
            if (out_facing_dir) *out_facing_dir = 2;
            result.x = e->pos.x + offset.x;
            result.y = e->pos.y;
            break;

        case 2: // Target is East -> Stand East of entity, face West (1)
            if (out_facing_dir) *out_facing_dir = 1;
            result.x = e->pos.x - offset.x;
            result.y = e->pos.y;
            break;

        default: // Fallback for unhandled angles/diagonals
            result = for_talking;
            break;
    }

    return result;
}

static ng_point_t obj_use_pos2(entity_t* this) {
    if (this->use_pos2.x == 0.0f && this->use_pos2.y == 0.0f) {
        return this->use_pos2;
    }

    if (this->type != ENTITY_TYPE_ACTOR) {
        return (ng_point_t){
            .x = this->use_pos2.x + this->pos.x + this->offset.x,
            .y = this->use_pos2.y + this->pos.y + this->offset.y
        };
    }

    if (this->use_pos2.x == 0.0f && this->use_pos2.y == 0.0f) {
        return (ng_point_t){
            .x = this->pos.x + this->offset.x,
            .y = this->pos.y + this->offset.y
        };
    }

    return this->use_pos2;
}

static void obj_set_use_pos(entity_t* this, ng_point_t pos, int32_t dir) {
    this->use_pos.x = pos.x;
    this->use_pos.y = pos.y;
    
    if (dir)
        this->use_dir = dir;
}

static void obj_set_use_pos2(entity_t* this, ng_point_t pos, int32_t dir) {
    this->use_pos2.x = pos.x;
    this->use_pos2.y = pos.y;
    
    if (dir)
        this->use_dir2 = dir;
}

static ng_point_t path_first_point(ng_polygon_t* path, ng_point_t default_pt) {
    if (path->count == 0) {
        return default_pt;
    }
    return path->points[0];
}

static ng_point_t path_remove_first_point(ng_polygon_t* path, ng_point_t default_pt) {
    ng_point_t first_point = path_first_point(path, default_pt);
    for (uint32_t i = 1; i < path->count; ++i) {
        path->points[i - 1] = path->points[i];
    }
    path->count--;
    return first_point;
}

static void _obj_arrived(entity_t* this) {
    if (this->walk_path.count == 0)  {
        this->has_arrived = 1;
        this->full_walk_path.count = 0;

        if (this->walk_dest_dir) {
            obj_face_dir(this, this->walk_dest_dir, 1);
            this->turn_to_dir = 0;
        }

        obj_stop_walking(this);
        return;
    }

    ng_point_t next_waypoint = path_remove_first_point(&this->walk_path, this->pos);
    _obj_walk_to(this, next_waypoint, this->walk_dest_dir);
}

static void _obj_walk_to(entity_t* e, ng_point_t dest_pos, int32_t final_dir) {
    e->walk_dest = dest_pos;
    e->walk_dest_dir = final_dir;
    e->walk_step = (ng_point_t){ 0.0f, 0.0f };

    float dx = dest_pos.x - e->pos.x;
    float dy = dest_pos.y - e->pos.y;

    float angle_deg = atan2f(dx, dy) * 57.2957764f; // Radians to degrees (180 / PI)
    if (angle_deg < 0.0f) {
        angle_deg += 360.0f;
    }

    // arrival check: if already within 1 pixel of target, trigger arrival callback
    if (fabsf(dx) < 1.0f && fabsf(dy) < 1.0f) {
        _obj_arrived(e);
        return;
    }

    int32_t move_dir = dir_from_angle2((int32_t)angle_deg, e->facing_dir, 0x25);

    float speed = (move_dir == DIR_FRONT || move_dir == DIR_BACK) ? e->walk_speed.y : e->walk_speed.x;

    // compute per-frame movement velocity vector (_walk_step)
    float angle_rad = angle_deg * 0.0174532924f; // Degrees to radians (PI / 180)
    e->walk_step.x = sinf(angle_rad) * speed;
    e->walk_step.y = cosf(angle_rad) * speed;

    if (e->walking_flag && move_dir == e->facing_dir) {
        return;
    }

    obj_face_dir(e, move_dir, 2);
    e->walking_flag = 1;

    if (e->turn_timer == 0.0f) {
        obj_play_walk(e, 0);
    }
}

static void path_copy(ng_polygon_t* dest, ng_polygon_t* src) {
    dest->count = src->count;
    for (uint32_t i = 0; i < src->count; ++i) {
        dest->points[i] = src->points[i];
    }
}

static void obj_walk_to(entity_t* this, ng_point_t target_pos, int32_t dest_dir) {
    if (!this->room) {
        return;
    }

    ng_value_t script_result = vm_call_root_func(NG_STRING("_receiveActorWalkTo"), this->table, ng_point(target_pos.x, target_pos.y), 0);
    int32_t walk_allowed = to_int(script_result);

    if (walk_allowed) {
        if (!state->debug.ignore_walkbox_set && this->use_walkbox_set) {
            ng_point_t start_pos = this->pos;
            bool use_default_dir = (dest_dir == 0x10);

            ng_point_t next_waypoint = { (float)(int32_t)target_pos.x, (float)(int32_t)target_pos.y };
            room_find_walk_path(&this->walk_path, this->room, this->use_walkbox_set, start_pos, next_waypoint, use_default_dir);

            if (this->walk_path.count) {
                path_copy(&this->full_walk_path, &this->walk_path);
                this->walk_dest_final = target_pos;

                ng_point_t default_pt = (ng_point_t){ -1234700.f, -1234700.f };
                path_remove_first_point(&this->walk_path, default_pt);
                ng_point_t first_waypoint = path_first_point(&this->walk_path, default_pt);

                int32_t target_dir = (dest_dir != 0x10) ? dest_dir : 0;
                _obj_walk_to(this, first_waypoint, target_dir);
            }
        } else {
            _obj_walk_to(this, target_pos, dest_dir);
        }
    } 
    else {
        vm_call_root_func(NG_STRING("_receiveActorWalkToAbort"), 0);
    }
}

static ng_point_t obj_center_hotspot(entity_t* e) {
    ng_quad_t hotspot;
    obj_hotspot(e, &hotspot);

    ng_point_t point;
    point.x = (hotspot.p1.x + hotspot.p2.x + hotspot.p3.x + hotspot.p4.x) * 0.25f;
    point.y = (hotspot.p1.y + hotspot.p2.y + hotspot.p3.y + hotspot.p4.y) * 0.25f;
    return point;
}

static void obj_lip_sync_data(entity_t* e, ng_value_t data) {
    if (e->lip_sync_data) {
        ng_arrfree(e->lip_sync_data);
    }
    e->lip_sync_data = NULL;
    e->talk_counter = 0.0f;

    if (data.type != NGArray) {
        return;
    }

    ng_array_t* arr = ng_arr(data);
    uint32_t count = ng_arr_count(arr);
    ng_arrsetlen(e->lip_sync_data, count+1);

    int32_t valid_entries = 0;

    for (uint32_t i = 0; i < count; ++i) {
        int32_t sec = 0;
        int32_t frac = 0;
        char viseme_char = 0;

        if (sscanf((char*)ng_arr_str(arr, i).data, "%d.%d\t%c", &sec, &frac, &viseme_char) == 3) {
            float time_in_sec = (float)sec + ((float)frac / 100.0f);

            ng_lip_sync_data_t* entry = &e->lip_sync_data[valid_entries];
            entry->time = time_in_sec;
            entry->mouth = viseme_char;

            valid_entries++;
        }
    }

    if (valid_entries > 0) {
        e->lip_sync_data[valid_entries].time = 0.0f;
        e->lip_sync_data[valid_entries].mouth = 0;
        e->lip_sync_start_time = 0.0f;
    } else {
        if (e->lip_sync_data) {
            ng_arrfree(e->lip_sync_data);
        }
        e->lip_sync_data = NULL;
    }
}

static void obj_exit_room(entity_t* e) {
    e->last_triggers_mask = 0;
    obj_stop_all_motors(e);
    obj_stop_walking(e);
    stop_talking(e);
    // TODO: obj_delete_all_attachments(e);

    ng_value_t entity_table = e->table;
    if (entity_table.type == NGNull) {
        return;
    }

    ng_string_t event_name = (e->type == ENTITY_TYPE_ACTOR) ? NG_STRING("_receiveExitActor") : NG_STRING("_receiveExitObject");
    vm_call_root_func(event_name, entity_table, 0);
}

static void obj_reset_animation_state(entity_t* e) {
    // TODO:
    // GGGraphics::SharedObject()->_device->waitForTasks(_taskGroup);
    // _taskGroup = 0;

    // std::lock_guard<std::recursive_mutex> lock(_mutex);

    if (!(e->flags & 0x08))
        return;

    e->flags &= ~0x08; // Reinitialisation du bit

    float time_scale = e->sprite->spine.sp_anim_state ? e->sprite->spine.sp_anim_state->timeScale : 1.0f;

    if (e->sprite->spine.sp_anim_state) {
        e->sprite->spine.sp_anim_state->userData = NULL;
    }

    // delete e->_clipper;
    // e->_clipper = NULL;

    // for (GGSpineDrawable* drawable : e->_spine_drawables) {
    //     GGRelease(drawable);
    // }
    // e->_spine_drawables.clear();

    // e->_render_list.clear();

    spAnimationState_dispose(e->sprite->spine.sp_anim_state);
    spSkeleton_dispose(e->sprite->spine.sp_skel);
    spAnimationStateData_dispose(e->sprite->spine.sp_anim_data);

    e->sprite->spine.sp_anim_data = spAnimationStateData_create(e->sprite->spine.sp_skel_data);
    e->sprite->spine.sp_anim_data->defaultMix = 0.0f;

    e->sprite->spine.sp_skel = spSkeleton_create(e->sprite->spine.sp_skel_data);
    e->sprite->spine.sp_skel->x = 0.0f;
    e->sprite->spine.sp_skel->y = 0.0f;

    e->sprite->spine.sp_anim_state = spAnimationState_create(e->sprite->spine.sp_anim_data);
    e->sprite->spine.sp_anim_state->listener = _spine_event_listener;
    e->sprite->spine.sp_anim_state->userData = (void*)(uintptr_t)&e->sprite->spine;
    e->sprite->spine.sp_anim_state->timeScale = time_scale;

    obj_spine_sprite_set_skin(e, e->sprite->spine.skin_name.size ? e->sprite->spine.skin_name : e->key);
    // TODO: obj_apply_blends(e);
}

static void obj_reset_animation(entity_t* e) {
    if (!e->spine || !e->sprite)
        return;

    obj_reset_animation_state(e);

    if (e->type != ENTITY_TYPE_ACTOR)
        return;

    if (!e->walking_flag) {
        obj_play_stand(e, 0);
    } else {
        obj_play_walk(e, 0);
    }

    if (e->has_empty_anim) {
        obj_play_spine_anim_with_track(e, 1, NG_STRING("empty"), 0.0f, 1.0f, 0, 0.4f);
    }
}

static void obj_update_talking(entity_t* e, float elapsed_s) {
    if ((!e->spine && !e->sprite)) // TODO: || (e->sprite && !e->isAnimatedSprite))
        return;

    e->talk_counter -= elapsed_s;
    e->lip_sync_start_time += elapsed_s;

    if (e->talk_counter > 0.0f || e->no_talk_anim)
        return;

    if (!e->lip_sync_data) {
        e->talk_counter = 0.1f;
        state->rand_seed = state->rand_seed * 0x343fd + 0x269ec3;
        int32_t randomFrame = ((state->rand_seed >> 16) % 5) + 1;

        obj_set_talk_frame(e, randomFrame);
        return;
    }

    const ng_lip_sync_data_t* entry = e->lip_sync_data;
    int32_t currentPhoneme = 'A';

    while (entry->mouth != 0) {
        if (e->lip_sync_start_time <= entry->time) {
            int32_t frame = 1;

            switch (currentPhoneme) {
                case 'B':
                case 'G':
                    frame = 2;
                    break;
                case 'C':
                case 'H':
                    frame = 3;
                    break;
                case 'D':
                    frame = 4;
                    break;
                case 'E':
                    frame = 5;
                    break;
                case 'F':
                    frame = 6;
                    break;
                case 'A':
                default:
                    frame = 1;
                    break;
            }

            e->talk_counter = 0.0f;
            obj_set_talk_frame(e, frame);
            return;
        }

        currentPhoneme = entry->mouth;
        entry++;
    }

    obj_set_talk_frame(e, 1);
}

static void room_update_render_entity(ng_room* room, entity_t* e) {
    if(e->layer) return;
    // TODO: put the entity back into the room's render list
}

static void obj_update_zsort(entity_t* e) {
    if (!e->zsort_fixed) {
        e->zsort = (int)e->pos.y;
    }

    if (!obj_is_in_current_room(e)) {
        return;
    }

    return room_update_render_entity(state->scene.room, e);
}

static uint8_t room_is_in_trigger(ng_room* room, int32_t trigger_slot, ng_point_t pos, uint32_t check_exec) {
    if (!room || trigger_slot < 0 || trigger_slot >= MAX_TRIGGERS)
        return 0;

    ng_trigger_t* trigger = &room->triggers[trigger_slot];
    if (!trigger || trigger->id == 0)
        return 0;

    if (trigger->id != 0 &&  trigger->enabled != 0 && (check_exec != 0 || trigger->executing == (uint8_t)check_exec))  {
        if (quad_contains_point(&trigger->quad, pos, 0)) {
            return 1;
        }
    }
    return 0;
}

static void obj_check_triggers(entity_t* self, uint8_t do_callback) {
    ng_room* initial_room = state->scene.room;

    if (!obj_is_in_current_room(self) || state->scene.room_running_enter_code || state->scene.room_running_exit_code || self->type != ENTITY_TYPE_ACTOR) {
        self->last_triggers_mask = 0;
        return;
    }

    for (int32_t slot = 0; slot < 64; slot++) {
        ng_room* current_room = state->scene.room;
        ng_trigger_t* trigger = &current_room->triggers[slot];

        if (trigger != NULL && trigger->id != 0) {
            ng_point_t entity_pos = self->pos;

            bool is_inside = room_is_in_trigger(current_room, slot, entity_pos, 0);
            if (!(NG_TEST_BIT(self->last_triggers_mask, slot))) {
                if (is_inside && do_callback && (trigger->enabled & 0x02)) {
                    trigger->executing = 1;
                    NG_SET_BIT(self->last_triggers_mask, slot);

                    vm_call_root_func(NG_STRING("_triggerCallback"), trigger->object->table, self->table, trigger->callback, ng_integer(2), 0);
                    trigger->executing = 0;
                }
            }
            else if (!is_inside && do_callback && (trigger->enabled & 0x04)) {
                trigger->executing = 1;
                NG_CLEAR_BIT(self->last_triggers_mask, slot);

                vm_call_root_func(NG_STRING("_triggerCallback"), trigger->object->table, self->table, trigger->callback, ng_integer(4), 0);
                trigger->executing = 0;
            }
        }

        if (initial_room != state->scene.room) {
            break;
        }
    }
}

static void obj_update(entity_t* entity, float elapsed_s) {
    if(entity->sprite && !entity->deleted) {
        img_update(entity->sprite, elapsed_s);
    }
    if(entity->pos_motor.enabled) {
        ng_motor_update(&entity->pos_motor, elapsed_s);
        entity->pos = entity->pos_motor.point_value;
    }
    if(entity->offset_motor.enabled) {
        ng_motor_update(&entity->offset_motor, elapsed_s);
        entity->offset = entity->offset_motor.point_value;
    }
    if(entity->scale_motor.enabled) {
        ng_motor_update(&entity->scale_motor, elapsed_s);
        entity->scale = entity->scale_motor.point_value;
    }
    if(entity->alpha_motor.enabled) {
        ng_motor_update(&entity->alpha_motor, elapsed_s);
        entity->color.a = entity->alpha_motor.float_value;
    }
    if(entity->rotate_motor.enabled) {
        ng_motor_update(&entity->rotate_motor, elapsed_s);
    }
    if (entity->attachment_types) {
        for (int32_t slot = 0; slot < MAX_ATTACHED_EMITTERS; ++slot) {
            obj_update_emitter(entity, slot, elapsed_s);
        }
    }
    if (entity->talking_flag == 1) {
        if (entity->talkie_sid) {
            audio_update_position(entity->talkie_sid, entity->pos.x, entity->pos.y, 0.0f);
        }
        obj_update_talking(entity, elapsed_s);
    }

    if (entity->fast_walk_stop_timer != 0.0f) {
        entity->fast_walk_stop_timer -= elapsed_s;
        if (entity->fast_walk_stop_timer <= 0.0f) {
            obj_fast_walk(entity, false);
        }
    }

    if (entity->turn_timer == 0.0f && entity->walking_flag) {
        if (entity->room) {
            float roomScaleAtPos = room_scale_at_pos(entity->room, entity->pos);

            if (!entity->fake_walk) {
                const float FAST_WALK_SPEED = state->settings.FAST_WALK_SPEED;
                const float WALK_SPEED = state->settings.WALK_SPEED;
                float speed = entity->fast_walk ? FAST_WALK_SPEED : WALK_SPEED;

                float stepX = entity->walk_step.x * speed * elapsed_s * entity->room->room_scale * roomScaleAtPos;
                float stepY = entity->walk_step.y * speed * elapsed_s * entity->room->room_scale * roomScaleAtPos;

                if (entity->walk_step.x != 0.0f || entity->walk_step.y != 0.0f) {
                    float dirX = entity->pos.x - entity->walk_dest.x;
                    float dirY = entity->pos.y - entity->walk_dest.y;

                    float stepDistance = sqrtf(stepX * stepX + stepY * stepY);
                    float targetDistance = sqrtf(dirX * dirX + dirY * dirY);

                    if (stepDistance >= targetDistance) {
                        entity->pos.x = entity->walk_dest.x;
                        entity->pos.y = entity->walk_dest.y;
                        _obj_arrived(entity);
                    } else {
                        entity->pos.x += stepX;
                        entity->pos.y += stepY;
                    }
                } else {
                    entity->pos.x = entity->walk_dest.x;
                    entity->pos.y = entity->walk_dest.y;
                    _obj_arrived(entity);
                }
            }

            float currentScale = entity->room ? room_scale_at_pos(entity->room, entity->pos) : 1.0f;
            entity->scale.x = currentScale;
            entity->scale.y = currentScale;

            obj_update_zsort(entity);
            obj_check_triggers(entity, true);
        }
    }

    if (entity->turn_timer > 0.0f) {
        entity->turn_timer -= elapsed_s;
        if (entity->turn_timer <= 0.0f) {
            entity->turn_timer = 0.0f;
            obj_turn_update(entity);
        }
    }
    
    if(entity->sprite && entity->sprite->type == IMG_ANIM_SPRITE && !entity->hidden) {
        anim_sprite_update(&entity->sprite->anim_sprite, elapsed_s);
    }

    if(entity->sprite && entity->sprite->type == IMG_SPINE) {
        spine_update(entity, &entity->sprite->spine, elapsed_s, entity->hidden);
    }
}

static void obj_delete_all_attachments(entity_t* e) {
    // TODO: obj_delete_all_attachments
}

static void obj_put_at(entity_t* this, ng_point_t pos, int32_t dir) {
    if (this->screen_space) {
        this->pos = pos;
        obj_face_dir(this, dir, true);
        return;
    }

    ng_point_t final_pos = pos;
    if (this->room_id != 0 && this->use_walkbox_set != 0) {
        if (this->room) {
            // TODO:
            // ng_point_t clamped_point = (ng_point_t){ 0.0f, 0.0f };
            // wb_room_find_walk_point(this->room, &clamped_point, this->use_walkbox_set, pos);
            // final_pos = clamped_point;        
        }
    }

    obj_stop_walking(this);
    obj_set_room_position(this, final_pos, 0);
    obj_face_dir(this, dir, true);
    this->turn_to_dir = 0;
}

static void obj_enter_room(entity_t* e) {
  if (e->type == ENTITY_TYPE_SPOT)
    return;

  if(e->type == ENTITY_TYPE_ACTOR) {
    vm_call_root_func(NG_STRING("_receiveEnterActor"), e->table, 0);
  } else {
    vm_call_root_func(NG_STRING("_receiveEnterObject"), e->table, 0);
  }
  if(e->type != ENTITY_TYPE_TRIGGER) {
    // TODO: play default state animation
  }
}

static void obj_release_images(entity_t* e) {
    e->sprite = 0;
}

static void obj_animation_set_time_scale(entity_t* e, float ts) {
    if (!e->sprite || e->sprite->type != IMG_SPINE)
        return;

    e->flags &= 0xfffffffb;
    e->sprite->spine.sp_anim_state->timeScale = ts;
}

static float obj_animation_time_scale(entity_t* e) {
    if (!e->sprite || e->sprite->type != IMG_SPINE)
        return 1.0f;

    e->flags &= 0xfffffffb;
    return e->sprite->spine.sp_anim_state->timeScale;
}

static uint8_t obj_animation_interlaced(entity_t* e) {
    if (e->spine && e->sprite && e->sprite->type == IMG_SPINE) {
        return (uint8_t)(e->flags >> 1) & 1;
    }
    return 0;
}

static void obj_animation_set_interlaced(entity_t* e, uint8_t interlaced) {
    if (e->spine && e->sprite && e->sprite->type == IMG_SPINE) {
        if (interlaced) {
            e->flags |= 2;
        } else {
            e->flags &= ~2;
        }
    }
}

static void obj_load_dict(entity_t* self, ng_value_t dict) {
    obj_stop_all_motors(self);

    if (self->type == ENTITY_TYPE_ACTOR) {
        if (self->room) {
            room_remove_actor(self->room, self);
        }
    }

    ng_dictionary_t* vars_obj = ng_dict_dict(ng_dict(dict), NG_STRING("vars"));
    if (!vars_obj) {
        fprintf(stderr, "malformed or missing 'vars' entry");
        return ;
    }

    ng_value_t dinky_table = self->table;
    remove_saveable_vars(ng_dict(dinky_table));

    do {
        for(uint32_t i = 0; i < ng_dict_count(vars_obj); i++) {
            ng_map_t* node = &vars_obj->map[i];
            ng_string_t key_str = node->key;
            ng_value_t val_obj = node->value;

            ng_value_t res_val = savegame_load_value(val_obj);
            ng_dict_set(state->arena, ng_dict(dinky_table), key_str, res_val);
        }
        vars_obj = ng_dict(vars_obj->parent_table);
    } while (vars_obj); 

    color_t default_color_val = {0};
    color_t color_res = ng_dict_color_or(ng_dict(dict), NG_STRING("color"), default_color_val);
    self->color = color_res;

    self->hidden = ng_dict_int_or(ng_dict(dict), NG_STRING("hidden"), 0);
    self->untouchable = !ng_dict_int_or(ng_dict(dict), NG_STRING("touchable"), 1);

    // GGRelease(self->costume_name);
    self->costume_name = (ng_string_t){0};

    // GGRelease(self->costume_sheet);
    self->costume_sheet = (ng_string_t){0};

    self->spine = ng_dict_int_or(ng_dict(dict), NG_STRING("spine"), 0);

    // GGRelease(self->spine_skin);
    self->spine_skin = (ng_string_t){0};

    // self->skew.x = 0.0f;
    // self->skew.y = 0.0f;

    if (self->type == ENTITY_TYPE_ACTOR) {
        if (ng_dict_has_key(ng_dict(dict), NG_STRING("room"))) {
            ng_string_t room_key = ng_dict_str(ng_dict(dict), NG_STRING("room"));
            ng_room* target_room = room_by_key(room_key);

            if (!target_room) {
                fprintf(stderr, "Unknown room '%.*s' in save data.", (int)room_key.size, room_key.data);
                return ;
            }

            room_add_actor(target_room, self);
        }

        ng_string_t skin = ng_dict_str(ng_dict(dict), NG_STRING("spineSkin"));
        ng_string_t costume_sheet = ng_dict_str(ng_dict(dict), NG_STRING("costumeSheet"));
        ng_string_t costume_name = ng_dict_str(ng_dict(dict), NG_STRING("costumeName"));

        obj_set_costume(self, costume_name, costume_sheet, self->spine);

        if (skin.size) {
            obj_set_skin(self, skin);
        }
    }

    self->use_walkbox_set = ng_dict_int_or(ng_dict(dict), NG_STRING("walkboxSet"), 0);

    ng_point_t zero_pt = {0.0f, 0.0f};
    ng_point_t render_offset = ng_dict_point_or(ng_dict(dict), NG_STRING("renderOffset"), zero_pt);
    self->render_offset = render_offset;

    ng_point_t obj_offset = ng_dict_point_or(ng_dict(dict), NG_STRING("objectOffset"), zero_pt);
    self->offset = obj_offset;

    if (ng_dict_has_key(ng_dict(dict), NG_STRING("usePos"))) {
        ng_point_t use_pos = ng_dict_point_or(ng_dict(dict), NG_STRING("usePos"), zero_pt);
        self->use_pos = use_pos;
        self->dirty_use = 1;
    }

    if (ng_dict_has_key(ng_dict(dict), NG_STRING("usePos2"))) {
        ng_point_t use_pos2 = ng_dict_point_or(ng_dict(dict), NG_STRING("usePos2"), zero_pt);
        self->use_pos2 = use_pos2;
        self->dirty_use = 1;
    }

    if (ng_dict_has_key(ng_dict(dict), NG_STRING("useDir"))) {
        self->use_dir = ng_dict_int_or(ng_dict(dict), NG_STRING("useDir"), 0);
        self->dirty_use = 1;
    }

    if (ng_dict_has_key(ng_dict(dict), NG_STRING("useDir2"))) {
        self->use_dir2 = ng_dict_int_or(ng_dict(dict), NG_STRING("useDir2"), 0);
        self->dirty_use = 1;
    }

    if (ng_dict_has_key(ng_dict(dict), NG_STRING("hotspot"))) {
        ng_quad_t dummy = {0};
        ng_quad_t hotspot = ng_dict_quad_or(ng_dict(dict), NG_STRING("hotspot"), dummy);
        self->hotspot = hotspot;
        self->dirty_use = 1;
    }

    // TODO
    // self->use_lighting = (uint8_t)ng_dict_int_or(ng_dict(dict), NG_STRING("lighting"), 0);

    if (self->type == ENTITY_TYPE_ACTOR) {
        ng_point_t room_pos = ng_dict_point_or(ng_dict(dict), NG_STRING("roomsPosition"), self->pos);
        obj_set_room_position(self, room_pos, 1);
    }

    self->facing_dir = ng_dict_int_or(ng_dict(dict), NG_STRING("facing"), 4);
    self->lock_facing_dir = ng_dict_int_or(ng_dict(dict), NG_STRING("lockFacing"), 0);
    self->state = ng_dict_int_or(ng_dict(dict), NG_STRING("state"), 0);

    // GGRelease(self->anim_name_remap);
    self->anim_name_remap = ng_dict_get(ng_dict(dict), NG_STRING("animRemap"));

    obj_play_stand(self, 0);
}

static void obj_walk_forward(entity_t* this, int32_t dist) {
    float dx = 0.0f;
    float dy = 0.0f;

    switch (this->facing_dir) {
        case DIR_RIGHT:
            dx = (float)dist;
            break;
        case DIR_LEFT:
            dx = (float)-dist;
            break;
        case DIR_FRONT:
            dy = (float)-dist;
            break;
        case DIR_BACK:
            dy = (float)dist;
            break;
        default:
            break;
    }

    ng_point_t pos;
    pos.x = this->pos.x + dx;
    pos.y = this->pos.y + dy;

    obj_walk_to(this, pos, 0);
}

static void obj_emitter_command(entity_t* this, ng_string_t command) {
    if (this->type != ENTITY_TYPE_EMITTER)
        return;

    obj_create_emitter(this, 0);
    this->attached_emitters[0].flags = 0x1000;

    if (command.size) {
        if (str_equals(command, NG_STRING("restart"))) {
            ps_particle_system_restart(this->attached_emitters[0].emitter);
            return;
        }
        
        if (str_equals(command, NG_STRING("stop"))) {
            ps_particle_system_stop(this->attached_emitters[0].emitter);
            return;
        }
        
        if (str_equals(command, NG_STRING("die"))) {
            ps_particle_system_die(this->attached_emitters[0].emitter, 1);
            return;
        }
    }

    fprintf(stderr, "Unknown emitter command: %.*s\n", (int)command.size, command.data);
}

static void obj_rebuilt_walkboxes(entity_t* this) {
    if (!this->walking_flag)
        return;

    int32_t use_walkbox_set = this->use_walkbox_set;
    if (use_walkbox_set == 0)
        return;

    ng_polygon_t path_object;
    room_find_walk_path(&path_object, this->room, use_walkbox_set, this->pos, this->walk_dest_final, 0);

    if (!path_object.count)
        return;

    this->walk_path.count = 0;
    this->full_walk_path.count = 0;
    this->walk_path = path_object;
    path_copy(&this->full_walk_path, &path_object);

    ng_point_t default_point = { -1000000.0f, -1000000.0f };
    path_remove_first_point(&path_object, default_point);
    int32_t walk_dest_dir = this->walk_dest_dir;
    ng_point_t dest_dir = path_first_point(&path_object, default_point);

    _obj_walk_to(this, dest_dir, walk_dest_dir);
}

int32_t obj_attach_emitter(entity_t* this, ng_string_t name,  ng_string_t attach_point, ng_point_t offset, float size, float angle, float time, int32_t flags) {
    int32_t slot = 0;
    while (slot < MAX_ATTACHED_EMITTERS) {
        if (this->attached_emitters[slot].emitter == NULL) {
            break;
        }
        slot++;
    }

    if (slot >= MAX_ATTACHED_EMITTERS) {
        return 0;
    }

    particle_system_t* e = ps_new_with_name(name, 0);
    this->attached_emitters[slot].emitter = e;

    // if (ps_particle_system_is_error(e)) {
    //     ps_particle_system_log_error(e);
    //     this->attached_emitters[slot].emitter = NULL;
    //     return 0;
    // }

    if (time > 0.0f) {
        ps_particle_system_fast_forward(e, time);
    }

    this->attached_emitters[slot].attach_point = attach_point;
    this->attached_emitters[slot].angle = angle;
    this->attached_emitters[slot].offset = offset;
    this->attached_emitters[slot].size = size;
    this->attached_emitters[slot].flags = flags;
    this->attachment_types |= flags;

    obj_update_emitter(this, slot, 0);

    return slot + 1;
}

static void obj_sprite_spine_set_random_loops(ng_spine_t* self, ng_value_t loops) {
    self->random_loops = loops;
}

static entity_t* obj_by_name(ng_string_t name) {
  for (uint32_t i = 0; i < state->entities.count; i++) {
    ng_string_t key = state->entities.data[i].key;
    if(str_equals(key, name)) {
      return &state->entities.data[i]; 
    }
  }
  return 0;
}

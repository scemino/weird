static ng_image *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name);

static void anim_frame_init(ng_animation_frame_t* frame, ng_image* image, ng_point_t offset, ng_string_t trigger, ng_string_t name) {
    frame->image = image;
    frame->offset = offset;
    frame->trigger = trigger;
    frame->name = name;
}

static void anim_sprite_init_layer(ng_animation_layer_t* this, ng_value_t layer_value, ng_string_t sheet_name) {
    this->frame_count   = 0;

    ng_string_t name = ng_dict_str(ng_dict(layer_value), NG_STRING("name"));
    this->name = name;

    this->flags = ng_dict_int_or(ng_dict(layer_value), NG_STRING("flags"), 0);
    this->fps   = ng_dict_int_or(ng_dict(layer_value), NG_STRING("fps"), 0);
    this->force_looping = ng_dict_int_or(ng_dict(layer_value), NG_STRING("loop"), 0);

    ng_string_t layer_fit = ng_dict_str(ng_dict(layer_value), NG_STRING("fit"));
    this->fit = str_parse_fit(layer_fit);

    ng_array_t *frames   = ng_dict_arr(ng_dict(layer_value), NG_STRING("frames"));
    ng_array_t *offsets  =  ng_dict_arr(ng_dict(layer_value), NG_STRING("offsets"));
    ng_array_t *triggers = ng_dict_arr(ng_dict(layer_value), NG_STRING("triggers"));

    size_t count = ng_arr_count(frames);
    this->frame_count = 0;
    for (size_t i = 0; i < count; i++) {
        ng_string_t frame_name = ng_str(frames->data[i]);
        ng_image*  image = 0;

        if (frame_name.size) {
            image = room_get_image(state->arena, sheet_name, frame_name);
        }

        ng_point_t offset = (ng_point_t){0, 0};
        if (offsets && i < offsets->size) {
            offset = ng_pt(offsets->data[i]);
        }

        ng_string_t trigger = (triggers && i < triggers->size) ? ng_str(triggers->data[i]) : (ng_string_t){0, 0};
        NG_ASSERT(this->frame_count < MAX_ANIMATION_FRAMES);
        ng_animation_frame_t *frame = &this->frames[this->frame_count++];
        anim_frame_init(frame, image, offset, trigger, frame_name);
    }
}

static void anim_sprite_init_anim(ng_animation_t* this, ng_value_t anim_value, ng_string_t sheet_name) {
    ng_string_t name = ng_dict_str(ng_dict(anim_value), NG_STRING("name"));
    this->name = name;

    ng_point_t zero = (ng_point_t){0, 0};
    this->offset = ng_dict_point_or(ng_dict(anim_value), NG_STRING("offset"), zero);

    this->fps   = ng_dict_float_or(ng_dict(anim_value), NG_STRING("fps"), 0.0f);
    this->flags = ng_dict_int_or(ng_dict(anim_value), NG_STRING("flags"), 0);

    if (!sheet_name.size) {
        sheet_name = ng_dict_str(ng_dict(anim_value), NG_STRING("sheet"));
    }

    ng_array_t* layers = ng_dict_arr(ng_dict(anim_value), NG_STRING("layers"));
    if (layers) {
        for (uint32_t i = 0; i < layers->size; i++) {
            NG_ASSERT(i < MAX_ANIMATION_LAYERS);
            anim_sprite_init_layer(&this->layers[i], layers->data[i], sheet_name);
        }
    }
    else {
        anim_sprite_init_layer(&this->layers[0], anim_value, sheet_name);
        if (this->layers[0].force_looping)
            this->force_looping = 1;
    }
}

static ng_game_image* anim_sprite_new_with_animations_array(uint8_t fps, ng_value_t anims, ng_string_t sheet) {
    ng_game_image* sprite = ARENA_ALLOC(state->arena, ng_game_image);
    sprite->anim_sprite.fps = fps;
    sprite->anim_sprite.sheet = sheet;
    ng_array_t* anims_array = ng_arr(anims);
    sprite->anim_sprite.animation_count = anims_array->size;
    for (uint32_t i = 0; i < anims_array->size; i++) {
        anim_sprite_init_anim(&sprite->anim_sprite.animations[i], ng_arr_v(anims_array, i), sheet);
        ng_shput(sprite->anim_sprite.anim_dict, sprite->anim_sprite.animations[i].name, i);
    }
    return sprite;
}

static void anim_sprite_show_layer(ng_anim_sprite *this, ng_string_t layer_name, uint8_t layer_state, uint8_t persistant) {
    // if (this->_isAseprite == 1)
    //     return;

    if (persistant) {
        if (this->hide_layer_name_dict.type == NGNull)
            this->hide_layer_name_dict = ng_dictionary(state->arena);

        if (layer_name.size) {
            if (state)
                ng_dict_rm(ng_dict(this->hide_layer_name_dict), layer_name);
            else
                ng_dict_set(state->arena, ng_dict(this->hide_layer_name_dict), layer_name, ng_integer(1));
        } else {
            ng_animation_t *cur = this->current_animation;
            for (uint32_t i = 0; i < cur->layer_count; i++) {
                if (state)
                    this->hide_layer_name_dict = ng_null();
                else
                    ng_dict_set(state->arena, ng_dict(this->hide_layer_name_dict), cur->layers[i].name, ng_integer(1));
            }
        }
    }

    ng_animation_t *cur = this->current_animation;
    if (!cur)
        return;

    for (uint32_t i = 0; i < cur->layer_count; i++) {
        ng_animation_layer_t *layer = &cur->layers[i];
        if (!layer_name.size || str_equals(layer->name, layer_name))
            layer->hidden = layer_state ^ 1;
    }
}

static void anim_sprite_set_layer_hide_states(ng_anim_sprite *this) {
    // if (this->_isAseprite == 1)
    //     return;

    ng_dictionary_t* hide_dict = ng_dict(this->hide_layer_name_dict);
    if (!hide_dict)
        return;

    ng_animation_t *cur = this->current_animation;
    for (uint32_t i = 0; i < cur->layer_count; i++)
        cur->layers[i].hidden = 0;

    ng_dict_iter_t it = ng_dict_iter(hide_dict);
    ng_string_t layer_name;
    while (ng_dict_next(&it, &layer_name)) {
        anim_sprite_show_layer(this, layer_name, 0, 0);
    }
}

static void ng_animation_layer_play_layer(ng_anim_sprite *sprite, ng_animation_layer_t *this, uint8_t looping) {
    if (this->frame_count == 0) {
        this->paused = 1;
        return;
    }

    float fps = this->fps;
    if (fps == 0.0f) {
        fps = sprite->current_animation->fps;
        if (fps == 0.0f)
            fps = sprite->fps;
    }

    this->force_frame  = -1;
    this->current_time = 0.0f;
    this->total_time   = 1.0f / (fps / (float)this->frame_count);

    this->looping    = this->force_looping ? 1 : looping;
    this->last_frame = -1;
    this->paused     = 0;
}

static void anim_sprite_play_animation(ng_anim_sprite *this, ng_string_t name, uint8_t looping) {
    if (!this->anim_dict) {
        fprintf(stderr, "Animation dict missing for anim %.*s.\n", name.size, name.data);
        return;
    }

    ng_anim_pair_t *anim = ng_shgetp_null(this->anim_dict, name);
    if (!anim) {
        this->current_animation = NULL;
        fprintf(stderr, "Animation %.*s not found.\n", name.size, name.data);
        return;
    }

    this->current_animation = &this->animations[anim->value];
    anim_sprite_set_layer_hide_states(this);

    ng_animation_t *cur = this->current_animation;
    for (uint32_t i = 0; i < cur->layer_count; i++)
        ng_animation_layer_play_layer(this, &cur->layers[i], looping);

    this->paused = 0;
    return;
}
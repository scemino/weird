static ng_image_t *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name);

static ng_game_image_t *game_image_alloc(void) {
	ng_game_image_t *image = state->gfx.free_images;
	if (image)
		state->gfx.free_images = image->free_next;
	else
		image = ARENA_ALLOC(state->arena, ng_game_image_t);
	memset(image, 0, sizeof(*image));
	return image;
}

static ng_game_image_t *scene_image_new(void) {
	ng_game_image_t *image = game_image_alloc();
	image->pooled = 1;
	return image;
}

static void game_image_link_child(ng_game_image_t *parent, ng_game_image_t *child) {
	NG_ASSERT(!child->parent && !child->next_sibling && !child->prev_sibling);
	child->parent = parent;
	if (!parent)
		return;

	ng_game_image_t *prev = 0;
	ng_game_image_t *it = parent->first_child;
	while (it && it->child_order <= child->child_order) {
		prev = it;
		it = it->next_sibling;
	}
	child->next_sibling = it;
	child->prev_sibling = prev;
	if (prev)
		prev->next_sibling = child;
	else
		parent->first_child = child;
	if (it)
		it->prev_sibling = child;
}

static void game_image_unlink(ng_game_image_t *image) {
	if (image->prev_sibling)
		image->prev_sibling->next_sibling = image->next_sibling;
	else if (image->parent)
		image->parent->first_child = image->next_sibling;
	if (image->next_sibling)
		image->next_sibling->prev_sibling = image->prev_sibling;
	image->next_sibling = 0;
	image->prev_sibling = 0;
	image->parent = 0;
}

static void game_image_unlink_tree(ng_game_image_t *image) {
	while (image->first_child)
		game_image_unlink_tree(image->first_child);
	game_image_unlink(image);
}

static void game_image_release(ng_game_image_t *image) {
	game_image_unlink_tree(image);
	image->free_next = state->gfx.free_images;
	state->gfx.free_images = image;
}

static ng_game_image_t *anim_sprite_new_with_animations_array(float fps, ng_value_t anims, ng_string_t sheet, ng_string_t anim_prefix);
static void anim_sprite_play_animation(ng_anim_sprite_t *this, ng_string_t name, uint8_t looping);

static void anim_frame_init(ng_animation_frame_t *frame, ng_image_t *image, ng_point_t offset, ng_string_t trigger, ng_string_t name) {
	frame->image = image;
	frame->offset = offset;
	frame->trigger = trigger;
	frame->name = name;
}

static void anim_sprite_init_layer(ng_animation_layer_t *this, ng_value_t layer_value, ng_string_t sheet_name, ng_string_t anim_prefix) {
	this->frame_count = 0;

	ng_string_t name = ng_dict_str(ng_dict(layer_value), NG_STRING("name"));
	this->name = name;

	this->flags = ng_dict_int_or(ng_dict(layer_value), NG_STRING("flags"), 0);
	this->fps = ng_dict_int_or(ng_dict(layer_value), NG_STRING("fps"), 0);
	this->force_looping = ng_dict_int_or(ng_dict(layer_value), NG_STRING("loop"), 0);

	ng_string_t layer_fit = ng_dict_str(ng_dict(layer_value), NG_STRING("fit"));
	this->fit = str_parse_fit(layer_fit);

	ng_array_t *frames = ng_dict_arr(ng_dict(layer_value), NG_STRING("frames"));
	if (!frames) {
		fprintf(stderr, "Missing 'frames'\n");
		return;
	}
	ng_array_t *offsets = ng_dict_arr(ng_dict(layer_value), NG_STRING("offsets"));
	ng_array_t *triggers = ng_dict_arr(ng_dict(layer_value), NG_STRING("triggers"));

	size_t count = ng_arr_count(frames);
	this->frame_count = 0;
	for (size_t i = 0; i < count; i++) {
		ng_string_t frame_name = ng_str(frames->data[i]);
		ng_image_t *image = 0;

		if (anim_prefix.size && frame_name.size && frame_name.data[0] == '_') {
			frame_name = str_format(state->arena, "%.*s%.*s", (int)anim_prefix.size, anim_prefix.data, (int)frame_name.size, frame_name.data);
		}

		if (frame_name.size) {
			ng_string_t frame_sheet = sheet_name;
			ng_string_t image_name = frame_name;
			if (!frame_sheet.size) {
				str_find_result_t res = str_find(frame_name, ':');
				if (!res.found) {
					fprintf(stderr, "Missing : in sheet named %.*s\n", (int)frame_name.size, frame_name.data);
					continue;
				}
				frame_sheet = (ng_string_t){frame_name.data, res.index};
				image_name = (ng_string_t){frame_name.data + res.index + 1, frame_name.size - res.index - 1};
			}
			image = room_get_image(state->arena, frame_sheet, image_name);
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

static void anim_sprite_init_anim(ng_animation_t *this, ng_value_t anim_value, ng_string_t sheet_name, ng_string_t anim_prefix) {
	ng_string_t name = ng_dict_str(ng_dict(anim_value), NG_STRING("name"));
	this->name = name;

	ng_point_t zero = (ng_point_t){0, 0};
	this->offset = ng_dict_point_or(ng_dict(anim_value), NG_STRING("offset"), zero);

	this->fps = ng_dict_float_or(ng_dict(anim_value), NG_STRING("fps"), 0.0f);
	this->flags = ng_dict_int_or(ng_dict(anim_value), NG_STRING("flags"), 0);

	if (!sheet_name.size) {
		sheet_name = ng_dict_str(ng_dict(anim_value), NG_STRING("sheet"));
		if (!sheet_name.size) {
			fprintf(stderr, "Missing 'sheet' for animation %.*s\n", (int)this->name.size, this->name.data);
			return;
		}
	}

	ng_array_t *layers = ng_dict_arr(ng_dict(anim_value), NG_STRING("layers"));
	if (layers) {
		this->layer_count = layers->size;
		for (uint32_t i = 0; i < layers->size; i++) {
			NG_ASSERT(i < MAX_ANIMATION_LAYERS);
			anim_sprite_init_layer(&this->layers[i], layers->data[i], sheet_name, anim_prefix);
		}
	} else {
		this->layer_count = 1;
		anim_sprite_init_layer(&this->layers[0], anim_value, sheet_name, anim_prefix);
		if (this->layers[0].force_looping)
			this->force_looping = 1;
	}
}

static ng_game_image_t *anim_sprite_new_with_animations_file(float fps, ng_string_t file, ng_string_t anim_prefix, ng_string_t sheet, uint8_t silent_fail) {
	if (!file.size) {
		fprintf(stderr, "Missing animation filename\n");
		return NULL;
	}
	ng_value_t j_file = ng_packs_read_dict(file);
	if (j_file.type == NGNull) {
		if (!silent_fail)
			fprintf(stderr, "Can't load animation file '%.*s'\n", (int)file.size, file.data);
		return NULL;
	}
	if (!sheet.size)
		sheet = ng_dict_str(ng_dict(j_file), NG_STRING("sheet"));

	ng_value_t anims = ng_dict_get(ng_dict(j_file), NG_STRING("animations"));
	if (anims.type == NGNull) {
		fprintf(stderr, "Unsupported animation format in '%.*s'\n", (int)file.size, file.data);
		return NULL;
	}
	return anim_sprite_new_with_animations_array(fps, anims, sheet, anim_prefix);
}

static ng_animation_t *anim_get_by_id(uint32_t anim_id) {
	NG_ASSERT(anim_id < MAX_ANIMATIONS);
	return &state->animations[anim_id];
}

static uint32_t anim_slot_alloc(void) {
	uint32_t idx;
	if (state->anim_free_count > 0) {
		idx = state->anim_free[--state->anim_free_count];
	} else {
		NG_ASSERT(state->animation_count < MAX_ANIMATIONS);
		idx = state->animation_count++;
	}
	memset(&state->animations[idx], 0, sizeof(ng_animation_t));
	return idx;
}

static void anim_slot_free(uint32_t idx) {
	NG_ASSERT(idx < state->animation_count);
	NG_ASSERT(state->anim_free_count < MAX_ANIMATIONS);
	state->anim_free[state->anim_free_count++] = idx;
}

static ng_game_image_t *anim_sprite_new_with_animations_array(float fps, ng_value_t anims, ng_string_t sheet, ng_string_t anim_prefix) {
	ng_game_image_t *sprite = game_image_alloc();
	sprite->type = IMG_ANIM_SPRITE;
	sprite->color = (color_t){1.f, 1.f, 1.f, 1.f};
	sprite->anim_sprite.fps = fps;
	sprite->anim_sprite.sheet = sheet;
	ng_array_t *anims_array = ng_arr(anims);
	NG_ASSERT(anims_array->size <= MAX_ANIMATIONS_BY_SPRITE);
	sprite->anim_sprite.animation_count = anims_array->size;
	for (uint32_t i = 0; i < anims_array->size; i++) {
		uint32_t idx = anim_slot_alloc();
		sprite->anim_sprite.animations[i] = idx;
		ng_animation_t *anim = &state->animations[idx];
		anim_sprite_init_anim(anim, ng_arr_v(anims_array, i), sheet, anim_prefix);
		ng_shput(sprite->anim_sprite.anim_dict, anim->name, idx);
	}
	return sprite;
}

static ng_game_image_t *anim_sprite_new_with_images(float fps, ng_value_t images, ng_string_t sheet) {
	ng_game_image_t *sprite = game_image_alloc();
	sprite->type = IMG_ANIM_SPRITE;
	sprite->color = (color_t){1.f, 1.f, 1.f, 1.f};
	sprite->anim_sprite.fps = fps;
	sprite->anim_sprite.sheet = sheet;
	sprite->anim_sprite.animation_count = 1;

	uint32_t idx = anim_slot_alloc();
	sprite->anim_sprite.animations[0] = idx;
	ng_animation_t *anim = &state->animations[idx];
	anim->name = NG_STRING("default");
	anim->fps = fps;
	anim->layer_count = 1;
	
	ng_animation_layer_t* layer = &anim->layers[0];
	layer->fps = fps;
	layer->looping = 1;
	for(uint32_t i = 0; i < ng_arr_count(ng_arr(images)); i++) {
		ng_string_t name = ng_arr_str(ng_arr(images), i);
		NG_ASSERT(layer->frame_count < MAX_ANIMATION_FRAMES);
		ng_animation_frame_t *frame = &layer->frames[layer->frame_count++];
		frame->image = room_get_image(state->arena, sheet, name);
		frame->name = name;
	}

	ng_shput(sprite->anim_sprite.anim_dict, anim->name, idx);
	anim_sprite_play_animation(&sprite->anim_sprite, anim->name, 1);
	return sprite;
}

static void anim_sprite_destroy(ng_game_image_t *img) {
	if (!img || img->type != IMG_ANIM_SPRITE)
		return;
	for (uint32_t i = 0; i < img->anim_sprite.animation_count; i++)
		anim_slot_free(img->anim_sprite.animations[i]);
	img->anim_sprite.animation_count = 0;
	ng_shfree(img->anim_sprite.anim_dict);
	img->deleted = 1;
	game_image_release(img);
}

static void anim_sprite_show_layer(ng_anim_sprite_t *this, ng_string_t layer_name, uint8_t layer_state, uint8_t persistant) {
	// if (this->_isAseprite == 1)
	//     return;

	if (persistant) {
		if (this->hide_layer_name_dict.type == NGNull)
			this->hide_layer_name_dict = ng_dictionary(state->arena);

		if (layer_name.size) {
			if (layer_state)
				ng_dict_rm(ng_dict(this->hide_layer_name_dict), layer_name);
			else
				ng_dict_set(state->arena, ng_dict(this->hide_layer_name_dict), layer_name, ng_integer(1));
		} else {
			ng_animation_t *cur = this->current_animation;
			if (!cur) {
				return;
			}
			for (uint32_t i = 0; i < cur->layer_count; i++) {
				if (layer_state)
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

static void anim_sprite_set_layer_hide_states(ng_anim_sprite_t *this) {
	// if (this->_isAseprite == 1)
	//     return;

	ng_dictionary_t *hide_dict = ng_dict(this->hide_layer_name_dict);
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

static void anim_layer_play(ng_anim_sprite_t *sprite, ng_animation_layer_t *this, uint8_t looping) {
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

	this->force_frame = -1;
	this->current_time = 0.0f;
	this->total_time = 1.0f / (fps / (float)this->frame_count);

	this->looping = this->force_looping ? 1 : looping;
	this->last_frame = -1;
	this->paused = 0;
}

static void anim_sprite_play_animation(ng_anim_sprite_t *this, ng_string_t name, uint8_t looping) {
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

	this->current_animation = anim_get_by_id(anim->value);
	anim_sprite_set_layer_hide_states(this);

	ng_animation_t *cur = this->current_animation;
	for (uint32_t i = 0; i < cur->layer_count; i++)
		anim_layer_play(this, &cur->layers[i], looping);

	this->paused = 0;
	return;
}

static void anim_layer_update(ng_animation_layer_t *this, float delta) {
	if (this->paused)
		return;

	this->current_time += delta;
	if (this->current_time < this->total_time)
		return;

	do {
		if (!this->looping && !this->force_looping) {
			this->current_time = this->total_time;
			this->paused = 1;
			break;
		}
		this->current_time -= this->total_time;
	} while (this->current_time >= this->total_time);
}

static void anim_sprite_update(ng_anim_sprite_t *this, float delta) {
	if (this->trigger.size) {
		if (this->trigger_cb)
			this->trigger_cb(this->user_object, this->trigger);
		this->trigger = (ng_string_t){0, 0};
	}

	if (this->paused)
		return;

	ng_animation_t *cur = this->current_animation;
	if (!cur)
		return;

	for (uint32_t i = 0; i < cur->layer_count; i++)
		anim_layer_update(&cur->layers[i], delta);
}
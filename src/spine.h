static backend_texture_t gfx_load_texture_cached(ng_string_t name, ng_image_type_t type, gfx_texture_cache_t *cache);
static uint8_t ps_rendering_light_pass(void);

typedef struct spine_page_texture_t {
	ng_string_t name;
	gfx_texture_cache_t cache;
} spine_page_texture_t;

/* GGSpineDrawable classifies '#'-prefixed slot names: "#light" belongs to the Light render
 * group and is only drawn while that group is enabled (the lighting pass). */
static bool spine_slot_is_light_source(const spSlot *slot) {
	return slot && slot->data && slot->data->name && slot->data->name[0] == '#' &&
		   strcmp(slot->data->name + 1, "light") == 0;
}

/* '#'-suffixed slot names select a custom shader: "SIDE_COAT_L#Stan" is drawn with the
 * Stan pattern overlay shader. Only marked slots (costume pieces) get the stripes; the
 * face, hands, feet, etc. keep their normal shader. */
static bool spine_slot_uses_stan_shader(const spSlot *slot) {
	const char *name = slot && slot->data ? slot->data->name : NULL;
	if (!name)
		return false;
	const char *marker = strrchr(name, '#');
	return marker && strcmp(marker + 1, "Stan") == 0;
}

void _spAtlasPage_createTexture(spAtlasPage *self, const char *path) {
	// nothing to do here
	(void)self;
	(void)path;
}

void _spAtlasPage_disposeTexture(spAtlasPage *self) {
	free(self->rendererObject); // the page only holds the name and cache of a shared texture
}

char *_spUtil_readFile(const char *path, int *length) {
	(void)path;
	*length = 0;
	return 0;
}

static spAtlas *spine_make_atlas(arena_t *arena, ng_pack_data_t atlas_data) {
	spAtlas *sp_atlas = spAtlas_create((const char *)atlas_data.data, atlas_data.size, "", 0);
	for (spAtlasPage *page = sp_atlas->pages; page != 0; page = page->next) {
		ng_string_t path = NG_STRING(page->name);
		if (str_ends_with(path, NG_STRING(".png"))) {
			// one block: the entry followed by its characters, released with the page
			uint32_t size = path.size + 2; // ".png" -> ".ktxbz"
			spine_page_texture_t *page_texture = (spine_page_texture_t *)malloc(sizeof(spine_page_texture_t) + size + 1);
			uint8_t *chars = (uint8_t *)(page_texture + 1);
			memcpy(chars, path.data, path.size - 4);
			memcpy(chars + path.size - 4, ".ktxbz", 7); // with the terminator
			page_texture->name = (ng_string_t){chars, size};
			page_texture->cache = (gfx_texture_cache_t){0};
			page->rendererObject = page_texture;
		}
	}
	return sp_atlas;
}

static void spine_make_skeleton(ng_spine_t *spine, arena_t *arena, ng_string_t spine_file) {
	uint64_t temp_arena_pos = arena_pos(state->temp_arena);
	ng_string_t skel_json_entry = str_format(state->temp_arena, "%.*s.anim", spine_file.size, spine_file.data);
	ng_pack_data_t skel_json_data = ng_packs_read(state->temp_arena, skel_json_entry);
	spSkeletonJson *skel_json = spSkeletonJson_create(spine->sp_atlas);
	spSkeletonData *sp_skel_data = spSkeletonJson_readSkeletonData(skel_json, (const char *)skel_json_data.data);
	spSkeletonJson_dispose(skel_json);
	spine->sp_anim_data = spAnimationStateData_create(sp_skel_data);
	spine->sp_skel_data = sp_skel_data;
	arena_restore(state->temp_arena, temp_arena_pos);
}

static void spine_destroy(ng_spine_t *spine) {
	spSkeletonClipping_dispose(spine->sp_clip);
	spFloatArray_dispose(spine->vertices);
	spAnimationState_dispose(spine->sp_anim_state);
	spSkeleton_dispose(spine->sp_skel);
	spAnimationStateData_dispose(spine->sp_anim_data);
	spSkeletonData_dispose(spine->sp_skel_data);
	spAtlas_dispose(spine->sp_atlas);
}

static ng_spine_triggered_event_info_t *_spine_next_triggered_event_info(ng_spine_t *instance) {
	if (instance->cur_triggered_event_index < SPINE_MAX_TRIGGERED_EVENTS) {
		return &instance->triggered_events[instance->cur_triggered_event_index++];
	}
	return 0;
}

static void _spine_trigger_actor_anim(entity_t *actor, const char *anim_name) {
	ng_spine_t *instance = &actor->sprite->spine;
	ng_spine_triggered_event_info_t *info = _spine_next_triggered_event_info(instance);
	if (info) {
		strncpy(info->name.cstr, anim_name, SPINE_MAX_STRING_SIZE);
		info->name.cstr[SPINE_MAX_STRING_SIZE - 1] = '\0';
		info->name.len = (uint8_t)strnlen(info->name.cstr, SPINE_MAX_STRING_SIZE);
		info->name.truncated = (info->name.len == SPINE_MAX_STRING_SIZE - 1);
	}
}

static void spine_event_listener(spAnimationState *sp_anim_state, spEventType sp_event_type, spTrackEntry *sp_track_entry, spEvent *sp_event) {
	ng_spine_t *spine = (ng_spine_t *)sp_anim_state->userData;
	if (!spine || !spine->actor)
		return;

	entity_t *actor = spine->actor;
	bool enable_logging = 0;
	spAnimation *animation = sp_track_entry ? sp_track_entry->animation : NULL;
	const char *anim_name = (sp_track_entry && animation) ? animation->name : "";
	int32_t track_index = sp_track_entry ? sp_track_entry->trackIndex : 0;
	if (strcmp(anim_name, "<empty>") == 0) {
		return;
	}

	switch (sp_event_type) {
	case SP_ANIMATION_START: {
		if (track_index == 0 && enable_logging) {
			printf("Start: %.*s %s (%d)\n", (int)actor->key.size, actor->key.data, anim_name, track_index);
		}
		break;
	}

	case SP_ANIMATION_INTERRUPT: {
		if (enable_logging) {
			printf("Interrupt: %.*s %s (%d)\n", (int)actor->key.size, actor->key.data, anim_name, track_index);
		}
		break;
	}

	case SP_ANIMATION_END: {
		if (enable_logging) {
			printf("End: %.*s %s (%d)\n", (int)actor->key.size, actor->key.data, anim_name, track_index);
		}

		if(track_index == 0) {
			_spine_trigger_actor_anim(actor, anim_name);
		}
		break;
	}

	case SP_ANIMATION_COMPLETE: {
		if (enable_logging) {
			printf("Complete: %.*s %s (%d)\n", (int)actor->key.size, actor->key.data, anim_name, track_index);
		}
		_spine_trigger_actor_anim(actor, anim_name);

		// TODO: if a pool of randomized follow-up animations exists, pick one and transition
		// auto* randomAnims = userData->randomNextAnimations;
		// if (randomAnims && !randomAnims->empty()) {
		//     // Standard MSVC LCG pseudo-random generator
		//     state->rand_seed = state->rand_seed * 0x343fd + 0x269ec3;
		//     size_t randIndex = static_cast<size_t>((state->rand_seed >> 16) % randomAnims->size());

		//     GGString* nextAnimString = (*randomAnims)[randIndex];
		//     if (nextAnimString) {
		//         const char* nextAnimName = nextAnimString->c_str();
		//         spine::String spineAnimName(nextAnimName);

		//         state->setAnimation(0, &spineAnimName, false);
		//         state->update(0.0f);
		//         state->apply(userData->skeleton);
		//     }
		// }
		break;
	}

	case SP_ANIMATION_EVENT: {
		if (!sp_event || !sp_event->data || !sp_event->data->name)
			break;

		const char *event_name = sp_event->data->name;
		if (enable_logging) {
			printf("Event: %.*s %s (%f)\n", (int)actor->key.size, actor->key.data, event_name, sp_event->time);
		}

		_spine_trigger_actor_anim(actor, event_name);
		break;
	}

	case SP_ANIMATION_DISPOSE: {
		if (enable_logging) {
			printf("Dispose: %.*s %s (%d)\n", (int)actor->key.size, actor->key.data, anim_name, track_index);
		}
		_spine_trigger_actor_anim(actor, anim_name);
		break;
	}

	default:
		if (enable_logging) {
			printf("Unhandled Spine event: %.*s %s (%d)\n", (int)actor->key.size, actor->key.data, anim_name, track_index);
		}
		break;
	}
}

static uint32_t spine_max_update_intervals(void) {
	uint32_t max_intervals = state->max_update_intervals;

	if (max_intervals == 0) {
		int32_t app_mode = 2; // TODO: app_render_quality();

		int32_t default_value;
		if (app_mode == 0) {
			default_value = 3;
		} else if (app_mode == 1 || app_mode == 2) {
			default_value = 2;
		} else {
			default_value = 1;
		}

		max_intervals = ng_dict_int_or(ng_dict(prefs_get(&state->default_prefs, NG_STRING("spineUpdateIntervals"))), NG_STRING("spineUpdateIntervals"), default_value);
		if (max_intervals == 0) {
			max_intervals = 1;
		}

		state->max_update_intervals = max_intervals;
	}

	return max_intervals;
}

static uint16_t spine_next_update_interval(void) {
	uint32_t n = state->spine_next_update_interval_counter++;
	return (uint16_t)((n + 1) % spine_max_update_intervals()) + 1;
}

static uint16_t spine_next_half_update_interval(void) {
	uint32_t n = state->spine_next_update_interval_counter++;
	return (uint16_t)((n + 1) % (spine_max_update_intervals() * 2)) + 1;
}

static void spine_make_instance(ng_spine_t *spine) {
	spSkeleton *sp_skel = spSkeleton_create(spine->sp_skel_data);
	spine->sp_skel = sp_skel;
	spAnimationState *sp_anim_state = spAnimationState_create(spine->sp_anim_data);
	spine->sp_anim_state = sp_anim_state;
	spSkeletonClipping *sp_clip = spSkeletonClipping_create();
	spine->sp_clip = sp_clip;
	spine->sp_anim_state->listener = spine_event_listener;
	spine->sp_anim_state->userData = (void *)(uintptr_t)spine;
	spine->update_interval = spine_next_update_interval();
	spine->half_update_interval = spine_next_half_update_interval();
	spSkeleton_setToSetupPose(sp_skel);
	spAnimationState_update(sp_anim_state, 0.0f);
	spAnimationState_apply(sp_anim_state, sp_skel);
	spSkeleton_update(sp_skel, 0.0f);
	spSkeleton_updateWorldTransform(sp_skel);
	spine->vertices = spFloatArray_create(12);
}

static void spine_set_anim_index(ng_spine_t *instance, int track_index, int index, int loop) {
	NG_ASSERT(index >= 0 && index < instance->sp_skel->data->animationsCount);
	spAnimation *sp_anim = instance->sp_skel->data->animations[index];
	spAnimationState_setAnimation(instance->sp_anim_state, track_index, sp_anim, loop);
}

static int spine_anim_by_name(ng_spine_t *instance, ng_string_t name) {
	for (int i = 0; i < instance->sp_skel->data->animationsCount; i++) {
		if (str_cequals(name, instance->sp_skel->data->animations[i]->name)) {
			return i;
		}
	}
	return -1;
}

static ng_string_t spine_anim_name_by_index(ng_spine_t *instance, int index) {
	NG_ASSERT(index >= 0 && index < instance->sp_skel->data->animationsCount);
	return NG_STRING(instance->sp_skel->data->animations[index]->name);
}

static void spine_set_animation_ex(ng_spine_t *instance, int anim_index, int track_index, bool loop, float start_time, float end_time, float mix_duration) {
	spAnimation *sp_anim = instance->sp_skel->data->animations[anim_index];
	spTrackEntry *entry = spAnimationState_setAnimation(instance->sp_anim_state, track_index, sp_anim, loop ? 1 : 0);
	if (entry) {
		entry->animationStart = start_time;
		if (start_time > 0.0f) {
			entry->animationLast = start_time - 1.1920929e-07f;
		}
		entry->animationEnd = end_time;
		if (mix_duration != 0.0f) {
			entry->mixDuration = mix_duration;
		}
	}
}

static void spine_add_animation(ng_spine_t *instance, int anim_index, int track_index, bool loop, float delay) {
	spAnimation *sp_anim = instance->sp_skel->data->animations[anim_index];
	if (sp_anim) {
		spAnimationState_addAnimation(instance->sp_anim_state, track_index, sp_anim, loop ? 1 : 0, delay);
	}
}

static void _spine_clear(void *ptr, size_t size) {
	memset(ptr, 0, size);
}

static void spine_rewind_triggered_events(ng_spine_t *instance) {
	instance->cur_triggered_event_index = 0;
	_spine_clear(instance->triggered_events, sizeof(instance->triggered_events));
}

static uint16_t spine_frame_interval(int32_t factor) {
	return (uint16_t)(state->frame_count % (spine_max_update_intervals() * factor)) + 1;
}

static void spine_update(entity_t *e, ng_spine_t *this, float delta, uint8_t hidden) {
	spAnimationState_update(this->sp_anim_state, delta);

	uint32_t flags = e->flags;
	bool perform_full_update = false;

	if (!((flags >> 2) & 1)) {
		perform_full_update = true;
	} else if (hidden || ((flags >> 4) & 1)) {
		uint16_t target_interval = spine_frame_interval(2);
		if (this->half_update_interval == target_interval) {
			perform_full_update = true;
		}
	} else {
		if (!((flags >> 1) & 1)) {
			perform_full_update = true;
		} else {
			uint16_t target_interval = spine_frame_interval(1);
			if (this->update_interval == target_interval) {
				perform_full_update = true;
			}
		}
	}

	if (perform_full_update) {
		spAnimationState_apply(this->sp_anim_state, this->sp_skel);
		spSkeleton_updateWorldTransform(this->sp_skel);
		this->world_dirty = 0;
		// GGSpineSprite__update_drawables(this);

		e->flags |= 0xc;
	}
}

static ng_string_t spine_get_track(ng_spine_t *instance, int track_index) {
	spTrackEntry *sp_track_entry = spAnimationState_getCurrent(instance->sp_anim_state, track_index);
	if (sp_track_entry) {
		return NG_STRING(sp_track_entry->animation->name);
	}
	return (ng_string_t){0, 0};
}

static backend_texture_t spine_load_texture(const spAtlasPage *sp_page) {
	backend_texture_t texture = {0};
	spine_page_texture_t *page_texture = (spine_page_texture_t *)sp_page->rendererObject;
	if (page_texture) {
		texture = gfx_load_texture_cached(page_texture->name, NG_IMAGE_TYPE_KTX, &page_texture->cache);
	}
	return texture;
}

static void spine_draw_layer(ng_spine_t *instance) {
	spSkeleton *sp_skel = instance->sp_skel;
	spSkeletonClipping *sp_clip = instance->sp_clip;
	backend_texture_t texture;
	const bool deform_active = gfx_deform && gfx_deform->kind != DEFORM_NONE;
	const float deform_bounds[4] = {sp_skel->data->x, sp_skel->data->y, sp_skel->data->width, sp_skel->data->height};
	const bool light_pass = ps_rendering_light_pass() != 0;
	for (int slot_index = 0; slot_index < sp_skel->slotsCount; ++slot_index) {
		spSlot *slot = sp_skel->drawOrder[slot_index];
		if (spine_slot_is_light_source(slot) != light_pass) {
			spSkeletonClipping_clipEnd(sp_clip, slot);
			continue;
		}
		if (!slot->attachment) {
			spSkeletonClipping_clipEnd(sp_clip, slot);
			continue;
		}

		// Early out if the slot color is 0 or the bone is not active
		if (slot->color.a == 0 || !slot->bone->active) {
			spSkeletonClipping_clipEnd(sp_clip, slot);
			continue;
		}

		spFloatArray *vertices = instance->vertices;
		int vertices_count = 0;
		float *uvs = NULL;
		uint16_t *indices;
		int indices_count = 0;
		spColor *att_color = NULL;

		if (slot->attachment->type == SP_ATTACHMENT_REGION) {
			static uint16_t quad_indices[] = {0, 1, 2, 2, 3, 0};
			spRegionAttachment *region = (spRegionAttachment *)slot->attachment;
			att_color = &region->color;

			// Early out if the slot color is 0
			if (att_color->a == 0) {
				spSkeletonClipping_clipEnd(sp_clip, slot);
				continue;
			}

			spFloatArray_setSize(vertices, 8);
			spRegionAttachment_computeWorldVertices(region, slot->bone, vertices->items, 0, 2);
			vertices_count = 4;
			uvs = region->uvs;
			indices = quad_indices;
			indices_count = 6;
			const spAtlasPage *sp_page = ((spAtlasRegion *)region->rendererObject)->page;
			texture = spine_load_texture(sp_page);

		} else if (slot->attachment->type == SP_ATTACHMENT_MESH) {
			spMeshAttachment *mesh = (spMeshAttachment *)slot->attachment;
			att_color = &mesh->color;
			// Early out if the slot color is 0
			if (att_color->a == 0) {
				spSkeletonClipping_clipEnd(sp_clip, slot);
				continue;
			}

			spFloatArray_setSize(vertices, mesh->super.worldVerticesLength);
			spVertexAttachment_computeWorldVertices(&mesh->super, slot, 0, mesh->super.worldVerticesLength, vertices->items, 0, 2);
			vertices_count = mesh->super.worldVerticesLength >> 1;
			uvs = mesh->uvs;
			indices = mesh->triangles;
			indices_count = mesh->trianglesCount;
			const spAtlasPage *sp_page = ((spAtlasRegion *)mesh->rendererObject)->page;
			texture = spine_load_texture(sp_page);
		} else if (slot->attachment->type == SP_ATTACHMENT_CLIPPING) {
			spClippingAttachment *clip = (spClippingAttachment *)slot->attachment;
			spSkeletonClipping_clipStart(sp_clip, slot, clip);
			continue;
		} else {
			spSkeletonClipping_clipEnd(sp_clip, slot);
			continue;
		}

		float rr = sp_skel->color.r * slot->color.r * att_color->r;
		float gg = sp_skel->color.g * slot->color.g * att_color->g;
		float bb = sp_skel->color.b * slot->color.b * att_color->b;
		float aa = sp_skel->color.a * slot->color.a * att_color->a;
		if (light_pass) {
			/* Light buffer: white intensity mask. The falloff gradient lives in the
			 * texture alpha; the room/actor tint must not color the light. */
			rr = 1.0f;
			gg = 1.0f;
			bb = 1.0f;
			aa = slot->color.a * att_color->a;
		}
		uint8_t r = (uint8_t)(rr * 255);
		uint8_t g = (uint8_t)(gg * 255);
		uint8_t b = (uint8_t)(bb * 255);
		uint8_t a = (uint8_t)(aa * 255);

		if (spSkeletonClipping_isClipping(sp_clip)) {
			spSkeletonClipping_clipTriangles(sp_clip, vertices->items, vertices_count << 1, indices, indices_count, uvs, 2);
			vertices = sp_clip->clippedVertices;
			vertices_count = sp_clip->clippedVertices->size >> 1;
			uvs = sp_clip->clippedUVs->items;
			indices = sp_clip->clippedTriangles->items;
			indices_count = sp_clip->clippedTriangles->size;
		}

		// there might be no geometry to render after clipping
		if ((0 == vertices_count) || (0 == indices_count)) {
			spSkeletonClipping_clipEnd(sp_clip, slot);
			continue;
		}

		backend_push_blend();

		{
			spBlendMode blend_mode = slot->data->blendMode;
			switch (blend_mode) {
			case SP_BLEND_MODE_NORMAL:
				backend_set_blend(BACKEND_BLEND_NORMAL);
				break;
			case SP_BLEND_MODE_MULTIPLY:
				backend_set_blend(BACKEND_BLEND_MULTIPLY);
				break;
			case SP_BLEND_MODE_ADDITIVE:
				backend_set_blend(BACKEND_BLEND_ADD);
				break;
			case SP_BLEND_MODE_SCREEN:
				backend_set_blend(BACKEND_BLEND_SCREEN);
				break;
			}
		}

		backend_color4b(r, g, b, a);
		backend_enable_texture();
		backend_texture_bind(texture);
		backend_mark_light_source(light_pass);
		if (gfx_stan_active && spine_slot_uses_stan_shader(slot)) {
			color_t tint = {r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f};
			stan_begin(tint);
			for (int j = 0; j < indices_count; j++) {
				int vi = indices[j] * 2;
				stan_vertex(vertices->items[vi], vertices->items[vi + 1], uvs[vi], uvs[vi + 1]);
			}
			stan_end();
		} else if (deform_active) {
			deform_begin(gfx_deform, deform_bounds);
			for (int j = 0; j < (int)vertices_count; j++)
				deform_vertex(vertices->items[j * 2], vertices->items[j * 2 + 1], uvs[j * 2], uvs[j * 2 + 1]);
			for (int j = 0; j < indices_count; j++)
				deform_index(indices[j]);
			deform_end();
		} else {
			backend_begin_triangles();
			for (int j = 0; j < indices_count; j++) {
				int vi = indices[j] * 2;
				backend_vertex2f_uv2f(vertices->items[vi], vertices->items[vi + 1], uvs[vi], uvs[vi + 1]);
			}
			backend_end();
		}
		backend_mark_light_source(false);
		backend_pop_blend();

		spSkeletonClipping_clipEnd(sp_clip, slot);
	}
	spSkeletonClipping_clipEnd2(sp_clip);
}

static bool spine_track_is_complete(ng_spine_t *instance, int track_index) {
	spTrackEntry *entry = spAnimationState_getCurrent(instance->sp_anim_state, track_index);
	if (entry) {
		return entry->trackTime >= (entry->animationEnd - entry->animationStart);
	}
	return true;
}

static spSkin *spine_get_skin_by_name(ng_spine_t *instance, ng_string_t name) {
	for (int i = 0; i < instance->sp_skel_data->skinsCount; i++) {
		if (str_cequals(name, instance->sp_skel_data->skins[i]->name)) {
			return instance->sp_skel_data->skins[i];
		}
	}
	return 0;
}

static void spine_update_state(ng_spine_t *instance) {
	spAnimationState_update(instance->sp_anim_state, 0);
	spAnimationState_apply(instance->sp_anim_state, instance->sp_skel);
	instance->world_dirty = 1;
}

static void spine_set_attachment(entity_t *e, ng_string_t slot, ng_string_t name) {
    // mtx_lock(&this->mutex);

    e->flags &= ~0x4;

	char slot_c[256];
	uint32_t slot_len = NG_MIN(slot.size, (uint32_t)sizeof(slot_c) - 1);
	memcpy(slot_c, slot.data, slot_len);
	slot_c[slot_len] = '\0';

	char name_c[256];
	uint32_t name_len = NG_MIN(name.size, (uint32_t)sizeof(name_c) - 1);
	memcpy(name_c, name.data, name_len);
	name_c[name_len] = '\0';
	
    bool missing = false;
    if (name.size) {
        spAttachment *att = spSkeleton_getAttachmentForSlotName(e->sprite->spine.sp_skel, slot_c, name_c);
        missing = (att == NULL);
    }

    if (!missing) {
        spSkeleton_setAttachment(e->sprite->spine.sp_skel, slot_c, name_c);
    } else {
        fprintf(stderr, "Attachment %s:%s doesn't exist. (3)", slot_c, name_c);
    }

    // mtx_unlock(&this->mutex);
}
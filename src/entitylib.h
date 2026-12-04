static ng_game_image *to_image(ng_value_t value);
static ng_string_t spine_get_track(ng_spine_t *instance, int track_index);
static ng_string_t _dbg_img_name(ng_game_image *image);
static void obj_check_triggers(entity_t *self, uint8_t do_callback);

static int32_t cmdObjectAlpha(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 2) {
		entity_t *e = vm_get_entity(thread, 0);
		float alpha = to_float(vm_get(thread, 1));
		e->color.a = alpha;
	} else if (num_params == 4) {
		entity_t *e = vm_get_entity(thread, 0);

		int easing = ng_int(vm_get(thread, 1));
		float time = to_float(vm_get(thread, 2));
		float alpha = to_float(vm_get(thread, 3));
		ng_motor_from_to_float(&e->alpha_motor, e->color.a, alpha, time, easing);
	}
	return 0;
}

static int32_t cmdObjectAlphaFromTo(dink_thread_t *thread, uint32_t num_params) {
	entity_t *entity = vm_get_entity(thread, 0);
	int easing = ng_int(vm_get(thread, 1));
	float time = to_float(vm_get(thread, 2));
	float from = to_float(vm_get(thread, 3));
	float to = to_float(vm_get(thread, 4));
	entity->alpha_motor.float_value = from;
	ng_motor_from_to_float(&entity->alpha_motor, from, to, time, easing);
	return 0;
}

static int32_t cmdSayLine(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 0) {
		sayline_stop(NULL);
		return 0;
	}

	entity_t *actor = 0;
	ng_value_t v = vm_get(thread, 0);
	uint32_t start_text_index = 0;

	if (v.type == NGDictionary) {
		actor = vm_get_entity(thread, 0);
		start_text_index = 1;
	}
	if (!actor) {
		actor = state->scene.actor;
	}
	if (!actor || actor->room != state->scene.room)
		return 0;

	if (start_text_index < num_params) {
		for (uint32_t i = start_text_index; i < num_params; i++) {
			ng_value_t arg = vm_get(thread, i);
			if (arg.type == NGString) {
				ng_string_t text = ng_str(arg);
				say_lines(actor, text);
			} else if (arg.type == NGArray) {
				ng_array_t *arr = ng_arr(arg);
				for (uint32_t j = 0; j < arr->size; j++) {
					ng_value_t elem = arr->data[j];
					if (elem.type == NGString) {
						ng_string_t text = ng_str(elem);
						say_lines(actor, text);
					} else {
						fprintf(stderr, "sayLine: invalid array element type %d\n", elem.type);
					}
				}
			} else {
				fprintf(stderr, "sayLine: invalid argument type %d\n", arg.type);
			}
		}
	}

	return 0;
}

static int32_t cmdObjectState(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);

	if (num_params == 1) {
		vm_push(thread, ng_integer(e ? e->state : 0));
		return 1;
	}

	int flags = num_params == 3 ? ng_int(vm_get(thread, 2)) : 0;
	bool bit13 = NG_TEST_BIT(flags, 0xd);
	ng_value_t v = vm_get(thread, 1);
	bool is_str = v.type == NGString;
	ng_string_t name;

	if (is_str) {
		name = ng_str(v);
		if (!name.size) name = NG_STRING("default");
	} else {
		int idx = to_int(v);
		name = obj_anim_name_at_index(e, idx);
		if (!name.size) name = NG_STRING("default");
	}

	e->zsort_id = ++state->game.zsort_id;
	set_anim(state->arena, e, name);

	if (is_str) {
		if (NG_TEST_BIT(flags, 0xb)) e->untouchable = 0;
		if (NG_TEST_BIT(flags, 0xc)) e->untouchable = 1;
		if (NG_TEST_BIT(flags, 0x9)) e->hidden = 1;
		if (NG_TEST_BIT(flags, 0xa)) e->hidden = 0;
	}

	vm_set(state->arena, e->table, NG_STRING("state"), is_str ? v : ng_string(state->arena, name.data, name.size));

	if (e->table.type == NGNull) return 0;

	// if (e->state_change_nest >= 5) {
	// 	vm_raise_error(thread, "Nested stateChange in %.*s", (int)e->key.size, e->key.data);
	// 	return 0;
	// }
	// e->state_change_nest++;
	vm_call_table_func(e->table, NG_STRING("receiveStateChange"), ng_integer(bit13 ? 1 : 0));
	// e->state_change_nest--;
	return 0;
}

static int32_t cmdObjectTouchable(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if(!e) {
		fprintf(stderr, "cmdObjectTouchable: entity not found\n");
		return 0;
	}
	if (num_params == 1) {
		vm_push(thread, ng_integer(!e->untouchable));
		return 1;
	} else if (num_params == 2) {
		if (e) {
			e->untouchable = !ng_int(vm_get(thread, 1));
		}
	} else {
		NG_ASSERT(0 && "Invalid number parameters");
	}
	return 0;
}

static int32_t cmdObjectHidden(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		vm_push(thread, ng_integer(e->hidden));
		return 1;
	} else if (num_params == 2) {
		if (e) {
			int hidden = ng_int(vm_get(thread, 1));
			printf("%.*s:%d %s entity %.*s\n", (int)thread->closure->func->name.size, thread->closure->func->name.data, thread->closure->pc, hidden ? "Hide" : "Show", (int)e->key.size, e->key.data);
			e->hidden = hidden;
			e->zsort_id = ++state->game.zsort_id;
		}
	} else {
		NG_ASSERT(0 && "Invalid number parameters");
	}
	return 0;
}

static int32_t cmdActorWalkSpeed(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		vm_push(thread, ng_point(e->walk_speed.x, e->walk_speed.y));
		return 1;
	} else if (num_params == 2) {
		e->walk_speed = to_point(vm_get(thread, 1));
		return 0;
	} else {
		NG_ASSERT(0 && "Invalid number parameters");
	}
	return 0;
}

static int32_t cmdActorMasterScale(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		vm_push(thread, ng_point(e->walk_speed.x, e->walk_speed.y));
		return 1;
	} else if (num_params == 2) {
		e->master_scale = to_point(vm_get(thread, 1));
		return 0;
	} else {
		NG_ASSERT(0 && "Invalid number parameters");
	}
	return 0;
}

static int32_t cmdActorRemapAnimation(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	uint8_t no_stand = 0;
	ng_value_t remap_table = ng_null();
	if (vm_get_type(thread, 1) == NGDictionary) {
		remap_table = vm_get(thread, 1);
	}
	if (num_params == 3) {
		no_stand = ng_int(vm_get(thread, 2));
	}
	obj_remap_animation_name(e, remap_table, no_stand);
	return 0;
}

static int32_t cmdEntityUsePos(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		ng_point_t use_pos = obj_use_pos(e);
		vm_push(thread, ng_point(use_pos.x, use_pos.y));
		return 1;
	} else if (num_params == 2) {
		ng_point_t pos = {0, 0};
		int32_t dir = 0;
		vm_get_point_ex(thread, 1, &pos, &dir, 0);
		obj_set_use_pos(e, pos, dir);
		e->dirty_use = 1;
	} else if (num_params == 3) {
		ng_point_t pos = {0, 0};
		vm_get_point_ex(thread, 1, &pos, 0, 0);
		int32_t dir = ng_int(vm_get(thread, 2));
		obj_set_use_pos(e, pos, dir);
	} else {
		NG_ASSERT(0 && "Invalid number parameters");
	}
	return 0;
}

static int32_t cmdEntityAt(dink_thread_t *thread, uint32_t num_params) {
	ng_point_t out_point = {0, 0};
	int32_t facing_dir = 4;

	entity_t *entity = vm_get_entity(thread, 0);
	if (!entity) {
		NG_ASSERT(0 && "Invalid entity");
	}

	if (entity->type == ENTITY_TYPE_OBJECT) {
		if (num_params == 2) {
			vm_get_point_ex(thread, 1, &out_point, 0, 0);
			obj_set_room_position(entity, out_point, 0);
			return 0;
		}

		NG_ASSERT(0 && "Invalid number parameters for objectAt");
	}

	bool is_void_room = false;
	ng_room *room = NULL;

	if (num_params == 3) {
		room = vm_get_room(thread, 1);
		if (!room) {
			NG_ASSERT(0 && "Invalid target room");
		}

		vm_get_point_ex(thread, 2, &out_point, &facing_dir, 0);
	} else if (num_params == 2) {
		entity_t *target_entity = NULL;

		if (vm_get_type(thread, 1) == NGPoint) {
			vm_get_point_ex(thread, 1, &out_point, &facing_dir, &target_entity);
		} else {
			vm_get_point_ex(thread, 1, &out_point, &facing_dir, &target_entity);

			if (!target_entity) {
				room = vm_get_room(thread, 1);
				if (room && str_cequals(room->key, "Void")) {
					is_void_room = true;
				}
			} else {
				room = target_entity->room;
			}
		}
	} else {
		NG_ASSERT(0 && "Invalid number parameters for actorAt");
	}

	if (room && entity->room_id != room->id) {
		if (entity->room_id != 0) {
			ng_room *old_room = ng_room_by_id(entity->room_id);
			if (old_room) {
				vm_call_root_func(NG_STRING("_receiveExitActor"), entity->table);
				room_remove_actor(old_room, entity);
			}
		}

		room_add_actor(room, entity);

		if (room == state->scene.room) {
			vm_call_root_func(NG_STRING("_receiveEnterActor"), entity->table);
		}
	}

	if (!is_void_room) {
		obj_put_at(entity, out_point, facing_dir);
	}

	return 0;
}

static int32_t cmdActorSpineCostume(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_string_t costume_str = ng_str(vm_get(thread, 1));
	ng_string_t skin_str = num_params == 3 ? ng_str(vm_get(thread, 2)) : (ng_string_t){0, 0};
	obj_set_costume(e, costume_str, (ng_string_t){0, 0}, 1);

	if (skin_str.size) {
		obj_set_skin(e, skin_str);
	}

	return 0;
}

static int32_t cmdObjectOffset(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 2) {
		ng_point_t to;
		vm_get_point_ex(thread, 1, &to, 0, 0);
		e->offset = to;
	} else if (num_params == 4) {
		int method = ng_int(vm_get(thread, 1));
		float time = to_float(vm_get(thread, 2));
		ng_point_t to = ng_pt(vm_get(thread, 3));
		ng_point_t from = e->offset;
		ng_motor_from_to_point(&e->offset_motor, from, to, time, method);
	} else if (num_params == 5) {
		int method = ng_int(vm_get(thread, 1));
		float time = to_float(vm_get(thread, 2));
		ng_point_t from = ng_pt(vm_get(thread, 3));
		ng_point_t to = ng_pt(vm_get(thread, 4));
		e->offset = from;
		ng_motor_from_to_point(&e->offset_motor, from, to, time, method);
	} else {
		NG_ASSERT(0 && "Invalid number of parameters");
	}
	return 0;
}

static int32_t cmdEntityScale(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		vm_push(thread, ng_float(e->scale.x));
		return 1;
	} else if (num_params == 2) {
		float scale = to_float(vm_get(thread, 1));
		e->scale = (ng_point_t){scale, scale};
	} else if (num_params == 3) {
		float scaleX = to_float(vm_get(thread, 1));
		float scaleY = to_float(vm_get(thread, 2));
		e->scale = (ng_point_t){scaleX, scaleY};
	} else if (num_params == 4) {
		int easing = ng_int(vm_get(thread, 1));
		float time = to_float(vm_get(thread, 2));
		float to = to_float(vm_get(thread, 3));
		ng_motor_from_to_point(&e->scale_motor, e->scale, (ng_point_t){to, to}, time, easing);
	} else if (num_params == 5) {
		int easing = ng_int(vm_get(thread, 1));
		float time = to_float(vm_get(thread, 2));
		float from = to_float(vm_get(thread, 3));
		float to = to_float(vm_get(thread, 4));
		e->scale = (ng_point_t){from, from};
		ng_motor_from_to_point(&e->scale_motor, (ng_point_t){from, from}, (ng_point_t){to, to}, time, easing);
	} else {
		NG_ASSERT(0 && "Invalid number parameters");
	}
	return 0;
}

static int32_t cmdActorLockFacing(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	obj_lock_facing(e, ng_int(vm_get(thread, 1)));
	return 0;
}

static int32_t cmdActorSpineSkin(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_string_t skin = ng_str(vm_get(thread, 1));
	obj_set_skin(e, skin);
	return 0;
}

static int32_t cmdIsActorWalking(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	vm_push(thread, ng_integer(e->walking_flag));
	return 1;
}

static int32_t cmdIsActorInRoom(dink_thread_t *thread, uint32_t num_params) {
	ng_room *current_room = state->scene.room;
	if (!current_room) {
		vm_push(thread, ng_integer(0));
		return 1;
	}

	entity_t *selected_actor = state->scene.actor;

	if (num_params >= 1) {
		if (vm_get_type(thread, 0)) {
			entity_t *e = vm_get_entity(thread, 0);
			selected_actor = e;
		} else {
			selected_actor = 0;
		}
	}

	if (num_params >= 2) {
		current_room = vm_get_room(thread, 1);
	}

	uint8_t is_in_room = 0;
	if (selected_actor && current_room) {
		is_in_room = (selected_actor->room == current_room) ? 1 : 0;
	}

	vm_push(thread, ng_integer(is_in_room));
	return 1;
}

static int32_t cmdActorCameraOffset(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		ng_point_t current_offset = obj_camera_offset(e);
		vm_push(thread, ng_point(current_offset.x, current_offset.y));
		return 1;
	}

	ng_point_t offset = vm_get_point(thread, 1);
	e->camera_offset = offset;

	return 0;
}

static int32_t cmdCreateActor(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t key = ng_str(vm_get(thread, 0));
	ng_value_t table = vm_get(thread, 1);
	ng_string_t anim = {0, 0};
	if (num_params == 3) {
		anim = ng_str(vm_get(thread, 2));
	} else {
		NG_ASSERT(num_params == 2 && "Invalid number of parameters");
	}
	ng_log("Creating actor with key %.*s and anim %.*s\n", (int)key.size, key.data, (int)anim.size, anim.data);
	entity_t *e = obj_new_with_anim(key, anim, 0);
	e->table = table;
	e->type = ENTITY_TYPE_ACTOR;
	ng_dict_set(state->arena, ng_dict(e->table), NG_STRING("_id"), ng_integer(e->id));
	ng_dict_set(state->arena, ng_dict(e->table), NG_STRING("_key"), ng_string(state->arena, key.data, key.size));
	ng_dict_set(state->arena, ng_dict(e->table), NG_STRING("_type"), ng_integer((int)e->type));
	ng_room *room = state->scene.room;
	if (room) {
		room_add_entity(room, 0, e);
	}
	return 0;
}

static int32_t cmdEntityUseLighting(dink_thread_t *thread, uint32_t num_params) {
	entity_t* e = vm_get_entity(thread, 0);
	e->use_lighting = (uint8_t)to_int(vm_get(thread, 1));
	return 0;
}

static int32_t cmdSetSelectedActor(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	scene_set_actor(e);
	return 0;
}

static int32_t cmdCreateSpineActor(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t key = ng_str(vm_get(thread, 0));
	ng_value_t table = vm_get(thread, 1);
	ng_string_t anim = {0, 0};
	if (num_params == 3) {
		anim = ng_str(vm_get(thread, 2));
	} else {
		NG_ASSERT(num_params == 2 && "Invalid number of parameters");
	}
	printf("Creating spine actor with key %.*s and anim %.*s\n", (int)key.size, key.data, (int)anim.size, anim.data);
	entity_t *e = obj_new_with_anim(key, anim, 1);
	e->table = table;
	e->type = ENTITY_TYPE_ACTOR;
	ng_dict_set(state->arena, ng_dict(e->table), NG_STRING("_id"), ng_integer(e->id));
	ng_dict_set(state->arena, ng_dict(e->table), NG_STRING("_key"), ng_string(state->arena, key.data, key.size));
	ng_dict_set(state->arena, ng_dict(e->table), NG_STRING("_type"), ng_integer((int)e->type));
	ng_room *room = state->scene.room;
	if (room) {
		room_add_entity(room, 0, e);
	}
	return 0;
}

static int32_t cmdEntityHotspot(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		ng_value_t arr_v = ng_array(state->arena);
		ng_array_t *arr = ng_arr(arr_v);
		ng_quad_t hotspot;
		obj_hotspot(e, &hotspot);
		ng_arr_append(state->arena, arr, ng_point(hotspot.p1.x, hotspot.p1.y));
		ng_arr_append(state->arena, arr, ng_point(hotspot.p2.x, hotspot.p2.y));
		ng_arr_append(state->arena, arr, ng_point(hotspot.p3.x, hotspot.p3.y));
		ng_arr_append(state->arena, arr, ng_point(hotspot.p4.x, hotspot.p4.y));
		vm_push(thread, arr_v);
		return 1;
	} else {
		ng_point_t p1 = ng_pt(vm_get(thread, 1));
		ng_point_t p2 = ng_pt(vm_get(thread, 2));
		e->hotspot = (ng_quad_t){p1, (ng_point_t){p2.x, p1.y}, p2, (ng_point_t){p1.x, p2.y}};
		e->dirty_use = 1;
	}
	return 0;
}

static int32_t cmdObjectRenderOffset(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_point_t pos = vm_get_point(thread, 1);
	e->render_offset = pos;
	return 0;
}

static int32_t cmdObjectProp(dink_thread_t *thread, uint32_t num_params) {
	NG_ASSERT(num_params == 3);
	entity_t *e = vm_get_entity(thread, 0);
	NG_ASSERT(e && "objectProp target entity not found");
	ng_string_t name = ng_str(vm_get(thread, 1));
	ng_value_t value = vm_get(thread, 2);

	if (str_cequals(name, "talkdist")) {
		e->talk_dist = to_point(value);
	} else if (str_cequals(name, "givedist")) {
		e->give_dist = to_point(value);
	} else if (str_cequals(name, "controller_dist")) {
		e->controller_dist = to_float(value);
	} else if (str_cequals(name, "turntime")) {
		e->turn_time = to_float(value);
	} else if (str_cequals(name, "noflip")) {
		e->no_flip = to_int(value);
	} else if (str_cequals(name, "empty_animation")) {
		e->has_empty_anim = to_int(value);
	} else {
		vm_dump_callstack(thread);
		NG_ASSERT(0 && "Invalid property name");
	}

	return 0;
}

static int32_t cmdDeleteObject(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (e)
		e->deleted = 1;
	if (e && e->sprite) {
		scene_delete_image(e->sprite);
	}
	return 0;
}

static int32_t cmdActorUseWalkboxSet(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (e) {
		e->use_walkbox_set = ng_int(vm_get(thread, 1));
	}
	return 0;
}

static int32_t cmdPlayAnimation(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if(!e) {
		fprintf(stderr, "playAnimation with null entity\n");
		vm_dump_callstack(thread);
		return 0;
	}
	ng_value_t anim_value = vm_get(thread, 1);
	int flags = num_params > 2 ? to_int(vm_get(thread, 2)) : 0;
	float start_frac = 0.f;
	float end_frac = 1.f;
	if (num_params >= 4) {
		start_frac = to_float(vm_get(thread, 3));
	}
	if (num_params == 5) {
		end_frac = to_float(vm_get(thread, 4));
	}
	if (anim_value.type == NGString) {
		ng_string_t anim = ng_str(anim_value);
		obj_play_anim(e, anim, flags, start_frac, end_frac);
	} else if (anim_value.type == NGArray) {
		ng_array_t *anims = ng_arr(anim_value);
		obj_play_anims(e, anims, flags, start_frac, end_frac, 0.f);
	}
	return 0;
}

static int32_t cmdActorStopWalking(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	obj_stop_walking(e);
	return 0;
}

static int32_t cmdActorFace(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (vm_get_type(thread, 1) == NGPoint) {
		ng_point_t pos = ng_pt(vm_get(thread, 1));
		obj_face_position(e, pos, 1);
	} else if (vm_get_type(thread, 1) == NGInteger) {
		int dir = ng_int(vm_get(thread, 1));
		obj_face_dir(e, dir, 1);
	} else {
		entity_t *target_entity = vm_get_entity(thread, 1);
		ng_point_t target_pos = ng_use_pos(target_entity);
		obj_face_position(e, target_pos, 1);
	}
	return 0;
}

static int32_t cmdCreateTextObject(dink_thread_t *thread, uint32_t num_params) {
	ng_font *font = ng_ptr(vm_get(thread, 0));
	ng_value_t text_value = vm_get(thread, 1);
	ng_string_t text = text_value.type == NGString ? ng_str(text_value) : (ng_string_t){0};
	uint32_t flags = num_params == 3 ? ng_int(vm_get(thread, 2)) : 0;
	entity_t *e = obj_new_with_text(state->arena, font, text, flags);
	e->temporary = 1;
	ng_room *current_room = state->scene.room;
	NG_ASSERT(current_room);
	// TODO create method attach to layer
	NG_ASSERT(current_room->entities.count < MAX_OBJECTS_BY_ROOM);
	current_room->entities.data[current_room->entities.count++] = e;
	e->layer = 0;
	e->room = current_room;
	e->room_id = current_room->id;
	ng_dict_set(state->arena, ng_dict(e->table), NG_STRING("_room_id"), ng_integer(e->room_id));

	vm_push(thread, e->table);
	return 1;
}

static int32_t cmdEntityPos(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_point_t pos;
	obj_room_position(e, &pos);
	vm_push(thread, ng_point(pos.x, pos.y));
	return 1;
}

static int32_t cmdObjectPosition(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		ng_point_t pos;
		obj_room_position(e, &pos);
		vm_push(thread, ng_point(pos.x, pos.y));
		return 1;
	} else if (num_params == 2) {
		ng_point_t pos = (ng_point_t){0, 0};
		if (vm_get_point_ex(thread, 1, &pos, NULL, NULL)) {
			obj_set_room_position(e, pos, 0);
		}
	}
	return 0;
}

static int32_t cmdEntityZSort(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		vm_push(thread, ng_integer(e->zsort));
		return 1;
	}
	int sort = to_int(vm_get(thread, 1));
	e->zsort = sort;
	e->zsort_fixed = num_params == 3 && to_int(vm_get(thread, 2));
	e->zsort_id = ++state->game.zsort_id;
	return 0;
}

static int32_t cmdEntityColor(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	
	if(num_params == 1) {
		vm_push(thread, ng_integer(color_to_int(e->color)));
		return 1;
	}

	color_t color = to_color_v(vm_get(thread, 1));
	e->color = color_a(color, e->sprite->color.a);
	return 0;
}

static int32_t cmdActorStopTalking(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 0) {
		sayline_done(-1);
	} else {
		entity_t *e = vm_get_entity(thread, 0);
		stop_talking(e);
	}
	return 0;
}

static int32_t cmdActorWalkTo(dink_thread_t *thread, uint32_t num_params) {
	ng_point_t target_pos = (ng_point_t){0.0f, 0.0f};
	int32_t dir = 0;
	entity_t *e = vm_get_entity(thread, 0);
	int32_t use_dir = dir;
	if (vm_get_type(thread, 1) == NGPoint) {
		target_pos = vm_get_point(thread, 1);
	} else {
		entity_t *tgt_e = vm_get_entity(thread, 1);
		if (tgt_e->type == ENTITY_TYPE_ACTOR && tgt_e->use_pos.x == 0.0f && tgt_e->use_pos.y == 0.0f) {
			ng_point_t room_pos;
			obj_room_position(e, &room_pos);
			target_pos = obj_use_pos_from(tgt_e, room_pos, 1, &dir);
			use_dir = dir;
		} else {
			target_pos = obj_use_pos(tgt_e);
			use_dir = tgt_e->use_dir;
		}
	}

	if (num_params >= 3) {
		use_dir = to_int(vm_get(thread, 2));
	}

	int32_t dest_dir = (use_dir != 0x10) ? use_dir : 0x10;
	obj_walk_to(e, target_pos, dest_dir);

	return 0;
}

static int32_t cmdObjectTargetPos(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 1) {
		entity_t *e = vm_get_entity(thread, 0);
		ng_point_t pos;
		obj_target_pos(e, &pos);
		vm_push(thread, ng_point(pos.x, pos.y));
		return 1;
	} else {
		NG_ASSERT(0 && "Invalid number of parameters");
	}
	return 0;
}

static int32_t cmdObjectRotate(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		vm_push(thread, ng_float(e->rotate_motor.float_value));
		return 1;
	}
	if (num_params == 2) {
		float value = to_float(vm_get(thread, 1));
		e->rotate_motor.float_value = value;
	} else if (num_params == 4) {
		int easing = ng_int(vm_get(thread, 1));
		float duration = to_float(vm_get(thread, 2));
		float to = to_float(vm_get(thread, 3));
		ng_motor_from_to_float(&e->rotate_motor, e->rotate_motor.float_value, to, duration, easing);
	} else if (num_params == 5) {
		int easing = ng_int(vm_get(thread, 1));
		float duration = to_float(vm_get(thread, 2));
		float from = to_float(vm_get(thread, 3));
		float to = to_float(vm_get(thread, 4));
		ng_motor_from_to_float(&e->rotate_motor, from, to, duration, easing);
	} else {
		fprintf(stderr, "objectRotate invalid number of parameters\n");
	}
	return 0;
}

static int32_t cmdEntityAttachEmitter(dink_thread_t *thread, uint32_t num_params) {
	// objectAttachEmitter(actor, name, offset | attachPoint | attach-props
	entity_t *e = vm_get_entity(thread, 0);
	if (!e) {
		fprintf(stderr, "Not an entity");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	ng_string_t name = ng_str(vm_get(thread, 1));
	if (!name.size)
		return 0;

	float angle = 0.0f;
	float size = 1.0f;
	float time = 0.0f;
	int32_t flags = 0x1000;
	ng_string_t attach_point = {0};
	ng_point_t offset = {0, 0};

	if (vm_get_type(thread, 2) == NGString) {
		attach_point = ng_str(vm_get(thread, 2));
	} else if (vm_get_type(thread, 2) == NGPoint) {
		ng_point_t pos = to_point(vm_get(thread, 2));
		if (pos.x || pos.y) {
			offset.x = pos.x;
			offset.y = pos.y;
		}
	} else {
		ng_value_t props_dict = vm_get(thread, 2);

		if (ng_dict_has_key(ng_dict(props_dict), NG_STRING("attachPoint"))) {
			attach_point = ng_dict_str(ng_dict(props_dict), NG_STRING("attachPoint"));
		}

		if (ng_dict_has_key(ng_dict(props_dict), NG_STRING("offset"))) {
			offset = ng_dict_point_or(ng_dict(props_dict), NG_STRING("offset"), (ng_point_t){0, 0});
		}

		if (ng_dict_has_key(ng_dict(props_dict), NG_STRING("size"))) {
			size = ng_dict_float_or(ng_dict(props_dict), NG_STRING("size"), 1.0f);
		}

		if (ng_dict_has_key(ng_dict(props_dict), NG_STRING("angle"))) {
			angle = ng_dict_float_or(ng_dict(props_dict), NG_STRING("angle"), 0.0f);
		}

		if (ng_dict_has_key(ng_dict(props_dict), NG_STRING("time"))) {
			time = ng_dict_float_or(ng_dict(props_dict), NG_STRING("time"), 0.0f);
		}

		if (ng_dict_has_key(ng_dict(props_dict), NG_STRING("flags"))) {
			flags = ng_dict_int_or(ng_dict(props_dict), NG_STRING("flags"), 0x1000);
		}
	}

	int32_t v = obj_attach_emitter(e, name, attach_point, offset, size, angle, time, flags);
	vm_push(thread, ng_integer(v));

	return 1;
}

static int32_t cmdActorSetScreenSpace(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	int state = to_int(vm_get(thread, 1));

	if (e) {
		if(state) {
			e->pos.x = 640.0f;
			e->pos.y = 360.0f;
			scene_add_entity(e);
		} else {
			scene_remove(e);
		}
	} else if(state) {
		fprintf(stderr, "Error: cmdActorSetScreenSpace actor is NULL and state is false\n");
		vm_dump_callstack(thread);
	}

	return 0;
}

static int32_t cmdIsActorTalking(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 0) {
		vm_push(thread, ng_integer(is_talking(0)));
		return 1;
	}

	entity_t *e = vm_get_entity(thread, 0);
	vm_push(thread, ng_integer(is_talking(e)));
	return 1;
}

static int32_t cmdActorTurnTo(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_value_type param_type = vm_get_type(thread, 1);

	if (param_type == NGPoint) {
		ng_point_t pos = to_point(vm_get(thread, 1));
		obj_face_position(e, pos, 2);
	} else if (param_type == NGInteger) {
		int32_t dir = to_int(vm_get(thread, 1));
		obj_face_dir(e, dir, 2);
	} else {
		entity_t *e2 = vm_get_entity(thread, 1);
		ng_point_t pos;
		obj_room_position(e2, &pos);
		obj_face_position(e, pos, 2);
	}

	return 0;
}

static int32_t cmdActorAttachImage(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_game_image *img = to_image(vm_get(thread, 1));
	if (img) {
		ng_point_t offset = to_point(vm_get(thread, 2));
		uint32_t flags = to_int(vm_get(thread, 3));
		// ng_string_t img_name = _dbg_img_name(img);
		//  printf("Attaching image %.*s with offset (%f, %f) and flags 0x%x\n", img_name.size, img_name.data, offset.x, offset.y, flags);
		obj_attach_image(e, img, flags, offset);
	}
	return 0;
}

static int32_t cmdActorDetachImage(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_game_image *img = to_image(vm_get(thread, 1));
	obj_detach_image(e, img);
	return 0;
}

static int32_t cmdActorHasAnimation(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_string_t anim = ng_str(vm_get(thread, 1));
	vm_push(thread, ng_integer(obj_has_animation(e, anim)));
	return 1;
}

static int32_t cmdActorAnimationPlaying(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (!e->sprite || e->sprite->type != IMG_SPINE) {
		vm_push(thread, ng_integer(0));
		return 1;
	}

	int track_index = (num_params == 2) ? to_int(vm_get(thread, 1)) : 0;
	ng_string_t track_name = spine_get_track(&e->sprite->spine, track_index);
	vm_push(thread, ng_string(state->arena, track_name.data, track_name.size));
	return 1;
}

static int32_t cmdActorBlendAnimation(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	ng_string_t anim_in = ng_str(vm_get(thread, 1));
	ng_string_t anim_out = ng_str(vm_get(thread, 2));
	float duration = num_params == 4 ? to_float(vm_get(thread, 3)) : 0.25f;

	if (e->spine && !e->sprite) {
		obj_create_sprite(e);
	}
	if (obj_has_animation(e, anim_in) && obj_has_animation(e, anim_out)) {
		obj_set_blend(e, anim_in, anim_out, duration);
	}
	return 0;
}

static int32_t cmdPreloadSpine(dink_thread_t *thread, uint32_t num_params) {
	// TODO: cmdPreloadSpine
	fprintf(stderr, "TODO: preloadSpine\n");
	return 0;
}

static int32_t cmdActorRoom(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (!e->room) {
		vm_push_null(thread);
	} else {
		vm_push(thread, e->room->table);
	}
	return 1;
}

static int32_t cmdActorFacing(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	vm_push(thread, ng_integer(e->facing_dir));
	return 1;
}

static int32_t cmdActorFastWalk(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (num_params == 1) {
		vm_push(thread, ng_integer(e->fast_walk));
		return 1;
	}
	uint8_t state = to_int(vm_get(thread, 1));
	obj_fast_walk(e, state);
	return 0;
}

static int32_t cmdEntityUseDir(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	vm_push(thread, ng_integer(e->use_dir));
	return 1;
}

static int32_t cmdEntityUseDir2(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	vm_push(thread, ng_integer(e->use_dir2));
	return 1;
}

static int32_t cmdIsActor(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	uint8_t is_actor = e && e->type == ENTITY_TYPE_ACTOR ? 1 : 0;
	vm_push(thread, ng_integer(is_actor));
	return 1;
}

static int32_t cmdEntityUsePos2(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (!e) {
		fprintf(stderr, "Error: entity is NULL\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	if (num_params == 1) {
		ng_point_t pos = obj_use_pos2(e);
		vm_push(thread, ng_point(pos.x, pos.y));
		return 1;
	}

	if (num_params == 2) {
		ng_point_t pos = {0, 0};
		int32_t dir = 0;
		vm_get_point_ex(thread, 1, &pos, &dir, 0);
		obj_set_use_pos2(e, pos, dir);
		e->dirty_use = 1;

		return 0;
	}

	if (num_params == 3) {
		ng_point_t pos = {0, 0};
		vm_get_point_ex(thread, 1, &pos, 0, 0);
		int32_t dir = to_int(vm_get(thread, 2));
		obj_set_use_pos2(e, pos, dir);
	}

	return 0;
}

static int32_t cmdEntityMoveFromTo(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (!e) {
		fprintf(stderr, "Error: entity is NULL\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	int32_t type = to_int(vm_get(thread, 1));
	float time = to_float(vm_get(thread, 2));
	ng_point_t from = vm_get_point(thread, 3);
	ng_point_t to = vm_get_point(thread, 4);

	ng_motor_from_to_point(&e->pos_motor, from, to, time, type);

	return 0;
}

static int32_t cmdActorDistanceTo(dink_thread_t *thread, uint32_t num_params) {
	ng_point_t p1 = vm_get_point(thread, 0);
	ng_point_t p2 = vm_get_point(thread, 1);

	float dx = p1.x - p2.x;
	float dy = p1.y - p2.y;
	float distance_sq = (dx * dx) + (dy * dy);
	float distance = sqrtf(distance_sq);

	vm_push(thread, ng_float(distance));
	return 1;
}

static int32_t cmdEntityCenterPos(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (!e) {
		fprintf(stderr, "Error: entity is NULL\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	float center_x = (e->hotspot.p1.x + e->hotspot.p2.x + e->hotspot.p3.x + e->hotspot.p4.x) * 0.25f;
	float center_y = (e->hotspot.p1.y + e->hotspot.p2.y + e->hotspot.p3.y + e->hotspot.p4.y) * 0.25f;

	ng_point_t world_center = {
		.x = center_x + e->pos.x,
		.y = center_y + e->pos.y};

	vm_push(thread, ng_point(world_center.x, world_center.y));
	return 1;
}

static int32_t cmdActorAnimationTimeScale(dink_thread_t *thread, uint32_t num_params) {
	entity_t *actor = vm_get_entity(thread, 0);
	if (!actor) {
		fprintf(stderr, "Error: actor is NULL\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	float result_time_scale = 1.0f;
	if (num_params != 2) {
		result_time_scale = obj_animation_time_scale(actor);
	} else {
		float new_time_scale = to_float(vm_get(thread, 1));
		obj_animation_set_time_scale(actor, new_time_scale);
		result_time_scale = obj_animation_time_scale(actor);
	}

	vm_push(thread, ng_float(result_time_scale));
	return 1;
}

static int32_t cmdActorAnimationInterlaced(dink_thread_t *thread, uint32_t num_params) {
	entity_t *actor = vm_get_entity(thread, 0);
	if (!actor) {
		fprintf(stderr, "Error: actor is NULL\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	bool isInterlaced = false;
	if (num_params != 2) {
		isInterlaced = obj_animation_interlaced(actor);
	} else {
		uint8_t enabled = to_int(vm_get(thread, 1));
		obj_animation_set_interlaced(actor, enabled);
		isInterlaced = enabled;
	}

	vm_push(thread, ng_float(isInterlaced ? 1.0f : 0.0f));
	return 1;
}

static int32_t cmdActorWalkForward(dink_thread_t *thread, uint32_t num_params) {
	entity_t *actor = vm_get_entity(thread, 0);
	if (!actor) {
		fprintf(stderr, "Error: actor is NULL\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	int32_t dist = to_int(vm_get(thread, 1));
	obj_walk_forward(actor, dist);

	return 0;
}

static int32_t cmdObjectEmitter(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	obj_emitter_command(e, ng_str(vm_get(thread, 1)));
	return 0;
}

static int32_t cmdActorMouthFrames(dink_thread_t *thread, uint32_t num_params) {
	entity_t *actor = vm_get_entity(thread, 0);
	ng_string_t mouth_frame = ng_str(vm_get(thread, 1));

	if (actor && actor->sprite && actor->spine) {
		obj_set_mouth_frames(actor, mouth_frame);
	}

	return 0;
}

static int32_t cmdActorPlayRandomLoop(dink_thread_t *thread, uint32_t num_params) {
	// playRandomLoop(actor, animations)
	entity_t *e = vm_get_entity(thread, 0);

	if (!e) {
		fprintf(stderr, "Error: actor is NULL\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	if (!e->sprite || !e->spine) {
		fprintf(stderr, "Error: Object must be a spine sprite\n");
		vm_dump_callstack(thread);
		return THREAD_ERROR;
	}

	ng_array_t *anims = ng_arr(vm_get(thread, 1));
	ng_value_t loops = ng_null();

	if (anims) {
		loops = ng_array(state->arena);
		for (uint32_t index = 0; index < anims->size; index++) {
			ng_value_t val = ng_arr_v(anims, index);
			if (val.type == NGString) {
				ng_string_t anim = ng_str(val);
				if (anim.size) {
					ng_arr_append(state->arena, ng_arr(loops), val);
				}
			}
		}
	}

	obj_sprite_spine_set_random_loops(&e->sprite->spine, loops);
	return 0;
}

static int32_t cmdIsActorInTrigger(dink_thread_t *thread, uint32_t num_params) {
	(void)num_params;
	entity_t* e = vm_get_entity(thread, 0);
	ng_dictionary_t* table = 0;
	if(e && state->scene.room) {
		table = ng_dict(vm_get(thread, 1));
	}

	if(!e || !state->scene.room || !table) {
		vm_push(thread, ng_integer(0));
		return 1;
	}

	int32_t trigger_id = ng_dict_int(table, NG_STRING("_id"));
	uint8_t in_trigger = obj_is_in_trigger(e, trigger_id, 1);
	vm_push(thread, ng_integer(in_trigger));
	return 1;
}

static int32_t cmdObjectSkew(dink_thread_t* thread, uint32_t num_params) {
    (void)num_params;
    entity_t* e = vm_get_entity(thread, 0);
    if (!e) {
        fprintf(stderr, "Error: actor is NULL\n");
        vm_dump_callstack(thread);
        return THREAD_ERROR;
    }

    ng_point_t skew = to_point(vm_get(thread, 1));
    e->skew = skew;
    return 0;
}
static int32_t cmdCreateObject(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;
	ng_room* current_room = state->scene.room;
	if(!current_room) {
		return 0;
	}

	ng_string_t sheet;
	ng_string_t image;
	if (num_params == 1) {
		sheet = NG_STR_EMPTY();
		image = ng_str(vm_get(thread, 0));
	} else if (num_params == 2) {
		sheet = ng_str(vm_get(thread, 0));
		image = ng_str(vm_get(thread, 1));
	} else {
		sheet = NG_STR_EMPTY();
		image = NG_STR_EMPTY();
	}

	entity_t *e = obj_create(sheet, image);
	ng_value_t table = ng_dictionary(state->arena);
	ng_dict_set(state->arena, ng_dict(table), NG_STRING("_id"), ng_integer(e->id));
	ng_dict_set(state->arena, ng_dict(table), NG_STRING("_key"), ng_string(state->arena, e->key.data, e->key.size));
	ng_dict_set(state->arena, ng_dict(table), NG_STRING("_room_id"), ng_integer(e->room_id));
	ng_dict_set(state->arena, ng_dict(table), NG_STRING("_type"), ng_integer(e->type));
	e->table = table;
	ng_dict_set(state->arena, ng_dict(state->scene.room->table), e->key, e->table);
	NG_ASSERT(current_room->entities.count < MAX_OBJECTS_BY_ROOM);
	current_room->entities.data[current_room->entities.count++] = e;
	vm_push(thread, e->table);
	return 1;
}

static int32_t cmdEntityStartEmitter(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;
	entity_t* e = vm_get_entity(thread, 0);
	int32_t slot = to_int(vm_get(thread, 1));
	obj_start_emitter_slot(e, slot);
	return 0;
}

static int32_t cmdEntityDetachEmitter(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;
	entity_t* e = vm_get_entity(thread, 0);
	ng_value_t slot = vm_get(thread, 1);
	if(slot.type == NGInteger || slot.type == NGFloat) {
		int32_t slot_int = to_int(slot);
		obj_detach_emitter(e, slot_int);
	} else if(slot.type == NGString) {
		ng_string_t slot_str = ng_str(slot);
		int32_t slot_int = obj_emitter_by_name(e, slot_str);
		obj_detach_emitter(e, slot_int);
	} else {
		fprintf(stderr, "Error: invalid slot type for detaching emitter\n");
		vm_dump_callstack(thread);
	}
	return 0;
}

static int32_t cmdEntityKillEmitter(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;
	entity_t* e = vm_get_entity(thread, 0);
	vm_get(thread, 1);
	ng_string_t name = ng_str(vm_get(thread, 1));
	obj_kill_emitter(e, name);
	return 0;
}

static int32_t cmdObjectAttachToLayer(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;

	if(state->scene.room) {
		entity_t* e = vm_get_entity(thread, 0);
		ng_value_t layer_v = vm_get(thread, 1);
		int32_t layer;
		if(!layer_v.type) {
			layer = -999;
		} else {
			layer = to_int(layer_v);
		}
		room_attach_to_layer(state->scene.room, e, layer);
	}
	
	return 0;
}

static int32_t cmdActorScaledWalkSpeed(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;
	entity_t* e = vm_get_entity(thread, 0);
	ng_point_t scaled_speed = obj_scaled_walk_speed(e);
	vm_push(thread, ng_point(scaled_speed.x, scaled_speed.y));
	return 1;
}

static int32_t cmdActorSpineAttachment(dink_thread_t *th, uint32_t num_params) {
	(void)num_params;
    entity_t *e = vm_get_entity(th, 0);

    if (e) {
        ng_string_t name = ng_str(vm_get(th, 1));

        if (!e->sprite)
            obj_create_sprite(e);

        if (e->sprite && e->spine) {
            spine_set_attachment(e, NG_STRING("TOOL_1_EXTRA"), name);
            return 0;
        }

        fprintf(stderr, "Failed to set spine attachment for entity\n");
    } else {
		fprintf(stderr, "Entity not found for actorSpineAttachment\n");
	}

    return THREAD_ERROR;
}

static int32_t cmdPreloadActor(dink_thread_t* thread, uint32_t num_params) {
	(void)num_params;
	fprintf(stderr, "TODO: Preload actor\n");
	vm_dump_callstack(thread);
	return 0;
}

static void entitylib_init(void) {
	vm_add_native_func("objectAlpha", 2, 2, cmdObjectAlpha);
	vm_add_native_func("objectAlphaTo", 4, 4, cmdObjectAlpha);
	vm_add_native_func("objectAlphaFromTo", 5, 5, cmdObjectAlphaFromTo);
	vm_add_native_func("objectState", 1, 3, cmdObjectState);
	vm_add_native_func("objectTouchable", 1, 2, cmdObjectTouchable);
	vm_add_native_func("objectHidden", 1, 2, cmdObjectHidden);
	vm_add_native_func("objectUseLighting", 2, 2, cmdEntityUseLighting);
	vm_add_native_func("objectAt", 2, 3, cmdEntityAt);
	vm_add_native_func("objectOffset", 2, 2, cmdObjectOffset);
	vm_add_native_func("objectOffsetTo", 4, 4, cmdObjectOffset);
	vm_add_native_func("objectOffsetFromTo", 5, 5, cmdObjectOffset);
	vm_add_native_func("objectScale", 1, 3, cmdEntityScale);
	vm_add_native_func("objectScaleFromTo", 5, 5, cmdEntityScale);
	vm_add_native_func("objectRenderOffset", 2, 2, cmdObjectRenderOffset);
	vm_add_native_func("objectProp", 3, 3, cmdObjectProp);
	vm_add_native_func("objectPosition", 1, 2, cmdObjectPosition);
	vm_add_native_func("objectZSort", 1, 3, cmdEntityZSort);
	vm_add_native_func("objectColor", 1, 2, cmdEntityColor);
	vm_add_native_func("objectTargetPos", 1, 1, cmdObjectTargetPos);
	vm_add_native_func("deleteObject", 1, 1, cmdDeleteObject);
	vm_add_native_func("objectRotateFromTo", 5, 5, cmdObjectRotate);
	vm_add_native_func("objectRotate", 1, 2, cmdObjectRotate);
	vm_add_native_func("objectRotateTo", 4, 4, cmdObjectRotate);
	vm_add_native_func("objectAttachEmitter", 3, 3, cmdEntityAttachEmitter);
	vm_add_native_func("objectUseDir", 1, 1, cmdEntityUseDir);
	vm_add_native_func("objectUseDir2", 1, 1, cmdEntityUseDir2);
	vm_add_native_func("objectMoveFromTo", 5, 5, cmdEntityMoveFromTo);
	vm_add_native_func("objectCenterPos", 1, 1, cmdEntityCenterPos);

	vm_add_native_func("actorRotate", 2, 2, cmdObjectRotate);
	vm_add_native_func("actorRotateTo", 4, 4, cmdObjectRotate);
	vm_add_native_func("actorTurnTo", 2, 2, cmdActorTurnTo);
	vm_add_native_func("actorTouchable", 1, 2, cmdObjectTouchable);
	vm_add_native_func("actorHidden", 1, 2, cmdObjectHidden);
	vm_add_native_func("actorProp", 3, 3, cmdObjectProp);
	vm_add_native_func("actorWalkSpeed", 1, 2, cmdActorWalkSpeed);
	vm_add_native_func("actorMasterScale", 2, 2, cmdActorMasterScale);
	vm_add_native_func("actorRemapAnimation", 2, 3, cmdActorRemapAnimation);
	vm_add_native_func("actorUsePos", 1, 3, cmdEntityUsePos);
	vm_add_native_func("actorUsePos2", 1, 3, cmdEntityUsePos2);
	vm_add_native_func("objectUsePos", 1, 3, cmdEntityUsePos);
	vm_add_native_func("objectUsePos2", 1, 3, cmdEntityUsePos2);
	vm_add_native_func("actorAt", 2, 3, cmdEntityAt);
	vm_add_native_func("actorSpineCostume", 2, 3, cmdActorSpineCostume);
	vm_add_native_func("actorCameraOffset", 1, 2, cmdActorCameraOffset);
	vm_add_native_func("actorOffset", 2, 2, cmdObjectOffset);
	vm_add_native_func("actorOffsetTo", 4, 4, cmdObjectOffset);
	vm_add_native_func("actorRenderOffset", 2, 2, cmdObjectRenderOffset);
	vm_add_native_func("actorScale", 1, 3, cmdEntityScale);
	vm_add_native_func("actorScaleFromTo", 5, 5, cmdEntityScale);
	vm_add_native_func("actorLockFacing", 2, 2, cmdActorLockFacing);
	vm_add_native_func("actorSpineSkin", 2, 2, cmdActorSpineSkin);
	vm_add_native_func("actorPos", 1, 1, cmdEntityPos);
	vm_add_native_func("actorPosition", 1, 1, cmdObjectPosition);
	vm_add_native_func("actorZSort", 1, 3, cmdEntityZSort);
	vm_add_native_func("actorStopTalking", 0, 1, cmdActorStopTalking);
	vm_add_native_func("actorWalkTo", 2, 3, cmdActorWalkTo);
	vm_add_native_func("isActorWalking", 1, 1, cmdIsActorWalking);
	vm_add_native_func("isActorInRoom", 0, 2, cmdIsActorInRoom);
	vm_add_native_func("sayLine", 0, 0x63, cmdSayLine);
	vm_add_native_func("playAnimation", 1, 5, cmdPlayAnimation);
	vm_add_native_func("actorStopWalking", 1, 1, cmdActorStopWalking);
	vm_add_native_func("actorStand", 1, 1, cmdActorStopWalking);
	vm_add_native_func("actorFace", 2, 2, cmdActorFace);
	vm_add_native_func("actorSetScreenSpace", 2, 2, cmdActorSetScreenSpace);
	vm_add_native_func("isActorTalking", 0, 1, cmdIsActorTalking);
	vm_add_native_func("actorColor", 1, 2, cmdEntityColor);
	vm_add_native_func("isActorInTrigger", 2, 2, cmdIsActorInTrigger);

	vm_add_native_func("isActor", 1, 1, cmdIsActor);
	vm_add_native_func("createActor", 2, 3, cmdCreateActor);
	vm_add_native_func("createSpineActor", 2, 3, cmdCreateSpineActor);
	vm_add_native_func("objectHotspot", 1, 3, cmdEntityHotspot);
	vm_add_native_func("actorHotspot", 3, 3, cmdEntityHotspot);
	vm_add_native_func("actorUseWalkboxSet", 2, 2, cmdActorUseWalkboxSet);
	vm_add_native_func("actorUseLighting", 2, 2, cmdEntityUseLighting);
	vm_add_native_func("setSelectedActor", 1, 1, cmdSetSelectedActor);

	vm_add_native_func("createTextObject", 2, 3, cmdCreateTextObject);
	vm_add_native_func("actorAttachImage", 4, 4, cmdActorAttachImage);
	vm_add_native_func("actorHasAnimation", 2, 2, cmdActorHasAnimation);
	vm_add_native_func("actorAnimationPlaying", 2, 2, cmdActorAnimationPlaying);
	vm_add_native_func("actorBlendAnimation", 3, 4, cmdActorBlendAnimation);
	vm_add_native_func("actorDetachImage", 2, 2, cmdActorDetachImage);
	vm_add_native_func("actorRoom", 1, 1, cmdActorRoom);
	vm_add_native_func("actorFastWalk", 1, 2, cmdActorFastWalk);
	vm_add_native_func("actorFacing", 1, 1, cmdActorFacing);
	vm_add_native_func("actorDistanceTo", 2, 2, cmdActorDistanceTo);
	vm_add_native_func("actorWalkForward", 2, 2, cmdActorWalkForward);
	vm_add_native_func("actorMouthFrames", 2, 2, cmdActorMouthFrames);
	vm_add_native_func("actorSkew", 2, 2, cmdObjectSkew);

	vm_add_native_func("preloadSpine", 1, 0x63, cmdPreloadSpine);
	vm_add_native_func("actorAnimationTimeScale", 1, 2, cmdActorAnimationTimeScale);
	vm_add_native_func("actorAnimationInterlaced", 1, 2, cmdActorAnimationInterlaced);
	vm_add_native_func("objectEmitter", 2, 3, cmdObjectEmitter);
	vm_add_native_func("playRandomLoop", 2, 2, cmdActorPlayRandomLoop);

	vm_add_native_func("createObject", 2, 3, cmdCreateObject);
	vm_add_native_func("objectStartEmitter", 2, 2, cmdEntityStartEmitter);
	vm_add_native_func("objectDetachEmitter", 2, 2, cmdEntityDetachEmitter);
	vm_add_native_func("objectKillEmitter", 2, 2, cmdEntityKillEmitter);
	vm_add_native_func("objectAttachToLayer", 2, 2, cmdObjectAttachToLayer);
	vm_add_native_func("actorScaledWalkSpeed", 1, 1, cmdActorScaledWalkSpeed);
	vm_add_native_func("actorSpineAttachment", 2, 2, cmdActorSpineAttachment);
	vm_add_native_func("preloadActor", 1, 0x63, cmdPreloadActor);
}

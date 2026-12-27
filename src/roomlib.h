static int32_t cmd_define_room(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t table = vm_get(thread, 0);
	ng_string_t sheet = ng_dict_str(ng_dict(table), NG_STRING("_sheet"));
	ng_room_t *room = room_add_with_name(state->arena, sheet);
	room->table = table;

	ng_dict_set(state->arena, ng_dict(table), NG_STRING("_id"), ng_integer(room->id));
	ng_dict_set(state->arena, ng_dict(table), NG_STRING("_key"), ng_string(state->arena, room->key.data, room->key.size));

	vm_call_table_func_a(table, NG_STRING("preInit"), 0, 0);
	room_create_objects(state->arena, room);

	return 0;
}

static int32_t cmd_enter_room(dink_thread_t *thread, uint32_t num_params) {
	ng_room_t *room = vm_get_room(thread, 0);
	int32_t room_id = 0;
	int32_t entity_id = 0;

	if (!room) {
		entity_t *door_entity = vm_get_entity(thread, 0);
		if (!door_entity) {
			NG_ASSERT(0 && "enterRoom() unknown door");
		}

		ng_room_t *door_room = door_entity->room;
		if (!door_room) {
			NG_ASSERT(0 && "enterRoom() unknown room");
		}

		entity_id = door_entity->id;
		room_id = door_room->id;
	} else {
		room_id = room->id;

		if (num_params == 2) {
			if (vm_get_type(thread, 1) == NGInteger) {
				entity_id = to_int(vm_get(thread, 1));
			} else {
				entity_t *entity = vm_get_entity(thread, 1);
				entity_id = entity ? entity->id : 0;
			}
		}
	}

	scene_enter_room(room_id, entity_id);
	return 0;
}

static int32_t cmd_camera_follow(dink_thread_t *thread, uint32_t num_params) {
	entity_t *e = vm_get_entity(thread, 0);
	if (!e) {
		return 0;
	}
	int32_t initial_camera_version = state->scene.set_camera;

	if (!state->scene.room || e->room_id != state->scene.room->id) {
		scene_enter_room(e->room_id, 0);
	}

	bool instant = false;
	if (num_params == 2) {
		instant = to_int(vm_get(thread, 1));
	}

	if (state->scene.set_camera == initial_camera_version) {
		scene_camera_follow_actor(e, instant);
		state->scene.set_camera++;
	}

	return 0;
}

static int32_t cmd_find_room(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t v = vm_get(thread, 0);
	ng_room_t *room = 0;
	if (v.type == NGString) {
		room = room_by_key(ng_str(v));
	} else if (v.type == NGInteger) {
		room = room_by_id(ng_int(v));
	} else if (v.type == NGDictionary) {
		room = room_by_table(v);
	}

	if (room) {
		vm_push(thread, room->table);
	} else {
		vm_push_null(thread);
	}
	return 1;
}

static int32_t cmd_find_all_objects(dink_thread_t *thread, uint32_t num_params) {
	ng_room_t *room = vm_get_room(thread, 0);
	if (!room) {
		room = state->scene.room;
	}
	ng_value_t v_arr = ng_array(state->arena);
	if (room) {
		ng_log("Finding all objects in room: %.*s\n", (int)room->key.size, room->key.data);
		ng_array_t *arr = ng_arr(v_arr);
		for (uint32_t i = 0; i < room->entities.count; i++) {
			entity_t *obj = room->entities.data[i];
			if (obj->type == ENTITY_TYPE_ACTOR)
				continue;
			ng_arr_append(state->arena, arr, obj->table);
		}
	}
	vm_push(thread, v_arr);
	return 1;
}

static int32_t cmd_find_all_actors(dink_thread_t *thread, uint32_t num_params) {
	ng_room_t *room = vm_get_room(thread, 0);
	if (!room) {
		room = state->scene.room;
	}
	ng_value_t v_arr = ng_array(state->arena);
	if (room) {
		ng_log("Finding all actors in room: %.*s\n", (int)room->key.size, room->key.data);
		ng_array_t *arr = ng_arr(v_arr);
		for (uint32_t i = 0; i < room->entities.count; i++) {
			entity_t *obj = room->entities.data[i];
			if (obj->type != ENTITY_TYPE_ACTOR)
				continue;
			ng_arr_append(state->arena, arr, obj->table);
		}
		vm_push(thread, v_arr);
	} else {
		vm_push_null(thread);
	}
	return 1;
}

static int32_t cmd_preload_sheet(dink_thread_t *thread, uint32_t num_params) {
	// TODO: cmd_preload_sheet
	fprintf(stderr, "TODO: preloadSheet\n");
	return 0;
}

static int32_t cmd_find_objects_around(dink_thread_t *thread, uint32_t num_params) {
	if (state->scene.room) {
		ng_point_t target_pos = vm_get_point(thread, 0);
		float search_radius = to_float(vm_get(thread, 1));

		ng_point_t camera_pos = state->scene.camera_position;
		ng_point_t roomPos = target_pos;

		ng_value_t found_list = room_find_objects_around(state->scene.room, roomPos, camera_pos, search_radius);
		vm_push(thread, found_list);
		return 1;
	}

	vm_push_null(thread);
	return 1;
}

static int32_t cmd_room_to_screen(dink_thread_t *thread, uint32_t num_params) {
	ng_room_t *room = state->scene.room;
	if (room) {
		ng_point_t room_pos = ng_pt(vm_get(thread, 0));
		ng_point_t screen_pos = room_to_screen(room_pos, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE | CAM_OPT_CLAMP);
		vm_push(thread, ng_point(screen_pos.x, screen_pos.y));
		return 1;
	}
	return 0;
}

static int32_t cmd_screen_to_room(dink_thread_t *thread, uint32_t num_params) {
	ng_room_t *room = state->scene.room;
	if (room) {
		ng_point_t screen_pos = ng_pt(vm_get(thread, 0));
		ng_point_t room_pos = screen_to_room(screen_pos, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE | CAM_OPT_CLAMP);
		vm_push(thread, ng_point(room_pos.x, room_pos.y));
		return 1;
	}
	return 0;
}

static int32_t cmd_preload_room(dink_thread_t *thread, uint32_t num_params) {
	// TODO: cmd_preload_room
	fprintf(stderr, "TODO: preloadRoom\n");
	return 0;
}

static void camera_zoom_from_to(float from, float to, float duration, ng_motor_easing_t easing) {
	if (from == -1234567.0f) {
		from = state->scene.camera_zoom_motor.float_value;
	}
	state->scene.camera_zoom_motor.float_value = from;
	ng_motor_from_to_float(&state->scene.camera_zoom_motor, from, to, duration, easing);
}

static int32_t cmd_camera_zoom(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 1) {
		float zoom = to_float(vm_get(thread, 0));
		state->scene.camera_zoom_motor.float_value = zoom;
	} else if (num_params == 3) {
		float time = to_float(vm_get(thread, 0));
		float start = to_float(vm_get(thread, 1));
		if (start == -1234567.0f) {
			start = state->scene.camera_zoom_motor.float_value;
		}
		float end = to_float(vm_get(thread, 2));
		camera_zoom_from_to(start, end, time, NG_MOTOR_EASING_LINEAR);
	} else if (num_params == 4) {
		int easing = ng_int(vm_get(thread, 0));
		float time = to_float(vm_get(thread, 1));
		float start = to_float(vm_get(thread, 2));
		if (start == -1234567.0f) {
			start = state->scene.camera_zoom_motor.float_value;
		}
		float end = to_float(vm_get(thread, 3));
		camera_zoom_from_to(start, end, time, easing);
	} else {
		fprintf(stderr, "ERR: Invalid cameraZoom parameters: %d\n", num_params);
	}
	return 0;
}

static int32_t cmd_walkbox_hidden(dink_thread_t *thread, uint32_t num_params) {
	if(!state->scene.room) {
		vm_push(thread, ng_integer(0));
		return 1;
	}
	ng_string_t name = ng_str(vm_get(thread, 0));
	int hidden = to_int(vm_get(thread, 1));
	int32_t result = room_walkboxes_hidden(state->scene.room, name, hidden);
	vm_push(thread, ng_integer(result));
	return 1;
}

static int32_t cmd_clamp_in_walkbox(dink_thread_t *thread, uint32_t num_params) {
	if (num_params != 1 && num_params != 2) {
		NG_ASSERT(0 && "Invalid number of parameters for clampInWalkbox");
	}

	ng_room_t *room = state->scene.room;
	if (!room) {
		vm_push(thread, ng_point(0, 0));
		return 1;
	}

	if (num_params == 1) {
		ng_point_t pos = {0, 0};
		vm_get_point_ex(thread, 0, &pos, 0, 0);
		ng_point_t clamped = room_find_walk_point(room, 0, pos);
		vm_push(thread, ng_point(clamped.x, clamped.y));
		return 1;
	}

	ng_point_t start = {0, 0};
	ng_point_t end = {0, 0};
	vm_get_point_ex(thread, 0, &start, 0, 0);
	vm_get_point_ex(thread, 1, &end, 0, 0);

	ng_polygon_t path = {0};
	room_find_walk_path(&path, room, 0, start, end, 0);
	ng_point_t p = path.count ? path.points[path.count - 1] : WB_INVALID_POINT;
	vm_push(thread, ng_point(p.x, p.y));
	return 1;
}

static int32_t cmd_camera_at(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 0) {
		vm_push(thread, ng_point(state->scene.camera_position.x, state->scene.camera_position.y));
		return 1;
	}

	if (num_params == 1) {
		ng_point_t pos;
		if (vm_get_type(thread, 0) == NGPoint) {
			pos = ng_pt(vm_get(thread, 0));
		} else if (vm_get_type(thread, 0) == NGDictionary) {
			entity_t *e = vm_get_entity(thread, 0);
			if (!e) {
				return 0;
			}
			if (e->type == ENTITY_TYPE_ACTOR) {
				entity_room_position(e, &pos);
				pos.x += e->camera_offset.x;
				pos.y += e->camera_offset.y;
			} else {
				ng_quad_t hotspot;
				entity_hotspot(e, &hotspot);
				pos.x = (hotspot.p1.x + hotspot.p2.x + hotspot.p3.x + hotspot.p4.x) * 0.25f;
				pos.y = (hotspot.p1.y + hotspot.p2.y + hotspot.p3.y + hotspot.p4.y) * 0.25f;
			}
		} else {
			fprintf(stderr, "ERR: Invalid cameraAt parameter type: %d\n", vm_get_type(thread, 0));
			vm_dump_callstack(thread);
			return 0;
		}
		camera_at(pos);
		state->scene.set_camera++;
	} else {
		NG_ASSERT(0 && "Invalid number of parameters for cmd_camera_at");
	}
	return 0;
}

static int32_t cmd_room_prop(dink_thread_t *thread, uint32_t num_params) {
	ng_string_t prop_name = ng_str(vm_get(thread, 0));
	if (num_params == 1) {
		if (str_cequals(prop_name, "render")) {
			uint8_t hide_render = state->scene.room ? state->scene.room->hide_render : 0;
			vm_push(thread, ng_integer(hide_render));
			return 1;
		}
		fprintf(stderr, "ERR: Unknown room property: %.*s\n", (int)prop_name.size, prop_name.data);
	} else {
		if (str_cequals(prop_name, "render")) {
			if (state->scene.room) {
				uint8_t val = to_int(vm_get(thread, 1));
				state->scene.room->hide_render = (val == 0);
			}
			return 0;
		}
		fprintf(stderr, "ERR: Unknown room property: %.*s\n", (int)prop_name.size, prop_name.data);
	}
	return 0;
}

static int32_t cmd_camera_shake(dink_thread_t *thread, uint32_t num_params) {
	float factor = to_float(vm_get(thread, 0));
	float decay = 4.0f;
	if (num_params == 2) {
		decay = to_float(vm_get(thread, 1));
	}
	camera_shake(factor, decay);
	return 0;
}

static int32_t cmd_add_trigger(dink_thread_t *thread, uint32_t num_params) {
	if (!state->scene.room) {
		return 0;
	}

	entity_t *entity = vm_get_entity(thread, 0);
	ng_value_t callback_code = ng_null();

	if (num_params == 2) {
		callback_code = vm_get(thread, 1);
	}

	int32_t trigger_id = room_add_trigger(state->scene.room, entity, callback_code);
	vm_push(thread, ng_integer(trigger_id));
	return 1;
}

static int32_t cmd_remove_trigger(dink_thread_t *thread, uint32_t num_params) {
	if (state->scene.room) {
		int32_t trigger_id = to_int(vm_get(thread, 0));
		room_remove_trigger(state->scene.room, trigger_id);
	}
	return 0;
}

static int32_t cmd_enable_trigger(dink_thread_t *th, uint32_t num_params) {
	if (state->scene.room != NULL) {
		int32_t entity_id = 0;

		if (vm_get_type(th, 0) != NGDictionary) {
			entity_id = to_int(vm_get(th, 0));
		} else {
			entity_t *entity = vm_get_entity(th, 0);
			entity_id = entity->id;
		}

		int32_t trigger_state = to_int(vm_get(th, 1));
		room_enable_trigger(state->scene.room, entity_id, trigger_state);
	}

	return 0;
}

static int32_t cmd_is_camera_moving(dink_thread_t *th, uint32_t num_params) {
	int32_t moving = scene_is_camera_moving();
	vm_push(th, ng_integer(moving));
	return 1;
}

static int32_t cmd_room_wind_angle(dink_thread_t *th, uint32_t num_params) {
	ng_room_t *room = state->scene.room;
	if (num_params == 0) {
		vm_push(th, ng_float(room->wind_angle));
		return 1;
	}

	if (num_params == 1) {
		room->wind_angle = to_float(vm_get(th, 0));
		return 0;
	}

	NG_ASSERT(0 && "Invalid number of parameters for cmd_room_wind_angle");
	return 0;
}

static int32_t cmd_room_wind_speed(dink_thread_t *th, uint32_t num_params) {
	ng_room_t *room = state->scene.room;
	if (num_params == 0) {
		vm_push(th, ng_float(room->wind_speed));
		return 1;
	}

	if (num_params == 1) {
		room->wind_speed = to_float(vm_get(th, 0));
		return 0;
	}

	NG_ASSERT(0 && "Invalid number of parameters for cmd_room_wind_speed");
	return 0;
}

static int32_t cmd_find_actor_object_at(dink_thread_t *th, uint32_t num_params) {
	if (!state->scene.room) {
		vm_push_null(th);
		return 1;
	}

	ng_point_t p = vm_get_point(th, 0);
	entity_t *e = room_find_actor_at(state->scene.room, p, state->scene.actor, 0, 0.0f);
	if (!e) {
		e = find_object_at(p);
		if (!e) {
			vm_push_null(th);
			return 1;
		}
	}

	vm_push(th, e->table);
	return 1;
}

static int32_t cmd_camera_move_to(dink_thread_t *th, uint32_t num_params) {
	int32_t type = 1;
	ng_point_t pt = (ng_point_t){0, 0};
	float time;
	entity_t *e;

	if (num_params == 3) {
		type = to_int(vm_get(th, 0));
		time = to_float(vm_get(th, 1));
		e = vm_get_entity(th, 2);
	} else {
		NG_ASSERT(0 && "Invalid number of parameters for cmd_camera_move_to");
	}

	if (!e) {
		vm_get_point_ex(th, 2, &pt, 0, 0);
	} else if (e->type != ENTITY_TYPE_ACTOR) {
		pt.x = (e->hotspot.p1.x + e->hotspot.p2.x + e->hotspot.p3.x + e->hotspot.p4.x) * 0.25f + e->pos.x;
		pt.y = (e->hotspot.p1.y + e->hotspot.p2.y + e->hotspot.p3.y + e->hotspot.p4.y) * 0.25f + e->pos.y;
	} else {
		ng_point_t rp;
		entity_room_position(e, &rp);
		ng_point_t co = entity_camera_offset(e);
		pt.x = rp.x + co.x;
		pt.y = rp.y + co.y;
	}

	scene_camera_move_to(type, time, pt);
	state->scene.set_camera++;
	return 0;
}

static int32_t cmd_room_light_enable(dink_thread_t *th, uint32_t num_params) {
	(void)num_params;
	ng_room_t *room = state->scene.room;
	int id = to_int(vm_get(th, 0));
	if(room && id >= 0 && id < MAX_LIGHTS) {
		uint8_t enable = to_int(vm_get(th, 1));
		room->lights[id].enabled = enable;
	}
	return 0;
}

static int32_t cmd_camera_magnet_enabled(dink_thread_t *th, uint32_t num_params) {
	int32_t magnet_id = to_int(vm_get(th, 0));
	int32_t magnet_state = to_int(vm_get(th, 1));
	if (state->scene.room)
		room_magnet_enabled(state->scene.room, magnet_id, magnet_state);

	return 0;
}

static int32_t cmd_camera_rotate_from_to(dink_thread_t *th, uint32_t num_params) {
	// cameraRotate(angle) | cameraRotateFromTo([type,]time,start,end)
	if (!num_params) {
		vm_push(th, ng_float(state->scene.camera_rotate_angle_value));
		return 1;
	}

	if (num_params == 1) {
		float to = to_float(vm_get(th, 0));
		scene_camera_rotate_from_to(0, 0.0f, 0.0f, to);
		return 0;
	}

	int32_t type = (num_params != 4) ? 1 : to_int(vm_get(th, 0));
	float time = to_float(vm_get(th, (num_params != 4) ? 0 : 1));
	float start = to_float(vm_get(th, (num_params != 4) ? 1 : 2));
	float to_1 = to_float(vm_get(th, (num_params != 4) ? 2 : 3));

	scene_camera_rotate_from_to(type, time, start, to_1);
	return 0;
}

static int32_t cmd_camera_offset_from_to(dink_thread_t *th, uint32_t num_params) {
	// cameraOffset(point) | cameraOffsetFromTo([type,]time,point,point)
	if (num_params == 1) {
		ng_point_t from = {0.0f, 0.0f};
		ng_point_t to = vm_get_point(th, 0);
		scene_camera_offset_from_to(0, 0.0f, from, to);
		return 0;
	}

	int32_t type = (num_params != 4) ? 1 : to_int(vm_get(th, 0));
	float time = to_float(vm_get(th, (num_params != 4) ? 0 : 1));
	ng_point_t from = vm_get_point(th, (num_params != 4) ? 1 : 2);
	ng_point_t to = vm_get_point(th, (num_params != 4) ? 2 : 3);

	scene_camera_offset_from_to(type, time, from, to);
	return 0;
}

static int32_t cmd_ambient_light(dink_thread_t *th, uint32_t num_params) {
	ng_room_t *room = num_params == 2 ? vm_get_room(th, 0) : state->scene.room;
	if(room) {
		color_t color = color_from_value(vm_get(th, (num_params == 2) ? 1 : 0));
		room->ambient_light = color;
	}
	return 0;
}

static int32_t cmd_room_size(dink_thread_t *th, uint32_t num_params) {
	ng_room_t *room = num_params == 1 ? vm_get_room(th, 0) : state->scene.room;
	if (!room) {
		vm_push(th, ng_point(0, 0));
		return 1;
	}
	vm_push(th, ng_point(room->room_source_size.x, room->room_source_size.y));
	return 1;
}

static int32_t cmd_camera_bounds(dink_thread_t *th, uint32_t num_params) {
	ng_room_t* room = vm_get_room(th, 0);
	if (!room) {
		return 0;
	}
	ng_value_t rect = vm_get(th, 1);
	if(rect.type == NGNull) {
		room->camera_bounds = room->camera_bounds_original;
	} else {
		float x = (float)ng_dict_int(ng_dict(rect), NG_STRING("x"));
		float y = (float)ng_dict_int(ng_dict(rect), NG_STRING("y"));
		float w = (float)ng_dict_int(ng_dict(rect), NG_STRING("w"));
		float h = (float)ng_dict_int(ng_dict(rect), NG_STRING("h"));
		room->camera_bounds = (ng_rect_t){x, y, x + w, y + h};
	}
	
	return 0;
}

static int32_t cmd_room_layer(dink_thread_t *th, uint32_t num_params) {
	(void)num_params;
	ng_room_t *room = vm_get_room(th, 0);
	if (!room) {
		return 0;
	}
	int32_t layer_id = to_int(vm_get(th, 1));
	uint8_t hidden = !to_int(vm_get(th, 2));
	room_layer_hidden(room, layer_id, hidden);
	return 0;
}

static int32_t cmd_camera_ship_motion(dink_thread_t *th, uint32_t num_params) {
	float time = to_float(vm_get(th, 0));
    ng_point_t origin = vm_get_point(th, 1);
    ng_point_t distance = vm_get_point(th, 2);
    float roll = to_float(vm_get(th, 3));
    scene_camera_ship_motion(time, origin, distance, roll);
	return 0;
}

static int32_t cmd_camera_stop_ship_motion(dink_thread_t *th, uint32_t num_params) {
	state->scene.camera_rotate_angle_value = 0.0f;
	state->scene.camera_offset_value = (ng_point_t){0.0f, 0.0f};
	state->scene.ship_motion = 0;
	state->scene.camera_rotate_motor.enabled = 0;
	state->scene.camera_offset_motor.enabled = 0;	
	return 0;
}

static void roomlib_init(void) {
	vm_add_native_func("defineRoom", 1, 1, cmd_define_room);
	vm_add_native_func("enterRoom", 1, 2, cmd_enter_room);
	vm_add_native_func("cameraFollow", 1, 2, cmd_camera_follow);
	vm_add_native_func("findRoom", 1, 1, cmd_find_room);
	vm_add_native_func("findAllObjects", 0, 1, cmd_find_all_objects);
	vm_add_native_func("findAllActors", 0, 1, cmd_find_all_actors);
	vm_add_native_func("preloadSheet", 1, 1, cmd_preload_sheet);
	vm_add_native_func("roomToScreen", 1, 1, cmd_room_to_screen);
	vm_add_native_func("screenToRoom", 1, 1, cmd_screen_to_room);
	vm_add_native_func("findObjectsAround", 2, 2, cmd_find_objects_around);
	vm_add_native_func("preloadRoom", 1, 1, cmd_preload_room);
	vm_add_native_func("cameraZoom", 1, 1, cmd_camera_zoom);
	vm_add_native_func("cameraZoomFromTo", 3, 4, cmd_camera_zoom);
	vm_add_native_func("cameraShake", 1, 2, cmd_camera_shake);
	vm_add_native_func("walkboxHidden", 2, 2, cmd_walkbox_hidden);
	vm_add_native_func("clampInWalkbox", 1, 2, cmd_clamp_in_walkbox);
	vm_add_native_func("cameraAt", 0, 1, cmd_camera_at);
	vm_add_native_func("roomprop", 1, 2, cmd_room_prop);
	vm_add_native_func("addTrigger", 1, 2, cmd_add_trigger);
	vm_add_native_func("removeTrigger", 1, 1, cmd_remove_trigger);
	vm_add_native_func("enableTrigger", 2, 2, cmd_enable_trigger);
	vm_add_native_func("isCameraMoving", 0, 0, cmd_is_camera_moving);
	vm_add_native_func("roomWindAngle", 0, 1, cmd_room_wind_angle);
	vm_add_native_func("roomWindSpeed", 0, 1, cmd_room_wind_speed);
	vm_add_native_func("findActorObjectAt", 1, 1, cmd_find_actor_object_at);
	vm_add_native_func("cameraMoveTo", 2, 3, cmd_camera_move_to);
	vm_add_native_func("roomLightEnable", 2, 2, cmd_room_light_enable);
	vm_add_native_func("cameraMagnetEnabled", 2, 2, cmd_camera_magnet_enabled);
	vm_add_native_func("cameraRotate", 0, 1, cmd_camera_rotate_from_to);
	vm_add_native_func("cameraRotateFromTo", 3, 4, cmd_camera_rotate_from_to);
	vm_add_native_func("cameraOffset", 1, 1, cmd_camera_offset_from_to);
	vm_add_native_func("cameraOffsetFromTo", 3, 4, cmd_camera_offset_from_to);
	vm_add_native_func("ambientLight", 1, 2, cmd_ambient_light);
	vm_add_native_func("roomSize", 0, 1, cmd_room_size);
	vm_add_native_func("cameraBounds", 2, 2, cmd_camera_bounds);
	vm_add_native_func("roomLayer", 3, 3, cmd_room_layer);
	vm_add_native_func("cameraShipMotion", 4, 4, cmd_camera_ship_motion);
	vm_add_native_func("cameraStopShipMotion", 0, 0, cmd_camera_stop_ship_motion);
}

static uint8_t os_file_exists(ng_string_t path) {
	char c_path[256];
	snprintf(c_path, sizeof(c_path), "%.*s", (int)path.size, path.data);
#ifdef WIN32
	return PathFileExists(c_path);
#else
	return access(c_path, F_OK) == 0;
#endif
}

static ng_pack_data os_load_data_from_file(ng_string_t path) {
	char c_path[256];
	snprintf(c_path, sizeof(c_path), "%.*s", (int)path.size, path.data);
	FILE *file = fopen(c_path, "rb");
	if (!file) {
		fprintf(stderr, "Failed to open file: %.*s\n", (int)path.size, path.data);
		return (ng_pack_data){0};
	}
	fseek(file, 0, SEEK_END);
	size_t size = ftell(file);
	fseek(file, 0, SEEK_SET);
	uint8_t *data = malloc(size);
	fread(data, 1, size, file);
	fclose(file);
	return (ng_pack_data){.data = data, .size = size};
}

static ng_string_t savegame_filename_for_slot(ng_string_t save_name, int32_t slot, ng_string_t *png_filename) {
	bool isAbsolute = save_name.size > 0 && (save_name.data[0] == '/' || (save_name.size >= 2 && save_name.data[1] == ':'));

	ng_string_t result = (ng_string_t){0};

	if (!isAbsolute) {
		ng_string_t libPath = NG_STRING("./"); // TODO:
		result = str_format(state->arena, "%.*s/%.*s%d.save", libPath.size, libPath.data, save_name.size, save_name.data, slot);

		if (png_filename) {
			*png_filename = str_format(state->arena, "%.*s/%.*s%d.png", libPath.size, libPath.data, save_name.size, save_name.data, slot);
		}
	} else {
		result = str_format(state->arena, "%.*s%d.save", save_name.size, save_name.data, slot);

		if (png_filename) {
			*png_filename = str_format(state->arena, "%.*s%d.png", save_name.size, save_name.data, slot);
		}
	}

	return result;
}

static uint8_t savegame_does_load_game_exist(ng_string_t save_name, int32_t slot) {
	// TODO: GGSaveGameWaitUntilIdle(&__return);
	return os_file_exists(savegame_filename_for_slot(save_name, slot, NULL));
}

static ng_value_t _savegame_load_game_from_file_with_png(ng_string_t save_name, int32_t slot, ng_pack_data *imageData) {
	ng_string_t png_filepath = (ng_string_t){0};
	// j_GGSaveGameWaitUntilIdle(&png_filepath);

	png_filepath = (ng_string_t){0};
	ng_string_t save_filepath = savegame_filename_for_slot(save_name, slot, &png_filepath);

	if (!os_file_exists(save_filepath)) {
		return ng_null();
	}

	ng_pack_data save_data = os_load_data_from_file(save_filepath);
	ng_decrypt_savefile_data(save_data.data, save_data.size);
	ng_value_t save_dict = ng_pack_read_dict_from_data(save_data);

	if (save_dict.type == NGNull) {
		return ng_null();
	}

	if (imageData && png_filepath.size && os_file_exists(png_filepath)) {
		*imageData = os_load_data_from_file(png_filepath);
	}

	return save_dict;
}

static ng_game_image *_savegame_image_with_data(ng_pack_data imageData, ng_string_t imageName) {
	ng_image *img = ARENA_ALLOC(state->arena, ng_image);
	img->next = NULL;
	img->ss_img = NULL;
	img->type = NG_IMAGE_TYPE_PNG;
	img->image_name = imageName;
	ng_image_data img_data = ng_load_png_data(imageData, imageName);
	ng_image_entry_value value = (ng_image_entry_value){img_data.view, img_data.image, state->game.game_time};
	ng_image_cache_put(imageName, value);

	ng_game_image *game_image = ARENA_ALLOC(state->arena, ng_game_image);
	game_image->type = IMG_IMAGE;
	game_image->image = img;
	game_image->origin = (ng_point_t){0, 0};
	game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
	return game_image;
}

static ng_value_t savegame_load_game_from_file_with_png(ng_string_t save_name, int32_t slot, ng_game_image **image) {
	if (slot < 0 || slot > 9) {
		fprintf(stderr, "SaveLoad: Slot %d is outside range 0-%d", slot, 10);
		return ng_null();
	}

	saveload_cache_entry_t *entry = &state->save_load_cache[slot];

	if (!entry->valid) {
		entry->dict = ng_null();
		entry->image = (ng_pack_data){0};

		entry->dict = _savegame_load_game_from_file_with_png(save_name, slot, &entry->image);
		entry->valid = true;
	}

	ng_value_t result = entry->dict;

	if (image) {
		*image = NULL;

		if (entry->image.size) {
			ng_string_t imageName = (ng_string_t){0, 0};
			savegame_filename_for_slot(save_name, slot, &imageName);

			// j_GGCache::invalidate(cache, imageName);

			ng_game_image *img = _savegame_image_with_data(entry->image, imageName);
			if (img) {
				*image = img;
			}
		}
	}

	return result;
}

static ng_value_t savegame_get_savegame_info(int32_t slot, bool just_check) {
	if (slot < 0) {
		return ng_null();
	}

	ng_game_image *image = NULL;
	ng_string_t save_filename = NG_STRING("Savegame");
	ng_value_t save_data = savegame_load_game_from_file_with_png(save_filename, slot, &image);

	if (save_data.type == NGNull || ng_dict_int_or(ng_dict(save_data), NG_STRING("savegameVersion"), 0) != 2) {
		return ng_null();
	}

	ng_value_t result_info = ng_dictionary(state->arena);

	void *image_handle = 0;
	if (!just_check && image) {
		scene_add(image);
		image_handle = image;
	}

	ng_dict_set(state->arena, ng_dict(result_info), NG_STRING("savegame_image"), ng_pointer(image_handle));

	int32_t unix_time = ng_dict_int_or(ng_dict(save_data), NG_STRING("savegameUnixTime"), 0);
	ng_dict_set(state->arena, ng_dict(result_info), NG_STRING("savegame_date"), ng_integer(unix_time));

	int32_t playtime = ng_dict_int_or(ng_dict(save_data), NG_STRING("savegameGameTime"), 0);
	ng_dict_set(state->arena, ng_dict(result_info), NG_STRING("savegame_playtime"), ng_integer(playtime));

	int32_t game_mode = ng_dict_int_or(ng_dict(save_data), NG_STRING("savegameMode"), 0);
	ng_dict_set(state->arena, ng_dict(result_info), NG_STRING("savegame_mode"), ng_integer(game_mode));

	return result_info;
}

static ng_value_t savegame_load_value(ng_value_t obj) {
	if (obj.type == NGNull) {
		return obj;
	}

	if (obj.type == NGInteger) {
		return obj;
	}

	if (obj.type == NGFloat) {
		return obj;
	}

	if (obj.type == NGString) {
		ng_string_t str = ng_str(obj);
		if (!str.size) {
			return obj;
		}

		if (str_cequals(str, "!#null#!")) {
			return ng_null();
		}

		if (str_starts_with(str, NG_STRING("!#actor#!"))) {
			ng_string_t actorKey = str_substr(str, 9, str.size - 9);
			entity_t *actor = obj_from_key(actorKey);

			if (!actor) {
				fprintf(stderr, "Can't find saved actor %.*s", (int)actorKey.size, actorKey.data);
				return ng_null();
			}

			return actor->table;
		}

		if (str_starts_with(str, NG_STRING("!#room#!"))) {
			ng_string_t roomKey = str_substr(str, 8, str.size - 8);
			ng_room *room = room_from_key(roomKey);

			if (!room) {
				fprintf(stderr, "Can't find saved room %.*s", (int)roomKey.size, roomKey.data);
				return ng_null();
			}

			return room->table;
		}

		if (str_starts_with(str, NG_STRING("!#object#!"))) {
			ng_string_t objectPath = str_substr(str, 10, str.size - 10);
			str_string_result_t parts = str_split_by_character(objectPath, '.');

			if (parts.success) {
				ng_room *room = room_from_key(parts.value);
				if (room) {
					entity_t *object = room_find_object(room, parts.remainder);
					if (object) {
						return object->table;
					}
				}
			}

			fprintf(stderr, "Can't find room object %.*s", (int)objectPath.size, objectPath.data);
			return ng_null();
		}

		if (str_starts_with(str, NG_STRING("!#inventory#!"))) {
			ng_string_t invPath = str_substr(str, 13, str.size - 13);
			str_string_result_t parts = str_split_by_character(invPath, '.');

			if (parts.success) {
				ng_string_t actorKeyVal = parts.value;
				ng_value_t root_table = state->vm.root_table;
				ng_value_t actorTableVal = ng_dict_get(ng_dict(root_table), actorKeyVal);

				if (actorTableVal.type == NGDictionary) {
					ng_string_t itemKeyVal = parts.remainder;
					ng_value_t itemVal = ng_dict_get(ng_dict(actorTableVal), itemKeyVal);

					if (itemVal.type != NGNull) {
						return itemVal;
					}
				}
			}

			fprintf(stderr, "Can't find inventory %.*s", (int)invPath.size, invPath.data);
			return ng_null();
		}

		return ng_string(state->arena, str.data, str.size);
	}

	if (obj.type == NGArray) {
		ng_array_t *arr = ng_arr(obj);
		ng_value_t dinkyArray = ng_array(state->arena);

		for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
			ng_value_t item = ng_arr_v(arr, i);
			ng_arr_append(state->arena, ng_arr(dinkyArray), savegame_load_value(item));
		}

		return dinkyArray;
	}

	if (obj.type == NGDictionary) {
		ng_value_t dinkyTable = ng_dictionary(state->arena);
		ng_dictionary_t *dict = ng_dict(obj);

		ng_dict_iter_t iter = ng_dict_iter(dict);
		ng_string_t key = {0};
		while (ng_dict_next(&iter, &key)) {
			ng_value_t valObj = ng_dict_get(dict, key);
			ng_value_t elementVal = savegame_load_value(valObj);

			ng_dict_set(state->arena, ng_dict(dinkyTable), key, elementVal);
		}

		return dinkyTable;
	}

	// NG_ASSERT(false && "Unhandled object type");
	// if (obj.type == GGObjectType::Custom) {
	//     result.type = DK_CUSTOM;
	//     result.value.customData = obj->getCustomData();
	//     return result;
	// }

	return obj;
}

static void savegame_load_game_from_dictionary(ng_value_t dict) {
	if (dict.type != NGDictionary) {
		fprintf(stderr, "Empty dictionary\n");
		return;
	}

	if (ng_dict_int_or(ng_dict(dict), NG_STRING("savegameVersion"), 0) != 2) {
		fprintf(stderr, "Bad save data\n");
		return;
	}

	vm_call_root_func_a(NG_STRING("_receivePreLoadGame"), 0, 0, 0);
	scene_preload();

	for (uint32_t i = 0; i < state->rooms.count; i++) {
		ng_room *room = &state->rooms.data[i];
		vm_call_table_func_a(room->table, NG_STRING("receivePreLoadGame"), 0, 0);
	}

	for (uint32_t room_i = 0; room_i < state->rooms.count; room_i++) {
		ng_room *room = &state->rooms.data[room_i];
		for (uint32_t i = 0; i < room->entities.count; i++) {
			entity_t *entity = room->entities.data[i];
			if (entity->type == ENTITY_TYPE_ACTOR) {
				stop_talking(entity);
				obj_stop_walking(entity);
				vm_call_table_func_a(entity->table, NG_STRING("receivePreLoadGame"), 0, 0);
			}
			obj_stop_all_motors(entity);
		}
	}

	scene_load_game();
	state->game.game_time = ng_dict_float_or(ng_dict(dict), NG_STRING("savegameGameTime"), 0);

	int valVersion = ng_dict_int_or(ng_dict(dict), NG_STRING("savegameVersion"), 0);
	int valTime = ng_dict_int_or(ng_dict(dict), NG_STRING("savegameUnixTime"), 0);
	int valBuild = ng_dict_int_or(ng_dict(dict), NG_STRING("savegameBuild"), 0);

	ng_value_t root_table = state->vm.root_table;
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAVEGAME_TIME"), ng_integer(valTime));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAVEGAME_VERSION"), ng_integer(valVersion));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAVEGAME_BUILD"), ng_integer(valBuild));

	ng_dictionary_t *globals_dict = ng_dict_dict(ng_dict(dict), NG_STRING("globals"));
	if (globals_dict) {
		ng_dict_iter_t global_iter = ng_dict_iter(globals_dict);
		ng_string_t key = {0};
		while (ng_dict_next(&global_iter, &key)) {
			ng_value_t obj_value = ng_dict_get(globals_dict, key);
			ng_value_t dinky_val = savegame_load_value(obj_value);
			ng_dict_set(state->arena, ng_dict(root_table), key, dinky_val);
		}
	}

	ng_array_t *rooms_array = ng_dict_arr(ng_dict(dict), NG_STRING("rooms"));
	if (!rooms_array) {
		fprintf(stderr, "Malformed save data\n");
		return;
	}

	for (uint32_t i = 0; i < ng_arr_count(rooms_array); i++) {
		ng_value_t room_dict = rooms_array->data[i];
		ng_string_t room_key = ng_dict_str(ng_dict(room_dict), NG_STRING("key"));
		ng_room *room = room_by_key(room_key);
		if (!room) {
			fprintf(stderr, "Unknown room '%.*s' in save data.\n", (int)room_key.size, room_key.data);
			return;
		}

		room_load_dictionary(room, ng_dict(room_dict));
	}

	ng_array_t *actors_array = ng_dict_arr(ng_dict(dict), NG_STRING("actors"));
	if (!actors_array) {
		fprintf(stderr, "Malformed save data\n");
		return;
	}

	for (uint32_t i = 0; i < ng_arr_count(actors_array); i++) {
		ng_value_t actor_dict = actors_array->data[i];
		ng_string_t actor_key = ng_dict_str(ng_dict(actor_dict), NG_STRING("key"));
		entity_t *actor = obj_from_key(actor_key);
		if (!actor) {
			fprintf(stderr, "Unknown actor '%.*s' in save data.\n", (int)actor_key.size, actor_key.data);
			return;
		}

		obj_load_dict(actor, actor_dict);
	}

	ng_dictionary_t *yack_dict = ng_dict_dict(ng_dict(dict), NG_STRING("yack"));
	state->first_dict = ng_dict_get(yack_dict, NG_STRING("once"));
	state->temp_first_dict = ng_dict_get(yack_dict, NG_STRING("temponce"));

	ng_value_t *inv_result = find_raw_value(root_table, NG_STRING("Inventory"));
	if (!inv_result || inv_result->type != NGDictionary) {
		fprintf(stderr, "Inventory is not a table\n");
		return;
	}

	ng_value_t inv_table = *inv_result;
	ng_dictionary_t *inventory_dict = ng_dict_dict(ng_dict(dict), NG_STRING("inventory"));
	if (inventory_dict) {
		ng_dict_iter_t inventory_iter = ng_dict_iter(inventory_dict);
		ng_string_t key = {0};
		while (ng_dict_next(&inventory_iter, &key)) {
			ng_dictionary_t *item_dict = ng_dict_dict(inventory_dict, key);
			ng_value_t *item_raw_val = find_raw_value(inv_table, key);

			if (item_raw_val && item_raw_val->type == NGDictionary) {
				ng_dictionary_t *item_table = ng_dict(*item_raw_val);
				remove_saveable_vars(item_table);

				if (item_dict) {
					ng_dict_iter_t item_iter = ng_dict_iter(item_dict);
					ng_string_t prop_key = {0};
					while (ng_dict_next(&item_iter, &prop_key)) {
						ng_value_t v = savegame_load_value(ng_dict_get(item_dict, prop_key));
						ng_dict_set(state->arena, item_table, prop_key, v);
					}
				}
			}
		}
	}

	entity_t *selected_actor = vm_find_actor_by_key(ng_dict_str(ng_dict(dict), NG_STRING("selectedActor")));
	scene_set_actor(selected_actor);

	ng_string_t current_room_key = ng_dict_str(ng_dict(dict), NG_STRING("currentRoom"));
	if (!room_by_key(current_room_key)) {
		fprintf(stderr, "Unknow current room '%.*s'\n", (int)current_room_key.size, current_room_key.data);
		return;
	}

	for (uint32_t i = 0; i < state->rooms.count; i++) {
		ng_room *room = &state->rooms.data[i];
		vm_call_table_func_a(room->table, NG_STRING("receivePostLoadGame"), 0, 0);
	}

	for (uint32_t i = 0; i < state->entities.count; i++) {
		entity_t *entity = &state->entities.data[i];
		if (entity->type == ENTITY_TYPE_ACTOR) {
			vm_call_table_func_a(entity->table, NG_STRING("receivePostLoadGame"), 0, 0);
		}
	}

	scene_post_load(dict);
}

static void savegame_load_from_slot(int32_t slot) {
	ng_value_t dict = savegame_load_game_from_file_with_png(NG_STRING("Savegame"), slot, NULL);
	if (dict.type == NGNull) {
		fprintf(stderr, "Problem loading game.\n");
		return;
	}

#if 0
	char path[256];
	snprintf(path, sizeof(path), "Savegame%d-org.json", slot);
	FILE* f = fopen(path, "wb");
	dumpf(f, dict, 0);
	fclose(f);
#endif

	savegame_load_game_from_dictionary(dict);
}

static void remove_saveable_vars(ng_dictionary_t *dict) {
	ng_dict_iter_t iter = ng_dict_iter(dict);
	ng_string_t key = {0};
	while (ng_dict_next(&iter, &key)) {
		ng_value_t value = ng_dict_get(dict, key);
		if (key.size > 0 && key.data[0] == '_')
			continue;
		if (value.type == NGClosure)
			continue;
		if (value.type == NGDictionary) {
			int id = ng_dict_int(ng_dict(value), NG_STRING("_id"));
			if (id)
				continue;
		}

		ng_dict_rm(dict, key);
	}
}

typedef struct savegame_value_t {
	ng_value_t value;
	uint8_t valid;
} savegame_value_t;

static savegame_value_t savegame_save_value_impl(ng_string_t value_key, ng_value_t obj, int depth);
static savegame_value_t savegame_save_value(ng_string_t value_key, ng_value_t obj) {
	return savegame_save_value_impl(value_key, obj, 0);
}

static savegame_value_t savegame_save_value_impl(ng_string_t value_key, ng_value_t obj, int depth) {
	if (depth > 64) {
		return (savegame_value_t){ .value = ng_null(), .valid = 0 };
	}
	if (obj.type == NGNull) {
		ng_string_t str_null = NG_STRING("!#null#!");
		return (savegame_value_t){ .value = ng_string(state->arena, str_null.data, str_null.size), .valid = 1 };
	}

	if (obj.type == NGInteger || obj.type == NGFloat || obj.type == NGPoint) {
		return (savegame_value_t){ .value = obj, .valid = 1 };
	}

	if (obj.type == NGString) {
		ng_string_t str = ng_str(obj);
		return (savegame_value_t){ .value = ng_string(state->arena, str.data, str.size), .valid = 1 };
	}

	if (obj.type == NGArray) {
		ng_array_t *arr = ng_arr(obj);
		ng_value_t result_array = ng_array(state->arena);

		for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
			ng_value_t item = ng_arr_v(arr, i);
			savegame_value_t saved_item = savegame_save_value_impl(NG_STR_EMPTY(), item, depth + 1);
			if(saved_item.valid) {
				ng_arr_append(state->arena, ng_arr(result_array), saved_item.value);
			}
		}

		return (savegame_value_t){ .value = result_array, .valid = 1 };
	}

	if (obj.type == NGDictionary) {
		ng_dictionary_t *dict = ng_dict(obj);
		
		ng_value_t id_val = ng_dict_get(dict, NG_STRING("_id"));
		if(id_val.type == NGInteger) {
			int id = to_int(id_val);
			if(id >= 0x3d0900 && id < 0x4c4b40) {
				// room id range
				ng_string_t key = ng_dict_str(dict, NG_STRING("_key"));
				uint64_t tp_ = arena_pos(state->temp_arena);
				ng_string_t str = str_format(state->temp_arena, "!#room#!%.*s", (int)key.size, key.data);
				savegame_value_t res_ = (savegame_value_t){ .value = ng_string(state->arena, str.data, str.size), .valid = 1 };
				arena_restore(state->temp_arena, tp_);
				return res_;
			} else if(id >= 0x4c4b40 && id < 0x5b8d80) {
				// actor id range
				ng_string_t key = ng_dict_str(dict, NG_STRING("_key"));
				uint64_t tp_ = arena_pos(state->temp_arena);
				ng_string_t str = str_format(state->temp_arena, "!#actor#!%.*s", (int)key.size, key.data);
				savegame_value_t res_ = (savegame_value_t){ .value = ng_string(state->arena, str.data, str.size), .valid = 1 };
				arena_restore(state->temp_arena, tp_);
				return res_;
			} else if(id >= 0x5b8d80 && id < 0x6acfbf) {
				// object id range
				ng_string_t key = ng_dict_str(dict, NG_STRING("_key"));
				if(str_equals(key, value_key))
					return (savegame_value_t){ .value = ng_null(), .valid = 0 };

				int room_id = ng_dict_int(dict, NG_STRING("_room_id"));
				ng_room* room = ng_room_by_id(room_id);
				if(!room) {
					// object not attached to any known room: cannot be referenced
					return (savegame_value_t){ .value = ng_null(), .valid = 0 };
				}
				int type = ng_dict_int(dict, NG_STRING("_type"));
				if(type == 6) {
					uint64_t tp_ = arena_pos(state->temp_arena);
					ng_string_t str = str_format(state->temp_arena, "!#inventory#!%.*s.%.*s", (int)room->key.size, room->key.data, (int)key.size, key.data);
					savegame_value_t res_ = (savegame_value_t){ .value = ng_string(state->arena, str.data, str.size), .valid = 1 };
					arena_restore(state->temp_arena, tp_);
					return res_;
				}
				uint64_t tp_ = arena_pos(state->temp_arena);
				ng_string_t str = str_format(state->temp_arena, "!#object#!%.*s.%.*s", (int)room->key.size, room->key.data, (int)key.size, key.data);
				savegame_value_t res_ = (savegame_value_t){ .value = ng_string(state->arena, str.data, str.size), .valid = 1 };
				arena_restore(state->temp_arena, tp_);
				return res_;
			}
		} 

		ng_value_t result_dict = ng_dictionary(state->arena);
		ng_dict_iter_t iter = ng_dict_iter(dict);
		ng_string_t key = {0};
		while (ng_dict_next(&iter, &key)) {
			if (str_starts_with(key, NG_STRING("_")))
				continue;
			ng_value_t val_obj = ng_dict_get(dict, key);
			if (val_obj.type != NGClosure) {
				savegame_value_t saved_val = savegame_save_value_impl(key, val_obj, depth + 1);
				if(saved_val.valid) {
					ng_dict_set(state->arena, ng_dict(result_dict), key, saved_val.value);
				}
			}
		}

		return (savegame_value_t){ .value = result_dict, .valid = 1 };
	}

	return (savegame_value_t){ .value = ng_null(), .valid = 0 };
}

static ng_value_t obj_to_dict(entity_t *entity) {
	ng_value_t result = ng_dictionary(state->arena);
	ng_dictionary_t *dict = ng_dict(result);

	ng_dict_set(state->arena, dict, NG_STRING("key"), ng_string(state->arena, entity->key.data, entity->key.size));
	if(entity->render_offset.x != 0.f || entity->render_offset.y != 0.f) {
		ng_dict_set(state->arena, dict, NG_STRING("renderOffset"), ng_point(entity->render_offset.x, entity->render_offset.y));
	}
	if(entity->offset.x != 0.f || entity->offset.y != 0.f) {
		ng_dict_set(state->arena, dict, NG_STRING("objectOffset"), ng_point(entity->offset.x, entity->offset.y));
	}
	if(entity->color.r != 1.f || entity->color.g != 1.f || entity->color.b != 1.f || entity->color.a != 1.f) {
		uint64_t tp_ = arena_pos(state->temp_arena);
		ng_string_t str_color = str_format(state->temp_arena, "{%g,%g,%g,%g}", entity->color.r, entity->color.g, entity->color.b, entity->color.a);
		ng_dict_set(state->arena, dict, NG_STRING("color"), ng_string(state->arena, str_color.data, str_color.size));
		arena_restore(state->temp_arena, tp_);
	}
	if(entity->hidden) {
		ng_dict_set(state->arena, dict, NG_STRING("hidden"), ng_integer(entity->hidden));
	}
	if(entity->untouchable) {
		ng_dict_set(state->arena, dict, NG_STRING("touchable"), ng_integer(!entity->untouchable));
	}
	if(entity->room) {
		ng_dict_set(state->arena, dict, NG_STRING("room"), ng_string(state->arena, entity->room->key.data, entity->room->key.size));
	}
	if(entity->use_lighting) {
		ng_dict_set(state->arena, dict, NG_STRING("lighting"), ng_integer(entity->use_lighting));
	}
	if(entity->spine) {
		ng_dict_set(state->arena, dict, NG_STRING("spine"), ng_integer(entity->spine));
	}
	if (entity->type != ENTITY_TYPE_ACTOR) {
        if (entity->state) {
            ng_dict_set(state->arena, dict, NG_STRING("state"), ng_integer(entity->state));
		}
    } else {
		ng_dict_set(state->arena, dict, NG_STRING("roomsPosition"), ng_point(entity->pos.x, entity->pos.y));
		ng_dict_set(state->arena, dict, NG_STRING("usePos"), ng_point(entity->use_pos.x, entity->use_pos.y));
		ng_dict_set(state->arena, dict, NG_STRING("usePos2"), ng_point(entity->use_pos2.x, entity->use_pos2.y));
		ng_dict_set(state->arena, dict, NG_STRING("useDir"), ng_integer(entity->use_dir));
		ng_dict_set(state->arena, dict, NG_STRING("useDir2"), ng_integer(entity->use_dir2));
		// TODO: ng_dict_set(state->arena, dict, NG_STRING("hotspot"), entity->hotspot);
		if(entity->costume_name.size) {
			ng_dict_set(state->arena, dict, NG_STRING("costumeName"), ng_string(state->arena, entity->costume_name.data, entity->costume_name.size));
		}
		if(entity->costume_sheet.size) {
			ng_dict_set(state->arena, dict, NG_STRING("costumeSheet"), ng_string(state->arena, entity->costume_sheet.data, entity->costume_sheet.size));
		}
		if(entity->facing_dir != 4) {
			ng_dict_set(state->arena, dict, NG_STRING("facing"), ng_integer(entity->facing_dir));
		}
		if(entity->lock_facing_dir) {
			ng_dict_set(state->arena, dict, NG_STRING("lockFacing"), ng_integer(entity->lock_facing_dir));
		}
		if(entity->use_walkbox_set) {
			ng_dict_set(state->arena, dict, NG_STRING("walkboxSet"), ng_integer(entity->use_walkbox_set));
		}
		if(entity->spine_skin.size) {
			ng_dict_set(state->arena, dict, NG_STRING("spineSkin"), ng_string(state->arena, entity->spine_skin.data, entity->spine_skin.size));
		}
	}

	if (entity->anim_name_remap.type != NGNull) {
        ng_dict_set(state->arena, dict, NG_STRING("animRemap"), entity->anim_name_remap);
	}

	ng_value_t vars_dict = ng_dictionary(state->arena);
	ng_dict_iter_t iter = ng_dict_iter(ng_dict(entity->table));
	ng_string_t key = {0};
	while (ng_dict_next(&iter, &key)) {
		if (!str_starts_with(key, NG_STRING("_"))) {
			ng_value_t val = ng_dict_get(ng_dict(entity->table), key);
			if (val.type != NGClosure) {
				savegame_value_t saved_val = savegame_save_value(NG_STR_EMPTY(), val);
				if(saved_val.valid) {
					ng_dict_set(state->arena, ng_dict(vars_dict), key, saved_val.value);
				}
			}
		}
	}
	ng_dict_set(state->arena, dict, NG_STRING("vars"), vars_dict);

	return result;
}

static ng_value_t room_to_dict(ng_room *room) {
	ng_value_t result = ng_dictionary(state->arena);
	ng_dictionary_t *dict = ng_dict(result);

	ng_dict_set(state->arena, dict, NG_STRING("key"), ng_string(state->arena, room->key.data, room->key.size));

	ng_value_t vars_dict = ng_dictionary(state->arena);
	ng_dict_iter_t iter = ng_dict_iter(ng_dict(room->table));
	ng_string_t key = {0};
	while (ng_dict_next(&iter, &key)) {
		if (!str_starts_with(key, NG_STRING("_"))) {
			ng_value_t val = ng_dict_get(ng_dict(room->table), key);
			if (val.type != NGClosure) {
				savegame_value_t saved_val = savegame_save_value(key, val);
				if(saved_val.valid)
					ng_dict_set(state->arena, ng_dict(vars_dict), key, saved_val.value);
			}
		}
	}
	ng_dict_set(state->arena, dict, NG_STRING("vars"), vars_dict);

	ng_value_t objects_array = ng_array(state->arena);
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *entity = room->entities.data[i];
		if (!entity->temporary && (entity->type == ENTITY_TYPE_OBJECT || entity->type == ENTITY_TYPE_PROP)) {
			ng_arr_append(state->arena, ng_arr(objects_array), obj_to_dict(entity));
		}
	}
	ng_dict_set(state->arena, dict, NG_STRING("objects"), objects_array);

	return result;
}

static ng_pack_data take_screenshot(void) {
	int src_width = sapp_width();
	int src_height = sapp_height();
	int out_width = 320;
	int out_height = 180;
	int channels = 4;

	uint8_t *src_pixels = malloc(src_width * src_height * channels);
	uint8_t *out_pixels = malloc(out_width * out_height * channels);
	if (!src_pixels || !out_pixels) {
		fprintf(stderr, "Failed to allocate screenshot buffer\n");
		free(src_pixels);
		free(out_pixels);
		return (ng_pack_data){0};
	}

	#if defined(__APPLE__)
	{
		extern _sg_state_t _sg;

		const void *drawable_ptr = sapp_get_swapchain().metal.current_drawable;
		if (!drawable_ptr) {
			fprintf(stderr, "Failed to get current drawable\n");
			free(src_pixels);
			free(out_pixels);
			return (ng_pack_data){0};
		}

		id drawable_obj = (__bridge id)drawable_ptr;
		id<MTLTexture> source_tex = [drawable_obj texture];

		if (!source_tex) {
			fprintf(stderr, "Failed to get drawable texture\n");
			free(src_pixels);
			free(out_pixels);
			return (ng_pack_data){0};
		}

		MTLTextureDescriptor *textureDescriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
			width:src_width height:src_height mipmapped:NO];
		textureDescriptor.storageMode = MTLStorageModeManaged;
		textureDescriptor.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		id<MTLTexture> temp_texture = [_sg.mtl.device newTextureWithDescriptor:textureDescriptor];

		if (temp_texture) {
			id<MTLCommandBuffer> cmdbuffer = [_sg.mtl.cmd_queue commandBuffer];
			id<MTLBlitCommandEncoder> blitcmd = [cmdbuffer blitCommandEncoder];

			[blitcmd copyFromTexture:source_tex sourceSlice:0 sourceLevel:0
				sourceOrigin:MTLOriginMake(0,0,0) sourceSize:MTLSizeMake(src_width,src_height,1)
				toTexture:temp_texture destinationSlice:0 destinationLevel:0
				destinationOrigin:MTLOriginMake(0,0,0)];

			[blitcmd synchronizeTexture:temp_texture slice:0 level:0];
			[blitcmd endEncoding];

			[cmdbuffer commit];
			[cmdbuffer waitUntilCompleted];

			MTLRegion region = MTLRegionMake2D(0, 0, src_width, src_height);
			NSUInteger rowbyte = src_width * 4;
			[temp_texture getBytes:src_pixels bytesPerRow:rowbyte fromRegion:region mipmapLevel:0];
		}

		float x_ratio = (float)src_width / out_width;
		float y_ratio = (float)src_height / out_height;

		for (int y = 0; y < out_height; y++) {
			for (int x = 0; x < out_width; x++) {
				int src_x = (int)(x * x_ratio);
				int src_y = (int)(y * y_ratio);

				int src_idx = (src_y * src_width + src_x) * 4;
				int dst_idx = (y * out_width + x) * 4;

				// Convert BGRA to RGBA
				out_pixels[dst_idx] = src_pixels[src_idx + 2];     // R
				out_pixels[dst_idx + 1] = src_pixels[src_idx + 1]; // G
				out_pixels[dst_idx + 2] = src_pixels[src_idx];     // B
				out_pixels[dst_idx + 3] = src_pixels[src_idx + 3]; // A
			}
		}
	}
	#elif defined(SOKOL_GLCORE)
	{
		glReadPixels(0, 0, src_width, src_height, GL_RGBA, GL_UNSIGNED_BYTE, src_pixels);

		float x_ratio = (float)src_width / out_width;
		float y_ratio = (float)src_height / out_height;

		for (int y = 0; y < out_height; y++) {
			for (int x = 0; x < out_width; x++) {
				int src_x = (int)(x * x_ratio);
				int src_y = (int)(y * y_ratio);

				int src_idx = (src_y * src_width + src_x) * 4;
				int dst_idx = (y * out_width + x) * 4;

				out_pixels[dst_idx] = src_pixels[src_idx];         // R
				out_pixels[dst_idx + 1] = src_pixels[src_idx + 1]; // G
				out_pixels[dst_idx + 2] = src_pixels[src_idx + 2]; // B
				out_pixels[dst_idx + 3] = src_pixels[src_idx + 3]; // A
			}
		}
	}
	#elif defined(_WIN32)
	{
		extern _sg_state_t _sg;

		ID3D11Device *device = (ID3D11Device *)_sg.d3d11.dev;
		ID3D11DeviceContext *context = (ID3D11DeviceContext *)_sg.d3d11.ctx;
		ID3D11RenderTargetView *rtv = (ID3D11RenderTargetView *)sglue_swapchain().d3d11.render_view;

		if (!device || !context || !rtv) {
			fprintf(stderr, "Failed to get D3D11 objects\n");
			free(src_pixels);
			free(out_pixels);
			return (ng_pack_data){0};
		}

		ID3D11Resource *resource = NULL;
		rtv->lpVtbl->GetResource(rtv, &resource);

		D3D11_TEXTURE2D_DESC desc = {0};
		desc.Width = src_width;
		desc.Height = src_height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_STAGING;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

		ID3D11Texture2D *staging = NULL;
		device->lpVtbl->CreateTexture2D(device, &desc, NULL, &staging);

		if (staging) {
			context->lpVtbl->CopyResource(context, (ID3D11Resource *)staging, resource);

			D3D11_MAPPED_SUBRESOURCE mapped = {0};
			context->lpVtbl->Map(context, (ID3D11Resource *)staging, 0, D3D11_MAP_READ, 0, &mapped);

			uint8_t *src = (uint8_t *)mapped.pData;
			for (int y = 0; y < src_height; y++) {
				memcpy(src_pixels + y * src_width * 4, src + y * mapped.RowPitch, src_width * 4);
			}

			context->lpVtbl->Unmap(context, (ID3D11Resource *)staging, 0);

			float x_ratio = (float)src_width / out_width;
			float y_ratio = (float)src_height / out_height;

			for (int y = 0; y < out_height; y++) {
				for (int x = 0; x < out_width; x++) {
					int src_x = (int)(x * x_ratio);
					int src_y = (int)(y * y_ratio);

					int src_idx = (src_y * src_width + src_x) * 4;
					int dst_idx = (y * out_width + x) * 4;

					out_pixels[dst_idx] = src_pixels[src_idx];         // R
					out_pixels[dst_idx + 1] = src_pixels[src_idx + 1]; // G
					out_pixels[dst_idx + 2] = src_pixels[src_idx + 2]; // B
					out_pixels[dst_idx + 3] = src_pixels[src_idx + 3]; // A
				}
			}

			staging->lpVtbl->Release(staging);
		}

		if (resource) resource->lpVtbl->Release(resource);
	}
	#else
	{
		fprintf(stderr, "Screenshot not supported on this platform\n");
		free(src_pixels);
		free(out_pixels);
		return (ng_pack_data){0};
	}
	#endif

	int out_len = 0;
	uint8_t* png_data = NULL;
	uint8_t* png_data_src = stbi_write_png_to_mem(out_pixels, out_width*channels, out_width, out_height, channels, &out_len);
	if (!png_data_src) {
		fprintf(stderr, "Failed to write PNG\n");
		out_len = 0;
	} else {
		// one reusable buffer: the screenshot is consumed before the next one is taken
		static uint8_t *shot_buf;
		static int shot_cap;
		if (out_len > shot_cap) {
			shot_buf = (uint8_t *)realloc(shot_buf, out_len);
			shot_cap = out_len;
		}
		png_data = shot_buf;
		memcpy(png_data, png_data_src, out_len);
	}

	free(src_pixels);
	free(out_pixels);
	STBIW_FREE(png_data_src);
	return (ng_pack_data){.data = png_data, .size = out_len};
}

static ng_value_t savegame_create_save_dictionary(void) {
	vm_call_root_func_a(NG_STRING("_receivePreSaveGame"), 0, 0, 0);
	for (uint32_t i = 0; i < state->rooms.count; i++) {
		ng_room *room = &state->rooms.data[i];
		vm_call_table_func_a(room->table, NG_STRING("receivePreSaveGame"), 0, 0);
	}

	ng_string_t selected_actor_key = (ng_string_t){0};
	if (state->scene.actor) {
		selected_actor_key = state->scene.actor->key;
	}
	ng_string_t following_actor_key = (ng_string_t){0};
	if (state->scene.camera_following_actor) {
		following_actor_key = state->scene.camera_following_actor->key;
	}

	ng_string_t current_room_key = (ng_string_t){0};
	if (state->scene.room) {
		current_room_key = state->scene.room->key;
	}

	uint8_t casual_mode = to_int(ng_dict_get(ng_dict(state->vm.root_table), NG_STRING("_g_casual_mode")));
	
	// create savegame info
	ng_value_t result = ng_dictionary(state->arena);
	ng_dictionary_t *dict = ng_dict(result);
	ng_dict_set(state->arena, dict, NG_STRING("currentRoom"), ng_string(state->arena, current_room_key.data, current_room_key.size));
	ng_dict_set(state->arena, dict, NG_STRING("followingActor"), ng_string(state->arena, following_actor_key.data, following_actor_key.size));
	ng_dict_set(state->arena, dict, NG_STRING("savegameBuild"), ng_integer(0));
	ng_dict_set(state->arena, dict, NG_STRING("savegameGameTime"), ng_float(state->game.game_time));
	ng_dict_set(state->arena, dict, NG_STRING("savegameMode"), ng_integer(casual_mode));
	ng_dict_set(state->arena, dict, NG_STRING("savegameUnixTime"), ng_integer((int32_t)time(NULL)));
	ng_dict_set(state->arena, dict, NG_STRING("savegameVersion"), ng_integer(2));
	ng_dict_set(state->arena, dict, NG_STRING("selectedActor"), ng_string(state->arena, selected_actor_key.data, selected_actor_key.size));

	// save game scene
	ng_string_t overlay_color = NG_STRING("{0,0,0,0}");
	ng_value_t game_scene_dict = ng_dictionary(state->arena);
	ng_dict_set(state->arena, ng_dict(game_scene_dict), NG_STRING("overlayColor"), ng_string(state->arena, overlay_color.data, overlay_color.size));
	ng_dict_set(state->arena, dict, NG_STRING("gameScene"), game_scene_dict);

	// save global variables (starting with "_g_")
	ng_value_t globals_dict = ng_dictionary(state->arena);
	ng_value_t root_table = state->vm.root_table;
	ng_dict_iter_t global_iter = ng_dict_iter(ng_dict(root_table));
	ng_string_t key = {0};
	while (ng_dict_next(&global_iter, &key)) {
		if (str_starts_with(key, NG_STRING("_g_")) || str_starts_with(key, NG_STRING("_v_"))) {
			ng_value_t val = ng_dict_get(ng_dict(root_table), key);
			if (val.type != NGClosure) {
				savegame_value_t saved_val = savegame_save_value(key, val);
				if(saved_val.valid) {
					ng_dict_set(state->arena, ng_dict(globals_dict), key, saved_val.value);
				}
			}
		}
	}
	ng_dict_set(state->arena, dict, NG_STRING("globals"), globals_dict);

	// save rooms
	ng_value_t rooms_array = ng_array(state->arena);
	for (uint32_t i = 0; i < state->rooms.count; i++) {
		ng_room *room = &state->rooms.data[i];
		ng_arr_append(state->arena, ng_arr(rooms_array), room_to_dict(room));
	}
	ng_dict_set(state->arena, dict, NG_STRING("rooms"), rooms_array);

	// save actors
	ng_value_t actors_array = ng_array(state->arena);
	for (uint32_t i = 0; i < state->entities.count; i++) {
		entity_t *entity = &state->entities.data[i];
		if (entity->type == ENTITY_TYPE_ACTOR) {
			ng_arr_append(state->arena, ng_arr(actors_array), obj_to_dict(entity));
		}
	}
	ng_dict_set(state->arena, dict, NG_STRING("actors"), actors_array);

	// save yack (once and temponce)
	ng_value_t yack_dict = ng_dictionary(state->arena);
	ng_dict_set(state->arena, ng_dict(yack_dict), NG_STRING("once"), state->first_dict);
	ng_dict_set(state->arena, ng_dict(yack_dict), NG_STRING("temponce"), state->temp_first_dict);
	ng_dict_set(state->arena, dict, NG_STRING("yack"), yack_dict);

	// save inventory
	ng_value_t inventory_dict = ng_dictionary(state->arena);
	ng_value_t *inv_result = find_raw_value(root_table, NG_STRING("Inventory"));
	if (inv_result && inv_result->type == NGDictionary) {
		ng_dictionary_t *inv_table = ng_dict(*inv_result);
		ng_dict_iter_t inv_iter = ng_dict_iter(inv_table);
		ng_string_t inv_key = {0};
		while (ng_dict_next(&inv_iter, &inv_key)) {
			ng_value_t item_val = ng_dict_get(inv_table, inv_key);
			if (item_val.type == NGDictionary) {
				ng_value_t item_dict = ng_dictionary(state->arena);
				ng_dict_iter_t item_iter = ng_dict_iter(ng_dict(item_val));
				ng_string_t prop_key = {0};
				while (ng_dict_next(&item_iter, &prop_key)) {
					if (!str_starts_with(prop_key, NG_STRING("_"))) {
						ng_value_t prop_val = ng_dict_get(ng_dict(item_val), prop_key);
						if (prop_val.type != NGClosure) {
							savegame_value_t saved_prop = savegame_save_value(prop_key, prop_val);
							if(saved_prop.valid) {
								ng_dict_set(state->arena, ng_dict(item_dict), prop_key, saved_prop.value);
							}
						}
					}
				}
				ng_dict_set(state->arena, ng_dict(inventory_dict), inv_key, item_dict);
			}
		}
	}
	ng_dict_set(state->arena, dict, NG_STRING("inventory"), inventory_dict);

	return result;
}

static void savegame_save_to_slot(int32_t slot) {
	if (slot < 0 || slot > 9) {
		// save thumbnail PNG
		char path[256];
		snprintf(path, sizeof(path), "Savegame%d.png", -slot);
		FILE* f = fopen(path, "wb");
		fwrite(state->save.screenshot_data.data, 1, state->save.screenshot_data.size, f);
		fclose(f);

		// save savegame data to buffer and encrypt it
		uint8_t *buffer = ARENA_ALLOC_ARRAY(state->temp_arena, uint8_t, MB(2));
		ng_mem_stream_t mem_ctx;
		ng_stream_writer stream = ng_mem_stream(&mem_ctx, buffer, MB(2));

		ng_pack_writer writer = {0};
		writer.arena = state->temp_arena;
		writer.string_dict = NULL;
		ng_pack_write_dict(&writer, &stream, state->save.save_dict);
		ng_shfree(writer.string_dict);

		uint64_t data_size = stream.get_pos(&stream);
		ng_decrypt_savefile_data(buffer, data_size);

		// write data to save file
		snprintf(path, sizeof(path), "Savegame%d.save", -slot);
		f = fopen(path, "wb");
		fwrite(buffer, 1, data_size, f);
		fclose(f);
		return;
	}

	if (state->game.cutscene_id || !state->dialog.is_done) {
		if (slot != 1) {
			fprintf(stderr, "Can't save in cutscene or yack.\n");
			return;
		}
	} else {
		state->save.save_dict = savegame_create_save_dictionary();
		state->save.slot = slot;

		if (!slot) {
			vm_call_root_func(NG_STRING("_receiveSaveUI"), ng_null());
		}

	}

	state->save.pending = 1;
}

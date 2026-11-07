static uint8_t os_file_exists(ng_string_t path) {
    char c_path[256];
    snprintf(c_path, sizeof(c_path), "%.*s", (int)path.size, path.data);
    return access(c_path, F_OK) == 0;
}

static ng_pack_data os_load_data_from_file(ng_string_t path) {
    char c_path[256];
    snprintf(c_path, sizeof(c_path), "%.*s", (int)path.size, path.data);
    FILE* file = fopen(c_path, "rb");
    if (!file) {
        fprintf(stderr, "Failed to open file: %.*s\n", (int)path.size, path.data);
        return (ng_pack_data){0};
    }
    fseek(file, 0, SEEK_END);
    size_t size = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t* data = malloc(size);
    fread(data, 1, size, file);
    fclose(file);
    return (ng_pack_data){ .data = data, .size = size };
}

static ng_string_t savegame_filename_for_slot(ng_string_t save_name, int32_t slot, ng_string_t* png_filename) {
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

static ng_value_t _savegame_load_game_from_file_with_png(ng_string_t save_name, int32_t slot, ng_pack_data* imageData) {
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

static ng_game_image* _savegame_image_with_data(ng_pack_data imageData, ng_string_t imageName) {
    ng_image* img = ARENA_ALLOC(state->arena, ng_image);
    img->next = NULL;
    img->ss_img = NULL;
    img->type = NG_IMAGE_TYPE_PNG;
    img->image_name = imageName;
    ng_image_data img_data = ng_load_png_data(imageData, imageName);
    ng_image_entry_value value = (ng_image_entry_value){img_data.view, img_data.image, state->game.game_time};
    ng_shput(state->cache.images, imageName, value);

    ng_game_image* game_image = ARENA_ALLOC(state->arena, ng_game_image);
    game_image->type = IMG_IMAGE;
    game_image->image = img;
    game_image->origin = (ng_point_t){0, 0};
    game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
    return game_image;
}

static ng_value_t savegame_load_game_from_file_with_png(ng_string_t save_name, int32_t slot, ng_game_image** image) {
    if (slot < 0 || slot > 9) {
        fprintf(stderr, "SaveLoad: Slot %d is outside range 0-%d", slot, 10);
        return ng_null();
    }

    saveload_cache_entry_t* entry = &state->save_load_cache[slot];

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
            ng_string_t imageName = (ng_string_t){ 0, 0 };
            savegame_filename_for_slot(save_name, slot, &imageName);
            
            // j_GGCache::invalidate(cache, imageName);

            ng_game_image* img = _savegame_image_with_data(entry->image, imageName);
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

    ng_game_image* image = NULL;
    ng_string_t save_filename = NG_STRING("Savegame");
    ng_value_t save_data = savegame_load_game_from_file_with_png(save_filename, slot, &image);

    if (save_data.type == NGNull || ng_dict_int_or(ng_dict(save_data), NG_STRING("savegameVersion"), 0) != 2) {
        return ng_null();
    }

    ng_value_t result_info = ng_dictionary(state->arena);

    void* image_handle = 0;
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
            entity_t* actor = obj_from_key(actorKey);

            if (!actor) {
                fprintf(stderr, "Can't find saved actor %.*s", (int)actorKey.size, actorKey.data);
                return ng_null();
            }

            return actor->table;
        }

        if (str_starts_with(str, NG_STRING("!#room#!"))) {
            ng_string_t roomKey = str_substr(str, 8, str.size - 8);
            ng_room* room = room_from_key(roomKey);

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
                ng_room* room = room_from_key(parts.value);
                if (room) {
                    entity_t* object = room_find_object(room, parts.remainder);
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
        ng_array_t* arr = ng_arr(obj);
        ng_value_t dinkyArray = ng_array(state->arena);

        for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
            ng_value_t item = ng_arr_v(arr, i);
            ng_arr_append(state->arena, ng_arr(dinkyArray), savegame_load_value(item));
        }

        return dinkyArray;
    }

    if (obj.type == NGDictionary) {
        ng_value_t dinkyTable = ng_dictionary(state->arena);
        ng_dictionary_t* dict = ng_dict(obj);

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

    vm_call_root_func(NG_STRING("_receivePreLoadGame"), 0);
    scene_preload();

    for (uint32_t i = 0; i < state->rooms.count; i++) {
        ng_room* room = &state->rooms.data[i];
        vm_call_table_func(room->table, NG_STRING("receivePreLoadGame"));
    }

    for (uint32_t room_i = 0; room_i < state->rooms.count; room_i++) {
        ng_room* room = &state->rooms.data[room_i];
        for (uint32_t i = 0; i < room->entities.count; i++) {
            entity_t* entity = room->entities.data[i];
            if (entity->type == ENTITY_TYPE_ACTOR) {
                stop_talking(entity);
                obj_stop_walking(entity);
                vm_call_table_func(entity->table, NG_STRING("receivePreLoadGame"));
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

    ng_dictionary_t* globals_dict = ng_dict_dict(ng_dict(dict), NG_STRING("globals"));
    if (globals_dict) {
        ng_dict_iter_t global_iter = ng_dict_iter(globals_dict);
        ng_string_t key={0};
        while(ng_dict_next(&global_iter, &key)) {
            ng_value_t obj_value = ng_dict_get(globals_dict, key);
            ng_value_t dinky_val = savegame_load_value(obj_value);
            ng_dict_set(state->arena, ng_dict(root_table), key, dinky_val);
        }
    }

    ng_array_t* rooms_array = ng_dict_arr(ng_dict(dict), NG_STRING("rooms"));
    if (!rooms_array) {
        fprintf(stderr, "Malformed save data\n");
        return;
    }

    for(uint32_t i = 0; i < ng_arr_count(rooms_array); i++) {
        ng_value_t room_dict = rooms_array->data[i];
        ng_string_t room_key = ng_dict_str(ng_dict(room_dict), NG_STRING("key"));
        ng_room* room = room_by_key(room_key);
        if (!room) {
            fprintf(stderr, "Unknown room '%.*s' in save data.\n", (int)room_key.size, room_key.data);
            return;
        }

        room_load_dictionary(room, ng_dict(room_dict));
    }

    ng_array_t* actors_array = ng_dict_arr(ng_dict(dict), NG_STRING("actors"));
    if (!actors_array) {
        fprintf(stderr, "Malformed save data\n");
        return;
    }

    for (uint32_t i = 0; i < ng_arr_count(actors_array); i++) {
        ng_value_t actor_dict = actors_array->data[i];
        ng_string_t actor_key = ng_dict_str(ng_dict(actor_dict), NG_STRING("key"));
        entity_t* actor = obj_by_name(actor_key);
        if (!actor) {
            fprintf(stderr, "Unknown actor '%.*s' in save data.\n", (int)actor_key.size, actor_key.data);
            return;
        }

        obj_load_dict(actor, actor_dict);
    }
    
    ng_dictionary_t* yack_dict = ng_dict_dict(ng_dict(dict), NG_STRING("yack"));
    state->first_dict = ng_dict_get(yack_dict, NG_STRING("once"));
    state->temp_first_dict = ng_dict_get(yack_dict, NG_STRING("temponce"));

    ng_value_t* inv_result = find_raw_value(root_table, NG_STRING("Inventory"));
    if (!inv_result || inv_result->type != NGDictionary) {
        fprintf(stderr, "Inventory is not a table\n");
        return;
    }

    ng_value_t inv_table = *inv_result;
    ng_dictionary_t* inventory_dict = ng_dict_dict(ng_dict(dict), NG_STRING("inventory"));
    if (inventory_dict) {
        ng_dict_iter_t inventory_iter = ng_dict_iter(inventory_dict);
        ng_string_t key = {0};
        while (ng_dict_next(&inventory_iter, &key)) {
            ng_dictionary_t* item_dict = ng_dict_dict(inventory_dict, key);
            ng_value_t* item_raw_val = find_raw_value(inv_table, key);

            if (item_raw_val && item_raw_val->type == NGDictionary) {
                ng_dictionary_t* item_table = ng_dict(*item_raw_val);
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

    entity_t* selected_actor = vm_find_actor_by_key(ng_dict_str(ng_dict(dict), NG_STRING("selectedActor")));
    scene_set_actor(selected_actor);

    ng_string_t current_room_key = ng_dict_str(ng_dict(dict), NG_STRING("currentRoom"));
    if(!room_by_key(current_room_key)) {
        fprintf(stderr, "Unknow current room '%.*s'\n", (int)current_room_key.size, current_room_key.data);
        return;
    }

    for (uint32_t i = 0; i < state->rooms.count; i++) {
        ng_room* room = &state->rooms.data[i];
        vm_call_table_func(room->table, NG_STRING("receivePostLoadGame"));
    }

    for (uint32_t i = 0; i < state->entities.count; i++) {
        entity_t* entity = &state->entities.data[i];
        if(entity->type == ENTITY_TYPE_ACTOR) {
            vm_call_table_func(entity->table, NG_STRING("receivePostLoadGame"));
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

    savegame_load_game_from_dictionary(dict);
}

static void remove_saveable_vars(ng_dictionary_t* dict) {
  ng_dict_iter_t iter = ng_dict_iter(dict);
  ng_string_t key = {0};
  while (ng_dict_next(&iter, &key)) {
    ng_value_t value = ng_dict_get(dict, key);
    if(key.size > 0 && key.data[0] == '_') continue;
    if(value.type == NGClosure) continue;
    if(value.type == NGDictionary) {
      int id = ng_dict_int(ng_dict(value), NG_STRING("_id"));
      if (id)
        continue;
    }

    ng_dict_rm(dict, key);
  }
}

static void achievements_define(ng_string_t name, ng_dictionary_t* props) {
    if (ng_dict_has_key(props, NG_STRING("desc"))) {
        ng_value_t entry = ng_dictionary(state->arena);

        ng_dict_set(state->arena, ng_dict(entry), NG_STRING("name"), ng_string(state->arena, name.data, name.size));

        ng_string_t desc = ng_dict_str(props, NG_STRING("desc"));
        ng_dict_set(state->arena, ng_dict(entry), NG_STRING("desc"), ng_string(state->arena, desc.data, desc.size));

        ng_string_t stat = ng_dict_str(props, NG_STRING("stat"));
        ng_dict_set(state->arena, ng_dict(entry), NG_STRING("stat"), ng_string(state->arena, stat.data, stat.size));

        int32_t total = ng_dict_int_or(props, NG_STRING("total"), 1);
        ng_dict_set(state->arena, ng_dict(entry), NG_STRING("total"), ng_integer(total));

        ng_dict_set(state->arena, ng_dict(state->achievements.defines), name, entry);
    } else {
        fprintf(stderr, "Achivement %.*s define missing data", (int)name.size, name.data);
    }
}

static void achievements_mark(ng_string_t name, ng_string_t collect) {
    ng_achievement_t entry;
    entry.name = name;
    entry.collect = collect;
    ng_arrpush(state->achievements.cache, entry);
}

static float achievements_get_progress(ng_string_t name) {
    if (!name.size) {
        return 0.0f;
    }

    ng_value_t def = ng_dict_get(ng_dict(state->achievements.defines), name);
    int32_t total = ng_dict_int_or(ng_dict(def), NG_STRING("total"), 0);

    if (def.type == NGNull) {
        return 0.0f;
    }

    ng_value_t ach_prefs =  prefs_get(&state->private_prefs, NG_STRING("achievements"));
    if (ach_prefs.type == NGNull) {
        return 0.0f;
    }

    ng_value_t saved_val = ng_dict_get(ng_dict(ach_prefs), name);
    if (saved_val.type != NGInteger) {
        return 0.0f;
    }

    int32_t current = to_int(saved_val);
    if (current == -1) {
        return 1.0f;
    }

    return (float)current / (float)total;
}

static void achievements_notify_ui(ng_string_t name, ng_value_t def, int32_t total, int32_t count_after) {
    ng_string_t desc = ng_dict_str(ng_dict(def), NG_STRING("desc"));
    if (!desc.size) {
        desc = NG_STRING("Unknown");
    }

    ng_value_t p1 = ng_string(state->arena, name.data, name.size);
    ng_value_t p2 = ng_string(state->arena, desc.data, desc.size);
    ng_value_t p3 = ng_integer(total);
    ng_value_t p4 = ng_integer(count_after);
    vm_call_root_func(NG_STRING("_receiveAchievement"), p1, p2, p3, p4);
}

static void achievements_flush(void) {
    if (state->settings.NO_ACHIEVEMENTS || ((state->game.game_running_state >> 10) & 1)) {
        return;
    }

    ng_dictionary_t* defines = ng_dict(state->achievements.defines);
    if (!defines || !ng_dict_count(defines)) {
        return;
    }

    ng_value_t prefs_val = prefs_get(&state->private_prefs, NG_STRING("achievements"));
    if (prefs_val.type == NGNull) {
        prefs_val = ng_dictionary(state->arena);
    }
    ng_dictionary_t* prefs = ng_dict(prefs_val);

    for (size_t i = 0; i < ng_arrlenu(state->achievements.cache); i++) {
        ng_achievement_t* item = &state->achievements.cache[i];
        if (!item->name.size) {
            continue;
        }

        ng_value_t def = ng_dict_get(defines, item->name);
        if (def.type == NGNull) {
            continue;
        }

        int32_t cur = ng_dict_int_or(prefs, item->name, 0);
        int32_t is_test = str_equals(item->name, NG_STRING("Test"));
        if (cur == -1 && !is_test) {
            continue;
        }

        int32_t total = ng_dict_int_or(ng_dict(def), NG_STRING("total"), 0);
        int32_t unlocked = 0;
        int32_t step_count = 0;

        if (!item->collect.size) {
            if (cur >= 0) {
                step_count = cur + 1;
                unlocked = (step_count >= total) ? 1 : 0;
                ng_dict_set(state->arena, prefs, item->name, ng_integer(unlocked ? -1 : step_count));
            }
        } else {
            ng_string_t collect_key = str_format(state->arena, "%.*s_collect", (int)item->name.size, item->name.data);
            ng_value_t col_val = ng_dict_get(prefs, collect_key);
            if (col_val.type == NGNull) {
                col_val = ng_dictionary(state->arena);
            }
            ng_dictionary_t* col_dict = ng_dict(col_val);

            ng_dict_set(state->arena, col_dict, item->collect, ng_integer(1));

            int32_t col_size = ng_dict_count(col_dict);
            unlocked = (col_size >= total) ? 1 : 0;
            ng_dict_set(state->arena, prefs, collect_key, col_val);
            ng_dict_set(state->arena, prefs, item->name, ng_integer(unlocked ? -1 : col_size));
        }

        prefs_set(&state->private_prefs, NG_STRING("achievements"), prefs_val);
        prefs_sync(&state->private_prefs, 0);

        if (state->settings.SHOW_ACHIEVEMENTS && (total == -10001 || unlocked)) {
            achievements_notify_ui(item->name, def, total, step_count + 1);
        }
    }

    ng_arrfree(state->achievements.cache);
}
#define PREFS_SYNC_FORCE 1

static ng_value_t prefs_get(ng_user_prefs_t *prefs, ng_string_t key) {
    return ng_dict_get(ng_dict(prefs->dict), key);
}

static ng_value_t* prefs_get_ref(ng_user_prefs_t *prefs, ng_string_t key) {
    return ng_dict_get_ref(ng_dict(prefs->dict), key);
}

static void prefs_set(ng_user_prefs_t *prefs, ng_string_t key, ng_value_t value) {
    ng_dict_set(state->arena, ng_dict(prefs->dict), key, value);
    prefs->dirty = 1;
}

static void prefs_set_int(ng_user_prefs_t *prefs, ng_string_t key, int value) {
	ng_dict_set(state->arena, ng_dict(prefs->dict), key, ng_integer(value));
    prefs->dirty = 1;
}

static void prefs_set_float(ng_user_prefs_t *prefs, ng_string_t key, float value) {
	ng_dict_set(state->arena, ng_dict(prefs->dict), key, ng_float(value));
    prefs->dirty = 1;
}

static void prefs_sync(ng_user_prefs_t *prefs, int options) {
    if(prefs->dirty || (options & PREFS_SYNC_FORCE)) {
        rwd_write_to_file(state->arena, prefs->name, prefs->dict);
        prefs->dirty = 0;
    }
}

static void prefs_read(ng_user_prefs_t *prefs) {
    prefs->dict = rwd_read_from_file(state->arena, prefs->name);
}
#define FMOD_SUCCESS(result) ((result) == FMOD_OK)

static const char* BUS_MUSIC = "music";
static const char* BUS_VOICE = "voice";

typedef struct _audio_handle_t {
    const char* name;
    ng_pack_data data;
    uint64_t pos;
} _audio_handle_t;

static void audio_init(void) {
    FMOD_RESULT result = FMOD_Studio_System_Create(&state->audio.studio_system, FMOD_VERSION);
    if (result != FMOD_OK) {
        fprintf(stderr, "FMOD error! (%d) %s\n", result, FMOD_ErrorString(result));
        exit(-1);
    }

    FMOD_STUDIO_ADVANCEDSETTINGS settings = {0};
    settings.cbsize = sizeof(FMOD_STUDIO_ADVANCEDSETTINGS);
    result = FMOD_Studio_System_GetAdvancedSettings(state->audio.studio_system, &settings);
    if (result != FMOD_OK) {
        fprintf(stderr, "FMOD error! (%d) %s\n", result, FMOD_ErrorString(result));
        exit(-1);
    }
    settings.encryptionkey = "skkpycwtxzxnbozd0hb1ial0hxnrbuo0";
    result = FMOD_Studio_System_SetAdvancedSettings(state->audio.studio_system, &settings);
    if (result != FMOD_OK) {
        fprintf(stderr, "FMOD error! (%d) %s\n", result, FMOD_ErrorString(result));
        exit(-1);
    }

    result = FMOD_Studio_System_Initialize(state->audio.studio_system, 512, FMOD_STUDIO_INIT_NORMAL, FMOD_INIT_NORMAL, 0);
    if (result != FMOD_OK) {
        fprintf(stderr, "FMOD error! (%d) %s\n", result, FMOD_ErrorString(result));
        exit(-1);
    }

    FMOD_Studio_System_GetCoreSystem(state->audio.studio_system, &state->audio.system);

    _audio_handle_t* audio_handles = ARENA_ALLOC_ARRAY(state->audio.arena, _audio_handle_t, 100);
    pool_init(&state->audio_pool, audio_handles, sizeof(_audio_handle_t)*100, sizeof(_audio_handle_t), AlignOf(_audio_handle_t));
}

static void show_sound_text(ng_string_t text, entity_t* obj) {
    if (!text.size) {
        return;
    }

    ng_value_t param_entity_table = {0};
    if (obj) {
        param_entity_table = obj->table;
    }

    vm_call_root_func(NG_STRING("_soundText"), ng_string(state->arena, text.data, text.size), param_entity_table);
}

static FMOD_RESULT _audio_open(const char *name, unsigned int *filesize, void **handle, void *userdata) {
    arena_t* arena = state->audio.arena;
    ng_pack_data data = ng_packs_read_raw(arena, NG_STRING(name));
    _audio_handle_t* h = pool_alloc(&state->audio_pool);
    h->name = name;
    h->data = data;
    h->pos = 0;
    *filesize = data.size;
    *handle = h;
    return FMOD_OK;
}

static FMOD_RESULT _audio_close(void *handle, void *userdata) {
    pool_free(&state->audio_pool, handle);
    return FMOD_OK;
}

static FMOD_RESULT _audio_read(void *handle, void *buffer, unsigned int sizebytes, unsigned int *bytesread, void *userdata) {
    _audio_handle_t* h = (_audio_handle_t*)handle;
    uint64_t size = NG_MIN(sizebytes, h->data.size - h->pos);
    memcpy(buffer, h->data.data + h->pos, size);
    h->pos += size;
    *bytesread = (unsigned int)size;
    return FMOD_OK;
}

static FMOD_RESULT _audio_seek(void *handle, unsigned int pos, void *userdata) {
    _audio_handle_t* h = (_audio_handle_t*)handle;
    h->pos = pos;
    return FMOD_OK;
}

static void audio_load_bank(ng_string_t bank_name) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%.*s.bank", (int)bank_name.size, bank_name.data);
    FMOD_System_SetFileSystem(state->audio.system, _audio_open, _audio_close, _audio_read, _audio_seek, 0, 0, 0xFFFFFFFF);
    NG_ASSERT(state->audio.bank_count < MAX_BANKS);
    FMOD_STUDIO_BANK** bank = &state->audio.banks[state->audio.bank_count++];
    FMOD_RESULT result = FMOD_Studio_System_LoadBankFile(state->audio.studio_system, buf, FMOD_STUDIO_LOAD_BANK_NORMAL, bank);
    if (result == FMOD_OK) {
        snprintf(buf, sizeof(buf),"%.*s.strings.bank", (int)bank_name.size, bank_name.data);
        if(ng_packs_entry(NG_STRING(buf)).len != 0) {
            result = FMOD_Studio_System_LoadBankFile(state->audio.studio_system, buf, FMOD_STUDIO_LOAD_BANK_NORMAL, bank);
        } else {
            snprintf(buf, sizeof(buf),"%.*s.assets.bank", (int)bank_name.size, bank_name.data);
            if(ng_packs_entry(NG_STRING(buf)).len != 0) {
                result = FMOD_Studio_System_LoadBankFile(state->audio.studio_system, buf, FMOD_STUDIO_LOAD_BANK_NORMAL, bank);
            }
        }
    }
}

static void audio_load_lang_bank(void) {
    if(state->audio.banks[state->audio.lang_bank]) {
        FMOD_Studio_Bank_Unload(state->audio.banks[state->audio.lang_bank]);
        state->audio.banks[state->audio.lang_bank] = 0;
        state->audio.bank_count--;
    }
    ng_string_t bank_name = str_cequals(state->game.language_vo, "de") ? NG_STRING("Talkies_de") : NG_STRING("Talkies_en");
    audio_load_bank(bank_name);
}

static void audio_load_banks(void) {
    audio_load_bank(NG_STRING("MasterBank"));
    audio_load_bank(NG_STRING("Music"));
    state->audio.lang_bank = state->audio.bank_count;
    audio_load_lang_bank();
}

#if 0
static void audio_shutdown(void) {
    FMOD_Studio_System_Release(&state->audio.studio_system);
}
#endif

static uint32_t audio_play_event_by_name(ng_string_t name) {
    char buf[128];
    strncpy(buf, (char*)name.data, name.size);
    buf[name.size] = '\0';
    FMOD_STUDIO_EVENTDESCRIPTION* e = NULL;
    FMOD_RESULT result = FMOD_Studio_System_GetEvent(state->audio.studio_system, buf, &e);
    if(result != FMOD_OK) return 0;
    result = FMOD_Studio_EventDescription_CreateInstance(e, &state->audio.instance);
    if(result != FMOD_OK) return 0;
    result = FMOD_Studio_EventInstance_Start(state->audio.instance);
    if(result != FMOD_OK) return 0;
    result = FMOD_Studio_EventInstance_Release(state->audio.instance);
    if(result != FMOD_OK) return 0;
    uint32_t id = state->audio_instance_id.next_id++;
    result = FMOD_Studio_EventInstance_SetUserData(state->audio.instance, (void*)(uintptr_t)id);
    if(result != FMOD_OK) return 0;
    return id;
}

static void audio_stop_event(uint32_t id) {
    active_event_id_map_item* item = ng_hmgetp_null(state->audio.active_event_instance_map, id);
    if(item) {
        FMOD_Studio_EventInstance_Stop(item->value, 0);
    }
}

static void audio_set_event_volume(int32_t instance_id, float volume) {
    active_event_id_map_item* item = ng_hmgetp_null(state->audio.active_event_instance_map, instance_id);
    if(item) {
        FMOD_Studio_EventInstance_SetVolume(item->value, volume);
    }
}

static int32_t FMOD_ERROR(enum FMOD_RESULT result, const char* info) {
    if (result) {
        uint64_t result_id = (uint64_t)result;
        if (info) {
            fprintf(stderr, "FMOD error! (%llu) (%s)\n", result_id, info);
            return result;
        }
        fprintf(stderr, "FMOD error! (%llu) %s\n", result_id, info);
    }
    return result;
}

static float _audio_get_volume(ng_string_t name) {
    char vca_path[256] = "vca:/";
    if (name.size > 0) {
        snprintf(vca_path, sizeof(vca_path), "vca:/%.*s", (int)name.size, name.data);
    }

    FMOD_STUDIO_VCA* vca = NULL;
    FMOD_RESULT result = FMOD_Studio_System_GetVCA(state->audio.studio_system, vca_path, &vca);

    if (FMOD_ERROR(result, NULL) || vca == NULL) {
        return 0.0f;
    }

    float volume = 0.0f;
    FMOD_Studio_VCA_GetVolume(vca, &volume, NULL);

    return volume;
}

static float audio_get_volume(ng_string_t bus) {
    float result = _audio_get_volume(bus);
    if (bus.size) {
        if (str_cequals(bus, BUS_MUSIC)) {
            result /= 0.45f;
        }
        else if (str_cequals(bus, BUS_VOICE)) {
            result *= 0.5f;
        }
    }

    return result;
}

static ng_string_t audio_find_event_name(uint32_t event_id) {
    event_id_map_item* item = ng_hmgetp_null(state->audio.event_id_map, event_id);
    if (item) {
        return item->value;
    }
    return (ng_string_t){0};
}

static FMOD_RESULT _audio_event_callback(FMOD_STUDIO_EVENT_CALLBACK_TYPE type, FMOD_STUDIO_EVENTINSTANCE* event, void* parameters) {
    os_mutex_lock(&state->audio.callback_mutex);

    void* user_data = NULL;
    FMOD_Studio_EventInstance_GetUserData(event, &user_data);

    uint32_t sid = (uint32_t)(uintptr_t)(user_data);
    if (sid != 0) {
        ng_hmdel(state->audio.active_event_instance_map, sid);
    }

    os_mutex_unlock(&state->audio.callback_mutex);
    return FMOD_OK;
}

static FMOD_STUDIO_EVENTDESCRIPTION* _audio_get_fmod_event(uint32_t event_id) {
    event_cached_event_map_item* item = ng_hmgetp_null(state->audio.event_cached_event_map, event_id);
    if (item) {
        return item->value;
    }

    ng_string_t event_name_obj = audio_find_event_name(event_id);
    if (event_name_obj.size == 0) {
        fprintf(stderr, "SoundFMOD can't find event %d\n", event_id);
        return NULL;
    }

    char c_event_name[256];
    snprintf(c_event_name, sizeof(c_event_name), "%.*s", (int)event_name_obj.size, event_name_obj.data);

    FMOD_STUDIO_EVENTDESCRIPTION* event_desc = NULL;
    
    if (FMOD_Studio_System_GetEvent(state->audio.studio_system, c_event_name, &event_desc) == FMOD_OK) {
        FMOD_Studio_EventDescription_SetCallback(event_desc, _audio_event_callback, 0x22);

        event_cached_event_map_item* cached_event = ng_hmgetp_null(state->audio.event_cached_event_map, event_id);
        if (!cached_event) {
            ng_hmput(state->audio.event_cached_event_map, event_id, event_desc);
        } else {
            cached_event->value = event_desc;
        }
        return event_desc;
    }

    return NULL;
}

static uint32_t _audio_track_event_instance(FMOD_STUDIO_EVENTINSTANCE* event_instance) {
    uint32_t current_id = state->audio_instance_id.next_id;
    uint32_t next_id = current_id + 1;

    if (next_id > state->audio_instance_id.end) {
        next_id = state->audio_instance_id.start;
    }
    state->audio_instance_id.next_id = next_id;

    FMOD_Studio_EventInstance_SetUserData(event_instance, (void*)(uintptr_t)(current_id));
    {
        os_mutex_lock(&state->audio.callback_mutex);
        ng_hmput(state->audio.active_event_instance_map, current_id, event_instance);
        os_mutex_unlock(&state->audio.callback_mutex);
    }

    return current_id;
}

static FMOD_STUDIO_EVENTINSTANCE* _audio_get_fmod_instance(uint32_t instance_id) {
    os_mutex_lock(&state->audio.callback_mutex);

    active_event_id_map_item* item = ng_hmgetp_null(state->audio.active_event_instance_map, instance_id);
    if (item) {
        FMOD_STUDIO_EVENTINSTANCE* instance = item->value;
        os_mutex_unlock(&state->audio.callback_mutex);
        return instance;
    }
    
    os_mutex_unlock(&state->audio.callback_mutex);
    return NULL;
}

static uint8_t audio_is_event_playing(uint32_t sid) {
    FMOD_STUDIO_EVENTINSTANCE* instance = _audio_get_fmod_instance(sid);
    return instance != 0;
}

static void _audio_cleanup_local_sounds(uint32_t threshold) {
    uint32_t count = ng_arrlen(state->audio.local_sounds);
    if (count > threshold) {
        for (uint32_t i = 0; i < count; i++) {
            uint32_t sid = state->audio.local_sounds[i];
            if(!audio_is_event_playing(sid)) {
                ng_arrdel(state->audio.local_sounds, i);
                count--;
            }
        }
    }
}

static void _audio_add_local_sound(uint32_t sid) {
    _audio_cleanup_local_sounds(64);
    ng_arrpush(state->audio.local_sounds, sid);
}

static uint32_t audio_play_event_at(uint32_t event_id, float x, float y, float z, int32_t global) {
    if (event_id == 0) {
        return 0;
    }

    FMOD_STUDIO_EVENTDESCRIPTION* event_desc = _audio_get_fmod_event(event_id);
    if (!event_desc) {
        return 0;
    }

    FMOD_STUDIO_EVENTINSTANCE* event_instance = NULL;
    if (FMOD_ERROR(FMOD_Studio_EventDescription_CreateInstance(event_desc, &event_instance), NULL)) {
        return 0;
    }

    int32_t is_3d = 0;
    FMOD_Studio_EventDescription_Is3D(event_desc, &is_3d);

    if (is_3d) {
        FMOD_3D_ATTRIBUTES attributes;
        memset(&attributes, 0, sizeof(FMOD_3D_ATTRIBUTES));

        attributes.position.x = x;
        attributes.position.y = y;
        attributes.position.z = z;

        attributes.forward.z = 1.0f;
        attributes.up.y = 1.0f;

        FMOD_ERROR(FMOD_Studio_EventInstance_Set3DAttributes(event_instance, &attributes), NULL);
    }

    if (FMOD_ERROR(FMOD_Studio_EventInstance_Start(event_instance), NULL)) {
        return 0;
    }

    if (FMOD_ERROR(FMOD_Studio_EventInstance_Release(event_instance), NULL)) {
        return 0;
    }

    uint32_t sid = _audio_track_event_instance(event_instance);
    if (!global) {
        _audio_add_local_sound(sid);
    }

    return sid;
}

static FMOD_RESULT _audio_programmer_sound_callback(uint32_t type, FMOD_STUDIO_EVENTINSTANCE* eventInstance, void* parameters) {
    intptr_t instanceKey = 0;
    FMOD_Studio_EventInstance_GetUserData(eventInstance, (void**)&instanceKey);

    FMOD_RESULT result = FMOD_OK;
    const char* dialogueString = NULL;
    char c_dialogue_str[256];

    {
        os_mutex_lock(&state->audio.callback_mutex);
        programmer_sound_map_item_t* soundIt = ng_hmgetp_null(state->audio.programmer_sound_map, instanceKey);
        if (soundIt) {
            snprintf(c_dialogue_str, sizeof(c_dialogue_str), "%.*s", (int)soundIt->value.size, soundIt->value.data);
            dialogueString = c_dialogue_str;
        }
        os_mutex_unlock(&state->audio.callback_mutex);
    }

    if (type == FMOD_STUDIO_EVENT_CALLBACK_CREATE_PROGRAMMER_SOUND) {
        FMOD_STUDIO_PROGRAMMER_SOUND_PROPERTIES* createParams = (FMOD_STUDIO_PROGRAMMER_SOUND_PROPERTIES*)parameters;
        const char* soundKey = dialogueString ? dialogueString : NULL;

        FMOD_STUDIO_SOUND_INFO soundInfo;
        FMOD_RESULT infoResult = FMOD_Studio_System_GetSoundInfo(state->audio.system, soundKey, &soundInfo);

        if (infoResult == FMOD_OK) {
            FMOD_MODE mode = soundInfo.mode | FMOD_NONBLOCKING | FMOD_CREATECOMPRESSEDSAMPLE | FMOD_LOOP_NORMAL;
            FMOD_SOUND* sound = NULL;

            const bool stream_sounds = 1; // TODO: Determine if the sound should be streamed or loaded into memory based on your requirements
            if (!stream_sounds) {
                FMOD_System_CreateSound(state->audio.system, soundInfo.name_or_data, mode, &soundInfo.exinfo, &sound);
            } else {
                FMOD_System_CreateStream(state->audio.system, soundInfo.name_or_data, mode, &soundInfo.exinfo, &sound);
            }

            createParams->sound = sound;
            createParams->subsoundIndex = soundInfo.subsoundindex;
        } else {
            os_mutex_lock(&state->audio.callback_mutex);
            ng_hmdel(state->audio.active_event_instance_map, instanceKey);
            ng_hmdel(state->audio.programmer_sound_map, instanceKey);
            os_mutex_unlock(&state->audio.callback_mutex);

            result = FMOD_ERR_EVENT_NOTFOUND;
        }
    } else if (type == FMOD_STUDIO_EVENT_CALLBACK_DESTROY_PROGRAMMER_SOUND) {
        FMOD_STUDIO_PROGRAMMER_SOUND_PROPERTIES* destroyParams = (FMOD_STUDIO_PROGRAMMER_SOUND_PROPERTIES*)parameters;

        {
            os_mutex_lock(&state->audio.callback_mutex);
            ng_hmdel(state->audio.active_event_instance_map, instanceKey);
            ng_hmdel(state->audio.programmer_sound_map, instanceKey);
            os_mutex_unlock(&state->audio.callback_mutex);
        }

        if (destroyParams->sound) {
            FMOD_Sound_Release(destroyParams->sound);
        }
    }

    return result;
}

static uint32_t audio_play_talkie(int32_t slot, ng_string_t talkie_id) {
    if (slot > 6) return 0;

    char c_talk[256];
    snprintf(c_talk, sizeof(c_talk), "%.*s", (int)talkie_id.size, talkie_id.data);
    uint32_t next_id = state->audio_instance_id.next_id++;

    char eventPath[256];
    snprintf(eventPath, sizeof(eventPath), "event:/vo%d", slot);

    FMOD_STUDIO_SOUND_INFO soundInfo;
    FMOD_STUDIO_EVENTDESCRIPTION* eventDesc = NULL;
    FMOD_STUDIO_EVENTINSTANCE* eventInst = NULL;

    bool success = false;

    if (FMOD_Studio_System_GetSoundInfo(state->audio.studio_system, c_talk, &soundInfo) == FMOD_OK &&
        FMOD_Studio_System_GetEvent(state->audio.studio_system, eventPath, &eventDesc) == FMOD_OK &&
        FMOD_Studio_EventDescription_SetCallback(eventDesc, _audio_programmer_sound_callback, FMOD_STUDIO_EVENT_CALLBACK_CREATE_PROGRAMMER_SOUND | FMOD_STUDIO_EVENT_CALLBACK_DESTROY_PROGRAMMER_SOUND) == FMOD_OK &&
        FMOD_Studio_EventDescription_CreateInstance(eventDesc, &eventInst) == FMOD_OK &&
        FMOD_Studio_EventInstance_SetUserData(eventInst, (void*)(uintptr_t)(next_id)) == FMOD_OK &&
        FMOD_Studio_EventInstance_Start(eventInst) == FMOD_OK &&
        FMOD_Studio_EventInstance_Release(eventInst) == FMOD_OK) {
        success = true;
    }

    if (success) {
        {
            os_mutex_lock(&state->audio.callback_mutex);
            ng_hmput(state->audio.active_event_instance_map, next_id, eventInst);
            ng_hmput(state->audio.programmer_sound_map, next_id, talkie_id);
            os_mutex_unlock(&state->audio.callback_mutex);
        }

        _audio_add_local_sound(next_id);
    }

    return success ? next_id : 0;
}

static uint32_t audio_play_talkie_event_at(int32_t slot, ng_string_t talkie_id, float x, float y, float z) {
    if(slot > 6) return 0;
    
    uint32_t instance_id = state->audio_instance_id.next_id++;
    char event_path[128];
    snprintf(event_path, sizeof(event_path), "event:/vo%d_spatialized", slot);

    FMOD_STUDIO_EVENTDESCRIPTION* event_desc = NULL;
    FMOD_STUDIO_EVENTINSTANCE* event_inst = NULL;
    void* sound_info = NULL;
    if (FMOD_Studio_System_GetSoundInfo(state->audio.studio_system, event_path, &sound_info) != 0) {
        instance_id = 0;
    } 
    else if (!FMOD_SUCCESS(FMOD_Studio_System_GetEvent(state->audio.studio_system, event_path, &event_desc))) {
        instance_id = 0;
    } 
    else if (!FMOD_SUCCESS(FMOD_Studio_EventDescription_SetCallback(event_desc, _audio_programmer_sound_callback, 0x180))) {
        instance_id = 0;
    } 
    else if (!FMOD_SUCCESS(FMOD_Studio_EventDescription_CreateInstance(event_desc, &event_inst))) {
        instance_id = 0;
    } 
    else if (!FMOD_SUCCESS(FMOD_Studio_EventInstance_SetUserData(event_inst, (void*)(uintptr_t)instance_id))) {
        instance_id = 0;
    } 
    else if (!FMOD_SUCCESS(FMOD_Studio_EventInstance_Start(event_inst))) {
        instance_id = 0;
    } 
    else if (!FMOD_SUCCESS(FMOD_Studio_EventInstance_Release(event_inst))) {
        instance_id = 0;
    } else {
        int32_t is_3d = 0;
        FMOD_Studio_EventDescription_Is3D(event_desc, &is_3d);

        if (is_3d) {
            FMOD_3D_ATTRIBUTES attributes;
            memset(&attributes, 0, sizeof(FMOD_3D_ATTRIBUTES));
            
            attributes.position.x = x;
            attributes.position.y = y;
            attributes.position.z = z;

            attributes.forward.z = 1.0f;
            attributes.up.y      = 1.0f;

            FMOD_Studio_EventInstance_Set3DAttributes(event_inst, &attributes);
        }

        os_mutex_lock(&state->audio.callback_mutex);
        uint32_t key_id = (uint32_t)instance_id;
        ng_hmput(state->audio.active_event_instance_map, key_id, event_inst);
        ng_hmput(state->audio.programmer_sound_map, key_id, talkie_id);
        os_mutex_unlock(&state->audio.callback_mutex);

        _audio_add_local_sound(instance_id);
    }
    return instance_id;
}

static int audio_set_parameter_value_string(uint32_t instance_uid, ng_string_t name, ng_string_t label, bool silent) {
    int status;
    char c_name[128];
    strncpy(c_name, (char*)name.data, name.size);
    c_name[name.size] = '\0';
    char c_label[128];
    strncpy(c_label, (char*)label.data, label.size);
    c_label[label.size] = '\0';
    if (instance_uid == -1) {
        FMOD_RESULT res = FMOD_Studio_System_SetParameterByNameWithLabel(state->audio.studio_system, c_name, c_label, false);

        if (res == FMOD_OK) {
            status = 0; 
        } else if (silent) {
            status = 1;
        } else {
            fprintf(stderr, "Unknown global param %s:%s", c_name, c_label);
            status = 1;
        }
        return status;
    }

    if (instance_uid == 0 || !name.size) {
        status = 0;
        return status;
    }

    FMOD_STUDIO_EVENTINSTANCE* instance = _audio_get_fmod_instance(instance_uid);
    if (FMOD_Studio_EventInstance_SetParameterByNameWithLabel(instance, c_name, c_label, false) == FMOD_OK) {
        status = 0;
    } 
    else if (FMOD_Studio_System_SetParameterByNameWithLabel(state->audio.studio_system, c_name, c_label, false) == FMOD_OK) {
        status = 0;
    } 
    else if (silent) {
        status = 1;
    } 
    else {
        fprintf(stderr, "Unknown param %s:%s", c_name, c_label);
        status = 1;
    }

    return status;
}

static int audio_set_parameter_value_float(uint32_t instance_uid, ng_string_t name, float value, bool silent) {
    char buf[128];
    strncpy(buf, (char*)name.data, name.size);
    buf[name.size] = '\0';
    int status;
    if (instance_uid == -1) {
        FMOD_RESULT res = FMOD_Studio_System_SetParameterByName(state->audio.studio_system, buf, value, false);

        if (res == FMOD_OK) {
            status = 0; 
        } else if (silent) {
            status = 1;
        } else {
            fprintf(stderr, "Unknown global param %s:%f", buf, value);
            status = 1;
        }
        return status;
    }

    if (instance_uid == 0 || !name.size) {
        status = 0;
        return status;
    }

    FMOD_STUDIO_EVENTINSTANCE* instance = _audio_get_fmod_instance(instance_uid);
    if (FMOD_Studio_EventInstance_SetParameterByName(instance, buf, value, false) == FMOD_OK) {
        status = 0;
    } 
    else if (FMOD_Studio_System_SetParameterByName(state->audio.studio_system, buf, value, false) == FMOD_OK) {
        status = 0;
    } 
    else if (silent) {
        status = 1;
    } 
    else {
        fprintf(stderr, "Unknown param %s:%f", buf, value);
        status = 1;
    }

    return status;
}

static uint8_t audio_get_mute(void) {
    return state->audio.volume_mute;
}

static void _audio_set_mute(const char* name, uint8_t mute) {
    char bus_path[256];
    
    if (name != NULL) {
        snprintf(bus_path, sizeof(bus_path), "bus:/%s", name);
    } else {
        snprintf(bus_path, sizeof(bus_path), "bus:/");
    }

    FMOD_STUDIO_BUS* bus = NULL;
    FMOD_RESULT result = FMOD_Studio_System_GetBus(state->audio.studio_system, bus_path, &bus);

    if (result == FMOD_OK && bus != NULL) {
        FMOD_Studio_Bus_SetMute(bus, (FMOD_BOOL)mute);
    }
}

static void audio_set_mute(uint8_t mute) {
    state->audio.volume_mute = mute;
    ng_dict_set(state->arena, ng_dict(state->default_prefs.data), NG_STRING("volume_muted"), ng_integer(mute));
    _audio_set_mute("master", mute);
    return _audio_set_mute("paused", mute);

}

static void audio_stop_all_local_sounds(void) {
    uint32_t count = ng_arrlen(state->audio.local_sounds);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t sid = state->audio.local_sounds[i];
        audio_stop_event(sid);
    }
    ng_arrfree(state->audio.local_sounds);
}

static float audio_set_volume(ng_string_t name, float volume) {
    char vca_path[256];

    if (name.size > 0) {
        snprintf(vca_path, sizeof(vca_path), "vca:/%.*s", (int)name.size, name.data);
    } else {
        snprintf(vca_path, sizeof(vca_path), "vca:/");
    }

    FMOD_STUDIO_VCA* vca = NULL;
    FMOD_RESULT result = FMOD_Studio_System_GetVCA(state->audio.studio_system, vca_path, &vca);

    if (result == FMOD_OK && vca != NULL) {
        result = FMOD_Studio_VCA_SetVolume(vca, volume);
    }

    return volume;
}

static void audio_set_bus_volume(ng_string_t bus, float volume) {
    ng_string_t pref_key = str_format(state->arena, "volume_%.*s", (int)bus.size, bus.data);
    ng_dict_set(state->arena, ng_dict(state->default_prefs.data), pref_key, ng_float(volume));
    float bus_volume = volume;

    if (bus.size == 0) {
        audio_set_volume(NG_STR_EMPTY(), bus_volume);
        return;
    }

    bool is_music_bus = str_cequals(bus, BUS_MUSIC);
    if (is_music_bus) {
        bus_volume *= 0.45f;
    }

    float target_volume = bus_volume;
    if (str_cequals(bus, BUS_VOICE)) {
        target_volume = bus_volume * 2.0f;
    }

    float applied_volume = audio_set_volume(bus, target_volume);
    if (is_music_bus) {
        audio_set_volume(NG_STRING("paused"), applied_volume);
    }
}

static void audio_update(void) {
    FMOD_Studio_System_Update(state->audio.studio_system);
}

static void audio_flush_sample_loading(void) {
    FMOD_Studio_System_FlushSampleLoading(state->audio.studio_system);
}

static void audio_pause_all_sounds(ng_string_t group_name, uint8_t pause_state) {
    char bus_path[256];

    if (group_name.size > 0) {
        snprintf(bus_path, sizeof(bus_path), "bus:/%.*s", (int)group_name.size, group_name.data);
    } else {
        snprintf(bus_path, sizeof(bus_path), "bus:/");
    }

    FMOD_STUDIO_BUS* bus = NULL;
    FMOD_RESULT result = FMOD_Studio_System_GetBus(state->audio.studio_system, bus_path, &bus);

    if (result == FMOD_OK && bus != NULL) {
        FMOD_Studio_Bus_SetPaused(bus, (FMOD_BOOL)pause_state);
    }
}

static void audio_stop_all_sounds(ng_string_t bus_name, uint8_t fadeout) {
    if (bus_name.size > 0 && str_cequals(bus_name, "master")) {
        bus_name.size = 0;
        bus_name.data = NULL;
    }

    char full_bus_path[256] = "bus:/";
    if (bus_name.size > 0) {
        memcpy(full_bus_path + strlen(full_bus_path), bus_name.data, bus_name.size);
        full_bus_path[strlen(full_bus_path)] = '\0';
    }

    FMOD_STUDIO_BUS* bus = NULL;
    if (FMOD_Studio_System_GetBus(state->audio.studio_system, full_bus_path, &bus) == FMOD_OK) {
        FMOD_STUDIO_STOP_MODE stop_mode = (fadeout != 0) ? FMOD_STUDIO_STOP_ALLOWFADEOUT 
                                                          : FMOD_STUDIO_STOP_IMMEDIATE;
        
        FMOD_Studio_Bus_StopAllEvents(bus, stop_mode);
    }

    os_mutex_lock(&state->audio.callback_mutex);
    ng_arrfree(state->audio.local_sounds);
    ng_hmfree(state->audio.active_event_instance_map);
    ng_hmfree(state->audio.programmer_sound_map);
    os_mutex_unlock(&state->audio.callback_mutex);
}

static void audio_update_position(uint32_t instance_id, float x, float y, float z) {
    FMOD_STUDIO_EVENTINSTANCE* instance = _audio_get_fmod_instance(instance_id);
    if (instance) {
        FMOD_3D_ATTRIBUTES attributes;
        memset(&attributes, 0, sizeof(FMOD_3D_ATTRIBUTES));

        attributes.position.x = x;
        attributes.position.y = y;
        attributes.position.z = z;

        attributes.velocity.x = 0.0f;
        attributes.velocity.y = 0.0f;
        attributes.velocity.z = 0.0f;

        attributes.forward.x = 0.0f;
        attributes.forward.y = 0.0f;
        attributes.forward.z = 1.0f;

        attributes.up.x = 0.0f;
        attributes.up.y = 1.0f;
        attributes.up.z = 0.0f;

        FMOD_Studio_EventInstance_Set3DAttributes(instance, &attributes);
    }
}

static uint32_t audio_play_event_with_volume(uint32_t id, float volume, uint8_t is_global) {
    FMOD_STUDIO_EVENTDESCRIPTION* eventDesc = _audio_get_fmod_event(id);
    if (!eventDesc) {
        ng_string_t event_name = audio_find_event_name(id);
        fprintf(stderr, "Can't load FMOD event %.*s\n", (int)event_name.size, event_name.data);
        return 0;
    }

    FMOD_STUDIO_EVENTINSTANCE* eventInstance = NULL;
    FMOD_RESULT result = FMOD_Studio_EventDescription_CreateInstance(eventDesc, &eventInstance);

    if (FMOD_ERROR(result, NULL) != 0) {
        return 0;
    }

    if (volume != -1.0f) {
        FMOD_Studio_EventInstance_SetVolume(eventInstance, volume);
    }

    bool startSuccess   = (FMOD_ERROR(FMOD_Studio_EventInstance_Start(eventInstance), NULL) == 0);
    bool releaseSuccess = (FMOD_ERROR(FMOD_Studio_EventInstance_Release(eventInstance), NULL) == 0);

    if (startSuccess && releaseSuccess) {
        int32_t soundId = _audio_track_event_instance(eventInstance);

        if (!is_global) {
            _audio_add_local_sound(soundId);
        }

        return soundId;
    }

    return 0;
}

static uint32_t audio_play_event_by_id(uint32_t id, uint8_t is_global) {
    return audio_play_event_with_volume(id, -1.0f, is_global);
}

static void audio_set_listener_at(float x, float y, float z) {
    FMOD_3D_ATTRIBUTES attributes = { 0 };
    attributes.position.x = x;
    attributes.position.y = y;
    attributes.position.z = z;
    attributes.forward.x = 0.0f;
    attributes.forward.y = 0.0f;
    attributes.forward.z = 1.0f;
    attributes.up.x = 0.0f;
    attributes.up.y = 1.0f;
    attributes.up.z = 0.0f;
    FMOD_Studio_System_SetListenerAttributes(state->audio.system, 0, &attributes, 0);
}
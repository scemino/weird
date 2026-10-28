static void settings_init_once(void) {
    ng_settings_t* this = &state->settings;
    ng_dictionary_t* defaultPrefs = ng_dict(state->default_prefs.data);
    this->TIME_SCALE = 1.0f;
    this->PRELOADING = ng_dict_int_or(defaultPrefs, NG_STRING("preloading"), true);
    this->INPUT_ON_DELAY = ng_dict_int_or(defaultPrefs, NG_STRING("debugInputOnDelay"), 2);

    // 0x41200000 represents 10.0f in IEEE-754 floating point format
    this->CONTROLLER_SPEED = ng_dict_point_or(defaultPrefs, NG_STRING("controllerSpeed"), (ng_point_t){10.0f, 10.0f});
    this->TOUCH_SCALE_UP = ng_dict_float_or(defaultPrefs, NG_STRING("debugTouchScaleUp"), 1.0f);
    this->TOUCH_SCALE_DOWN = ng_dict_float_or(defaultPrefs, NG_STRING("debugTouchScaleDown"), 2.0f);
    this->TOUCH_HIT_EPSILON = ng_dict_float_or(defaultPrefs, NG_STRING("touchHitEpsilon"), 15.0f);

    // Default pause delay is 600 frames/seconds, disabled when actively debugging
    //int32_t defaultPauseDelay = j_GGAmIBeingDebugged() ? 0 : 600;
    int32_t defaultPauseDelay = 600;
    this->PAUSE_WHEN_IDLE = ng_dict_int_or(defaultPrefs, NG_STRING("pauseWhenIdle"), defaultPauseDelay);

    this->GARBAGE_COLLECT_TIME = ng_dict_float_or(defaultPrefs, NG_STRING("garbageCollect"), 1800.0f);
    this->GARBAGE_COLLECT_LEVEL = ng_dict_float_or(defaultPrefs, NG_STRING("garbageCollectLevel"), 3.0f);
    this->ADHOCALYTICS = ng_dict_float_or(defaultPrefs, NG_STRING("adhocalytics"), 5.0f);
    this->FORCE_TOUCH = ng_dict_int_or(defaultPrefs, NG_STRING("forceTouch"), false);
    this->FORCE_CONTROLLER = ng_dict_int_or(defaultPrefs, NG_STRING("forceController"), false);
    this->DISABLE_CONTROLLER = !ng_dict_int_or(defaultPrefs, NG_STRING("disableController"), false);

    this->TOUCH_MOVED_SLOP = ng_dict_int_or(defaultPrefs, NG_STRING("touchMovedSlop"), 10);
    this->TOUCH_SWIPE_DISTANCE = ng_dict_int_or(defaultPrefs, NG_STRING("touchSwipeDistance"), 24);
    this->TOUCH_SWIPE_LATERAL_LIMIT = ng_dict_int_or(defaultPrefs, NG_STRING("touchSwipeLateralLimit"), 64);
    this->INPUT_MODE_CHANGE_DELAY = ng_dict_float_or(defaultPrefs, NG_STRING("inputModeChangeDelay"), 0.35f);

    // Walk speed configuration with min/max safety limits
    float walkSpeed = ng_dict_float_or(defaultPrefs, NG_STRING("walkSpeed"), 1.0f);
    this->WALK_SPEED = NG_CLAMP(walkSpeed, 0.1f, 1.0f);

    float fastWalkSpeed = ng_dict_float_or(defaultPrefs, NG_STRING("fastWalkSpeed"), 2.0f);
    this->FAST_WALK_SPEED = NG_CLAMP(fastWalkSpeed, 1.0f, 2.0f);

    this->RIGHT_CLICK_SKIPS_DIALOG = ng_dict_int_or(defaultPrefs, NG_STRING("rightClickSkipsDialog"), false);

    float cameraShake = ng_dict_float_or(defaultPrefs, NG_STRING("cameraShake"), 1.5f);
    this->CAMERA_SHAKE = NG_MIN(cameraShake, 1.5f);

    this->WHEEL_SPEED = ng_dict_float_or(defaultPrefs, NG_STRING("mouseWheelSpeed"), 5.0f);
    this->DISPLAY_WARNINGS = false;

    // Calculate dialogue safety margin vector (Y ratio is 25% of X)
    int32_t sayLineMargin = (int32_t)(ng_dict_float_or(defaultPrefs, NG_STRING("sayLineSafeMargin"), 50.0f));
    this->SAFE_SAYLINE_MARGIN.x = (float)sayLineMargin;
    this->SAFE_SAYLINE_MARGIN.y = ((float)sayLineMargin) * 0.25f;

    this->CURSOR_IN_SCREENSHOT = ng_dict_int_or(defaultPrefs, NG_STRING("cursorInScreenShot"), false);
    this->NO_ACHIEVEMENTS = ng_dict_int_or(defaultPrefs, NG_STRING("achievements"), false);
    this->SAYLINE_SKIP_DELAY = ng_dict_float_or(defaultPrefs, NG_STRING("sayLineSkipDelay"), 0.5f);
    this->SAFE_AREA_SIZE = ng_dict_float_or(defaultPrefs, NG_STRING("safeAreaSize"), 0.0f);
    this->SAFE_AREA_OFFSET = ng_dict_point_or(defaultPrefs, NG_STRING("safeAreaOffset"), (ng_point_t){0.0f, 0.0f});

    // Validate dialogue rendering mode bounds (allowed values: 1, 2, or 3)
    int32_t saylineMode = ng_dict_int_or(defaultPrefs, NG_STRING("saylineMode"), 2);
    this->SAYLINE_MODE = (saylineMode >= 1 && saylineMode <= 3) ? saylineMode : 2;

    this->SWIPE_TIME = ng_dict_float_or(defaultPrefs, NG_STRING("swipeTime"), 0.2f);
    this->LONG_HOLD_TIME = ng_dict_float_or(defaultPrefs, NG_STRING("longHoldTime"), 2.0f);
    this->INIT_STEAM = false;
    this->LOCAL_ACHIEVEMENTS = true;
    this->SHOW_ACHIEVEMENTS = ng_dict_int_or(defaultPrefs, NG_STRING("showAchievements"), true);

    // Mutual exclusion: forced touch overrides controller input
    if (this->FORCE_TOUCH)
    {
        this->FORCE_CONTROLLER = false;
    }

    this->RUN_NO_FOCUS = ng_dict_int_or(defaultPrefs, NG_STRING("runNoFocus"), 0); // GGAmIBeingDebugged()

    // Asset caching settings
    this->CACHE_SPRITE_TRANSITIONS = ng_dict_int_or(defaultPrefs, NG_STRING("cacheSpriteTransitions"), 5);
    this->CACHE_KEEP_GENERATIONS = ng_dict_int_or(defaultPrefs, NG_STRING("cacheGenerations"), 3);
    this->CACHE_KEEP_TIME = ng_dict_float_or(defaultPrefs, NG_STRING("cacheTime"), 0.0f);

    int32_t cacheVerbose = ng_dict_int_or(defaultPrefs, NG_STRING("cacheVerbose"), 0);
    this->CACHE_VERBOSE = cacheVerbose;
    //TODO: cache->_verbose = cacheVerbose;

    // Check secret debug activation code (0xBA2 / 2978)
    // bool isDebuggerMode = (this->DEBUGGER == 0xBA2);
    // this->DEBUGGER = isDebuggerMode;

    // if (isDebuggerMode)
    // {
    //     if (!this->DEBUG_CONSOLE)
    //     {
    //         this->DEBUG_CONSOLE = 2;
    //     }
    //     this->DEBUG_CAMERA = true;
    // }
    // else
    // {
    //     this->DEBUG_CONSOLE = 0;
    // }

    this->CAMERA_SPEED = 4.0f;
    this->DOUBLE_CLICK_TIME = ng_dict_float_or(defaultPrefs, NG_STRING("doubleClickTime"), 0.25f);

    // j_GGUserPrefs::remove(&defaultPrefs, NG_STRING("tester"));
    // j_GGUserPrefs::remove(&defaultPrefs, NG_STRING("debugJump"));
    // j_GGUserPrefs::remove(&defaultPrefs, NG_STRING("debugPickup"));
}

#define MAC 1
#define WIN 2
#define LINUX 3
#define XBOX 4
#define IOS 5
#define ANDROID 6
#define SWITCH 7
#define PS4 8
#define PS5 9

#define BUTTON_EVENT_ENTER 1
#define BUTTON_EVENT_LOITER 2
#define BUTTON_EVENT_LEAVE 0
#define BUTTON_EVENT_DOWN 3
#define BUTTON_EVENT_UP 4
#define BUTTON_EVENT_DRAG 5
#define BUTTON_EVENT_DRAG_CANCEL 6
#define BUTTON_EVENT_DROP 7

#define HOVER_ENTER 1
#define HOVER_LEAVE 2
#define HOVER_LOITER 3
#define BUTTON_MOUSE_LEFT 0x00000001
#define BUTTON_MOUSE_RIGHT 0x00000002
#define BUTTON_MOUSE_MIDDLE 0x00000004

static void app_apply_asset_scale(void);

static void app_state_init(void) {
	arena_t *arena = arena_init(MB(700)); // it has to be at least the size of the main state (+ arena header);
	state = ARENA_ALLOC(arena, app_state_t);
	if (!state) {
		fprintf(stderr, "Failed to allocate app state\n");
		exit(1);
	}
	state->arena = arena;
	state->temp_arena = arena_init(MB(1));
	state->compiler_arena = arena_init(MB(256));
	state->dialog_arenas[0] = arena_init(MB(4));
	state->dialog_arenas[1] = arena_init(MB(4));
	state->game.game_speed = 1.0f;
	// state->game.game_speed = 30.0f;
	state->game.language = NG_STRING("en");
	state->game.language_vo = NG_STRING("en");
	state->thread_id = (ng_id_t){0x2710, 0x7fffffff, 0x2710};
	state->sound_id = (ng_id_t){0x30d40, 0x7fffffff, 0x30d40};
	state->audio_instance_id = (ng_id_t){0x30d40, 0x7fffffff, 0x30d40};
	state->next_room_id = (ng_id_t){0x3d0900, 0x7fffffff, 0x3d0900};
	// trigger 0x6acfc0
	state->actor_id = (ng_id_t){0x4c4b40, 0x5b8d7f, 0x4c4b40};
	state->object_id = (ng_id_t){0x5b8d80, 0x7fffffff, 0x5b8d80};
	state->scene.device_scale = 1;
	state->scene.effective_max_aspect = backend_window_widthf() / backend_window_heightf();
	state->scene.virtual_screen_size = (ng_point_t){320, 240};
	state->scene.reference_screen_size = (ng_point_t){1280, 720};
	state->scene.device_aspect_ratio = (ng_point_t){16, 9};
	state->scene.window_size = (ng_point_t){backend_window_width(), backend_window_height()};
	state->scene.screen_frame = (ng_rect_t){0, 0, 320, 240};
	state->scene.safe_area_size = 1.0f;
	state->scene.min_aspect_ratio = 1.33333337f;
	state->scene.max_aspect_ratio = 16.f / 9.f;

	state->scene.camera_position = (ng_point_t){SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2};
	state->scene.camera_pos_dest = (ng_point_t){SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2};
	state->scene.camera_base_zoom = 1.0f;
	state->scene.camera_base_zoom_dest = 1.0f;
	state->scene.camera_zoom_motor.float_value = 1.0f;
	state->scene.camera_zoom_speed = 1.0f;

	state->wb_long_edge_length = 300.0f;
	state->wb_edge_sliding_limit = 50.0f;
	state->wb_edge_sliding_margin = 10.0f;
	state->wb_edge_sliding_deadzone = 5.0f;

	state->scene.lighting.midtone_color[0] = 1.0f;
	state->scene.lighting.midtone_color[1] = 1.0f;
	state->scene.lighting.midtone_color[2] = 1.0f;
	state->scene.lighting.midtone_color[3] = 1.0f;
	state->scene.lighting.dynamic_factor[0] = 1.0f;
	state->scene.lighting.dynamic_factor[1] = 1.0f;
	state->scene.lighting.dynamic_factor[2] = 1.0f;
	state->scene.lighting.dynamic_factor[3] = 1.0f;
	state->scene.lighting.highlight_intensity = 1.0f;
	state->scene.lighting.highlight_power = 4.0f;

	state->cached_render_quality = -1;
	state->default_prefs.name = NG_STRING("Prefs.json");
	state->private_prefs.name = NG_STRING("Save.dat");

	PHASE("app_state_init", {
		state->first_dict = ng_dictionary(arena);
		state->temp_first_dict = ng_dictionary(arena);
		state->vm.root_table = ng_dictionary(arena);
		state->achievements.defines = ng_dictionary(state->arena);
		state->dialog.is_done = 1;

		os_mutex_init(&state->audio.callback_mutex);
	});

	arena_t *audio_arena = arena_init(MB(1));
	state->audio.arena = audio_arena;
}

static void app_quit_now(void) {
	backend_quit();
}

static void app_button_event(ng_button_t *btn, int event, ng_point_t pos) {
	dink_func_closure_t *closure = ng_func(btn->code);
	if (!closure) {
		return;
	}
	dink_thread_t *thread = vm_new_thread();
	vm_push(thread, btn->id);
	vm_push(thread, ng_integer(event));
	vm_push(thread, ng_point(pos.x, pos.y));
	vm_push(thread, ng_integer(0));
	int32_t status = vm_call_closure(thread, ng_null(), closure, 4, 0);
	vm_thread_release(thread, status);
}

static int app_update_button_hover(void) {
	ng_point_t pos = state->cursor.pos;
	ng_button_t *hb = scene_find_button_at(pos, 0.0f);
	ng_button_t *last = state->hover_button;
	if (last && last->deleted)
		last = NULL;

	if (!hb) {
		if (last)
			app_button_event(last, BUTTON_EVENT_LEAVE, pos);
		state->hover_button = NULL;
		return 0;
	}
	if (hb == last) {
		app_button_event(hb, BUTTON_EVENT_LOITER, pos);
		return 1;
	}
	if (last)
		app_button_event(last, BUTTON_EVENT_LEAVE, pos);
	if (!state->down_button || hb == state->down_button) {
		app_button_event(hb, BUTTON_EVENT_ENTER, pos);
		state->hover_button = hb;
	}
	return 1;
}

static void app_update_hover(void) {
	if (state->scene.drag_button_id)
		return;

	ng_point_t pos = state->cursor.pos;
	state->hover_image = scene_find_image_at(pos);

	ng_room_t *room = state->scene.room;
	if (room) {
		ng_point_t room_pos = screen_to_room(pos, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE | CAM_OPT_SHAKE);
		entity_t *e = room_find_actor_at(room, room_pos, state->scene.actor, 0, 0.0f);
		if (!e) {
			e = find_object_at(room_pos);
		}
		if (state->hover_entity != e) {
			if (state->hover_entity) {
				// mouse leave
				vm_call_root_func(NG_STRING("_hoverObject"),
								  ng_integer(HOVER_LEAVE),
								  state->hover_entity->table,
								  ng_point(room_pos.x, room_pos.y));
			}
			if (e) {
				// mouse enter
				vm_call_root_func(NG_STRING("_hoverObject"),
								  ng_integer(HOVER_ENTER),
								  e->table,
								  ng_point(room_pos.x, room_pos.y));
			}
		} else if (e) {
			vm_call_root_func(NG_STRING("_hoverObject"),
							  ng_integer(HOVER_LOITER),
							  e->table,
							  ng_point(room_pos.x, room_pos.y));
		}
		state->hover_entity = e;
	}
}

static void _app_init_consts(void) {
	// to replace defines.dinky
	ng_value_t root_table = state->vm.root_table;
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GUYBRUSH_TALK_COLOR"), ng_integer(0xFFCC00));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GUYBRUSH_YACK_COLOR1"), ng_integer(0xFFCC00));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GUYBRUSH_YACK_COLOR2"), ng_integer(0xFFFF00));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ELAINE_TALK_COLOR"), ng_integer(0xbd7df6));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BOYBRUSH_TALK_COLOR"), ng_integer(0xFF8a00));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BOYBRUSH_YACK_COLOR1"), ng_integer(0xFF8a00));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BOYBRUSH_YACK_COLOR2"), ng_integer(0xFFAA46));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GULLET_TALK_COLOR"), ng_integer(0xEE31AA));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GULLET_YACK_COLOR1"), ng_integer(0xEE31AA));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GULLET_YACK_COLOR2"), ng_integer(0xEA66BA));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BLOCKING_TALK_COLOR"), ng_integer(0xFFFFFF));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LECHUCK_TALK_COLOR"), ng_integer(0xec253c));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("JANITOR_TALK_COLOR"), ng_integer(0xEE31AA));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TOOTHROT_TALK_COLOR"), ng_integer(0xb8d8e0));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCENE_DIVING"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCENE_DIGGING"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCENE_MOM"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCENE_HERMAN"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCENE_MONKEY"), ng_integer(5));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMENAME_LIMES"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMENAME_SABER_FRUIT"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMENAME_DEATH_GLOBES"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMENAME_FANG_BERRIES"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMENAME_RAZOR_BOMBS"), ng_integer(4));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMEBENEFIT_FLYING"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMEBENEFIT_STRENGTH"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMEBENEFIT_CHARM"), ng_integer(3));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMESLOGAN_PLUNDER"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMESLOGAN_PLANK"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMESLOGAN_BITE"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LIMESLOGAN_GOMORE"), ng_integer(4));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("JOKE_HORNS"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("JOKE_BERNIE"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("JOKE_PITCHFORK"), ng_integer(3));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GOVT_COLLECTIVE"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GOVT_ANARCHY"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GOVT_QUEENS"), ng_integer(3));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("WORMS_SQUIRMS"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("WORMS_GERMS"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("WORMS_WORDS"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("WORMS_PACHYDERMS"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("WORMS_SEPTICEMIA"), ng_integer(5));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GROWS_MAGGOTS"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GROWS_ROSES"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GROWS_EARWAX"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GROWS_RESENTMENT"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GROWS_ROCKS"), ng_integer(5));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BLACK_CRACKED"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BLACK_SNACK"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BLACK_YAK"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BLACK_FANATIC"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BLACK_ORANGE"), ng_integer(5));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GULLET_EXPLAIN_YOU"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GULLET_EXPLAIN_TWIN"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GULLET_EXPLAIN_SPECTRE"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GULLET_EXPLAIN_GUYBRUSH"), ng_integer(4));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_TODO"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_HINTS"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_MAPS"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_5_KEYS"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_KEYS"), ng_integer(5));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_MONOCLES"), ng_integer(6));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_FLAGS"), ng_integer(7));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_GENERAL"), ng_integer(10));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TEXT_SIZE_SMALL"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TEXT_SIZE_NORMAL"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TEXT_SIZE_LARGE"), ng_integer(3));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DEFAULT_PREVIOUSLY_ON"), ng_integer(3));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("FAST_CU_ZOOM"), ng_integer(0x00000001));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("CURRENT_ZOOM"), ng_integer(-1234567));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_HIGHLIGHT_YELLOW"), ng_integer(0xfff3b51d));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_CONFIRMATIONS"), ng_integer(60));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_SYSTEM_UI"), ng_integer(50));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_ACHIEVEMENTS"), ng_integer(45));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_LAST_SAYLINE"), ng_integer(40));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_HUD_UI"), ng_integer(35));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_GAME_UI"), ng_integer(30));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_YACK"), ng_integer(20));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_YACK_BACKING"), ng_integer(19));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_SAYLINE"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_HOVER"), ng_integer(-10));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_INVENTORY"), ng_integer(-20));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_GEAR_UI"), ng_integer(-30));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SORT_GAME"), ng_integer(-40));

	// cmp_const_dict_add_bool(NG_STRING("true"), 1);
	// cmp_const_dict_add_bool(NG_STRING("false"), 0);
	// cmp_const_dict_add_bool(NG_STRING("YES"), 1);
	// cmp_const_dict_add_bool(NG_STRING("NO"), 0);
	// cmp_const_dict_add_bool(NG_STRING("yes"), 1);
	// cmp_const_dict_add_bool(NG_STRING("no"), 0);
	// cmp_const_dict_add_bool(NG_STRING("TRUE"), 1);
	// cmp_const_dict_add_bool(NG_STRING("FALSE"), 0);
	// cmp_const_dict_add_bool(NG_STRING("AYE"), 1);
	// cmp_const_dict_add_bool(NG_STRING("NAY"), 0);

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("true"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("false"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("YES"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("NO"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("yes"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("no"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TRUE"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("FALSE"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("AYE"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("NAY"), ng_integer(0));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ABORT"), ng_integer(1));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MIN_USE_DIST"), ng_integer(175));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MIN_TALK_DIST"), ng_integer(175));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("REACH_LOW"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("REACH_MED"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("REACH_HIGH"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("REACH_MED_HIGH"), ng_integer(4));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_NONE"), ng_integer(0x00000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_BLACK"), ng_integer(0xFF000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_WHITE"), ng_integer(0xFFFFFFFF));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_RED"), ng_integer(0xFFFF0000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_BROWN"), ng_integer(0xFF805000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_GREEN"), ng_integer(0xFF00FF00));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_BLUE"), ng_integer(0xFF0000FF));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_YELLOW"), ng_integer(0xFFFFFF00));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_CYAN"), ng_integer(0xFF00FFFF));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_PURPLE"), ng_integer(0xFFFF00FF));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_LIGHTGRAY"), ng_integer(0xFFB0B0B0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_GRAY"), ng_integer(0xFF808080));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_ORANGE"), ng_integer(0xFFFF8000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_LIGHTPURPLE"), ng_integer(0xFFFF80FF));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_DARKRED"), ng_integer(0xFF040000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_DARKGREEN"), ng_integer(0xFF004000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_LIGHTGREEN"), ng_integer(0xFF80FF80));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_DARKBLUE"), ng_integer(0xFF000040));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("COLOR_DARKGRAY"), ng_integer(0xFF404040));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("EXIT_BUTTON_COLOR"), ng_integer(0xFFFFFF));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("EXIT_BUTTON_HICOLOR"), ng_integer(0xDDDDDD));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MAC"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("WIN"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LINUX"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("XBOX"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("IOS"), ng_integer(5));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ANDROID"), ng_integer(6));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SWITCH"), ng_integer(7));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PS4"), ng_integer(8));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PS5"), ng_integer(9));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PAUSED_USER"), ng_integer(0x00000080));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PAUSED_LOST_FOCUS"), ng_integer(0x00000100));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PAUSED_IDLE"), ng_integer(0x00000200));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PAUSED_TO_CONTINUE"), ng_integer(0x00000400));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_ENTER"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_LOITER"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_LEAVE"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_DOWN"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_UP"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_DRAG"), ng_integer(5));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_DRAG_CANCEL"), ng_integer(6));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_EVENT_DROP"), ng_integer(7));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("REFRESH_HOVER"), ng_integer(0x00000001));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("CLEAR_HOVER"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("REFRESH_CURSOR"), ng_integer(0x00000004));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GLOBAL_SOUND"), ng_integer(0x00000001));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LOCAL_SOUND"), ng_integer(0x00000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("HOVER_ENTER"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("HOVER_LEAVE"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("HOVER_LOITER"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TRIGGER_OFF"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TRIGGER_ON"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TRIGGER_ENTER"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TRIGGER_LEAVE"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("OBJECT_ACTOR"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("OBJECT_OBJECT"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("OBJECT_PROP"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("OBJECT_TRIGGER"), ng_integer(5));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("OBJECT_SPOT"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("OBJECT_CODE"), ng_integer(6));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("OBJECT_EMITTER"), ng_integer(7));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOUSE"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("CONTROLLER"), ng_integer(2));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIRECTDRIVE"), ng_integer(3));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TOUCH"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ALL"), ng_integer(-1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_NONE"), ng_integer(0x00000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_RIGHT"), ng_integer(0x00000001));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_LEFT"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_FRONT"), ng_integer(0x00000004));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_BACK"), ng_integer(0x00000008));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_UP"), ng_integer(0x00000008));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_DOWN"), ng_integer(0x00000004));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DIR_FLIP"), ng_integer(0x00000010));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_SILENT"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_CHATTER"), ng_integer(0x00000004));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_OVERLAP"), ng_integer(0x00000008));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_CENTER"), ng_integer(0x00000010));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_LEFT"), ng_integer(0x00000020));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_RIGHT"), ng_integer(0x00000040));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_HIGH"), ng_integer(0x00000080));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_LOW"), ng_integer(0x00000100));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_DUCKED"), ng_integer(0x00000200));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_QUIET"), ng_integer(0x00002000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_HIDDEN"), ng_integer(0x00004000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_SPEECH"), ng_integer(0x00010000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_FORCETEXT"), ng_integer(0x00020000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SAYLINE_NOTEXT"), ng_integer(0x00040000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ATTACHMENT_RENDER_FRONT"), ng_integer(0x00000800));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ATTACHMENT_RENDER_ENTITY"), ng_integer(0x00001000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ATTACHMENT_RENDER_BEFORE_ENTITY"), ng_integer(0x00008000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_ON"), ng_integer(0x0000000f));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_OFF"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_ALL_OFF"), ng_integer(0x00000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_YACK_CHOICES"), ng_integer(0x0000000e));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_CURSOR"), ng_integer(0x00000008));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_MOUSE"), ng_integer(0x00000001));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_MOVEMENT"), ng_integer(0x00000010));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_KEYS"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_BUTTONS"), ng_integer(0x00000004));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_PUSH"), ng_integer(0x00004000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_POP"), ng_integer(0x00008000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INPUT_OPTIONS"), ng_integer(0x0000000e));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LOOPING"), ng_integer(0x00000100));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("NOLOOPING"), ng_integer(0x00000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("AS_TIME"), ng_integer(0x00000200));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("HIDDEN"), ng_integer(0x00000200));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("VISIBLE"), ng_integer(0x00000400));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TOUCHABLE"), ng_integer(0x00000800));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("UNTOUCHABLE"), ng_integer(0x00001000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("INSTANT"), ng_integer(0x00002000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PUSH"), ng_integer(0x00004000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("POP"), ng_integer(0x00008000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("RANDOM"), ng_integer(0x00010000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("TRACK"), ng_integer(0x00200000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("RESET"), ng_integer(0x00400000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("REFRESH"), ng_integer(0x40000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SILENT"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("PASS"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("HANDLED"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LINE_OF_SIGHT"), ng_integer(16));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("STOP_LOOPING"), ng_integer(1024));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("EASE_IN"), ng_integer(6));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("EASE_OUT"), ng_integer(5));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("EASE_INOUT"), ng_integer(7));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SLOW_EASE_IN"), ng_integer(9));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SLOW_EASE_OUT"), ng_integer(8));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LINEAR"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("HALF_SIN"), ng_integer(17));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("FULL_SIN"), ng_integer(18));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BOUNCE"), ng_integer(16));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SHAKE"), ng_integer(4));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ROLL"), ng_integer(18 | 0x00000100));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ALIGN_LEFT"), ng_integer(0x10000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ALIGN_CENTER"), ng_integer(0x20000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ALIGN_RIGHT"), ng_integer(0x40000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ALIGN_TOP"), ng_integer(0x80000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ALIGN_BOTTOM"), ng_integer(0x01000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("ALIGN_VCENTER"), ng_integer(0x02000000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("LESS_SPACING"), ng_integer(0x00200000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("DROP_SHADOW"), ng_integer(0x00400000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("STRIKETHROUGH"), ng_integer(0x00800000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_RETURN"), ng_integer(10));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_SPACE"), ng_integer(32));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PERIOD"), ng_integer(46));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_ESC"), ng_integer(27));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_DELETE"), ng_integer(141));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_BACKSPACE"), ng_integer(8));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_UP"), ng_integer(147));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_RIGHT"), ng_integer(144));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_DOWN"), ng_integer(146));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_LEFT"), ng_integer(145));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD1"), ng_integer(130));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD2"), ng_integer(131));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD3"), ng_integer(132));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD4"), ng_integer(133));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD5"), ng_integer(134));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD6"), ng_integer(135));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD7"), ng_integer(136));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD8"), ng_integer(137));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_PAD9"), ng_integer(138));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_SHIFT_LEFT"), ng_integer(0x00000095));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_SHIFT_RIGHT"), ng_integer(0x00000099));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_CONTROL_LEFT"), ng_integer(0x00000094));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_CONTROL_RIGHT"), ng_integer(0x00000098));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_COMMAND_LEFT"), ng_integer(0x00000097));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_COMMAND_RIGHT"), ng_integer(0x0000009b));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_ALT_LEFT"), ng_integer(0x00000096));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_ALT_RIGHT"), ng_integer(0x0000009a));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_A"), ng_integer(16386));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_B"), ng_integer(16387));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_X"), ng_integer(16385));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_Y"), ng_integer(16388));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_TL"), ng_integer(16392));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_TR"), ng_integer(16391));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_BL"), ng_integer(16389));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_BR"), ng_integer(16390));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_START"), ng_integer(16393));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_BACK"), ng_integer(16394));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_DPAD_RIGHT"), ng_integer(16401));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_DPAD_LEFT"), ng_integer(16403));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_DPAD_UP"), ng_integer(16400));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_DPAD_DOWN"), ng_integer(16402));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_LSTICK_RIGHT"), ng_integer(16405));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_LSTICK_LEFT"), ng_integer(16407));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_LSTICK_UP"), ng_integer(16404));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_LSTICK_DOWN"), ng_integer(16406));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_RSTICK_RIGHT"), ng_integer(16409));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_RSTICK_LEFT"), ng_integer(16411));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_RSTICK_UP"), ng_integer(16408));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_RSTICK_DOWN"), ng_integer(16410));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_MOUSE_LEFT"), ng_integer(0x00000001));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_MOUSE_RIGHT"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_MOUSE_MIDDLE"), ng_integer(0x00000004));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("BUTTON_MOUSE_DOUBLECLICK"), ng_integer(0x00000080));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("VIBRATE_LEFT"), ng_integer(0x00000001));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("VIBRATE_RIGHT"), ng_integer(0x00000002));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("VIBRATE_SLOW"), ng_integer(0x00000004));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("VIBRATE_FAST"), ng_integer(0x00000008));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("VIBRATE_ALL"), ng_integer(0x0000000f));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOD_CAPSLOCK"), ng_integer(0x00100000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOD_NUMLOCK"), ng_integer(0x00200000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOD_SHIFT"), ng_integer(0x00010000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOD_CONTROL"), ng_integer(0x00020000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOD_ALT"), ng_integer(0x00040000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOD_COMMAND"), ng_integer(0x00080000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("KEY_BITS"), ng_integer(0x0000ffff));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("MOD_BITS"), ng_integer(0xffff0000));

	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("GONE"), ng_integer(0x00000200 | 0x00001000));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("HERE"), ng_integer(0x00000400 | 0x00000800));
}

static void app_init(void) {
	uint64_t temp_arena_pos = arena_pos(state->temp_arena);
	ng_packs_init(state->arena, state->pack_path);
	dink_t *dink;
	PHASE("dink parse", {
		ng_pack_data_t data = ng_packs_read(state->arena, NG_STRING("Weird.dink"));
		dink = dink_parse(state->arena, data);
		state->vm.dink = dink;
	});
	if (!dink) {
		fprintf(stderr, "Failed to parse Weird.dink\n");
		exit(1);
	}

	PHASE("prefs load", {
		prefs_read(&state->default_prefs);
	});
	settings_init_once();
	state->scene.safe_area_size = state->settings.SAFE_AREA_SIZE;
	state->scene.safe_area_offset = state->settings.SAFE_AREA_OFFSET;
	prefs_read(&state->private_prefs);
	PHASE("set language", {
		scene_set_language(ng_dict_str_or(ng_dict(state->default_prefs.dict), NG_STRING("language"), NG_STRING("en")));
	});
	state->game.language_vo = ng_dict_str_or(ng_dict(state->default_prefs.dict), NG_STRING("languageVO"), NG_STRING("en"));

	backend_timer_setup();
	stdlib_init();
	corelib_init();
	roomlib_init();
	gamelib_init();
	vmlib_init();
	entitylib_init();
	soundlib_init();
	imagelib_init();

	backend_timer_setup();
	backend_renderer_setup();
	backend_imgui_setup();
	igGetIO()->ConfigFlags |= ImGuiConfigFlags_DockingEnable;

	state->scene.device_scale = backend_window_dpi_scale();
	font_init(state->scene.device_scale);

	backend_blend_init();
	app_apply_asset_scale();

	PHASE("dbg_init", dbg_init());
	PHASE("gfx_init", gfx_init());
	PHASE("audio_init", audio_init());
	PHASE("audio_load_banks", audio_load_banks());

	ng_dictionary_t* default_prefs = ng_dict(state->default_prefs.dict);
    audio_set_bus_volume(NG_STRING("voice"), ng_dict_float_or(default_prefs, NG_STRING("volume_voice"), 1.0f));
	audio_set_bus_volume(NG_STRING("effects"), ng_dict_float_or(default_prefs, NG_STRING("volume_effects"), 1.0f));
	audio_set_bus_volume(NG_STRING("music"), ng_dict_float_or(default_prefs, NG_STRING("volume_music"), 1.0f));
	audio_set_bus_volume(NG_STRING("master"), ng_dict_float_or(default_prefs, NG_STRING("volume_master"), 1.0f));
	audio_set_bus_volume(NG_STRING("ambient"), ng_dict_float_or(default_prefs, NG_STRING("volume_ambient"), 1.0f));
	audio_set_mute(ng_dict_int_or(default_prefs, NG_STRING("mute_ambient"), 0));

	PHASE("cursor", state->cursor.image = room_get_image(state->arena, NG_STRING("GameSheet"), NG_STRING("cursor"))); // or touch_cursor

	// init constants
	ng_point_t screen = scene_aspect_size(backend_window_widthf(), backend_window_heightf(), SCREEN_WIDTH, SCREEN_HEIGHT, MIN_ASPECT_RATIO, state->scene.effective_max_aspect);
#ifdef PLATFORM_MAC
	const int platform = MAC;
#elif defined(PLATFORM_WIN)
	const int platform = WIN;
#elif defined(PLATFORM_LINUX)
	const int platform = LINUX;
#elif defined(PLATFORM_XBOX)
	const int platform = XBOX;
#elif defined(PLATFORM_IOS)
	const int platform = IOS;
#elif defined(PLATFORM_ANDROID)
	const int platform = ANDROID;
#elif defined(PLATFORM_SWITCH)
	const int platform = SWITCH;
#elif defined(PLATFORM_PS4)
	const int platform = PS4;
#elif defined(PLATFORM_PS5)
	const int platform = PS5;
#endif
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("PLATFORM"), ng_integer(platform));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("TEST_BRANCH"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("RESTARTING_GAME"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_CENTER_X"), ng_integer(screen.x * 0.5f));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_CENTER_Y"), ng_integer(screen.y * 0.5f));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_WIDTH"), ng_integer(screen.x));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_HEIGHT"), ng_integer(screen.y));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_TOP"), ng_integer(screen.y));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_BOTTOM"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_LEFT"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("SCREEN_RIGHT"), ng_integer(screen.x));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("STEAM"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("USING_PACKFILES"), ng_integer(1));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("ENGINE_BUILD_NUM"), ng_integer(573));
	ng_dict_set(state->arena, ng_dict(state->vm.root_table), NG_STRING("GAME_BUILD_NUM"), ng_integer(741)); // read this from userinfo.json
	_app_init_consts();

	// run boot scripts
	PHASE("boot", {
		dink_func_t *boot_root = &dink->funcs.data[0];
		for (uint32_t i = 1; i < dink->funcs.count; i++) {
			if (str_cequals(dink->funcs.data[i].name, "$root$")) {
				dink_func_t *f = &dink->funcs.data[i];
				vm_run_function(f, 0);
			}
		}
		state->thread = vm_run_function(boot_root, 0);
	});

	// enable all debug flags
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_abundant_collectables"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_show_room_enters"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_show_gestures"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_show_room_enters"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_print_idles"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_print_collectables"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_print_input_change"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_collectables"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_jumping"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_framed_people"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_stick_ui"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_selection_offset"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_unframed_pics_in_inventory"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_hint_system"), ng_integer(1));
	// ng_dict_set(state->arena, ng_dict(vm->root_table), NG_STRING("_d_debug_disable_walkbox_filtering"), ng_integer(1));
	state->vm.booted = 1;
	printf("Game booted!\n");

	dbg_add_var(NG_STRING("Root table"), state->vm.root_table);

	// start _main with args given by the command line arguments
	dink_func_t *f_main = dink_get_func(NG_STR_EMPTY(), NG_STRING("_main"), NG_STR_EMPTY());
	if (f_main) {
		struct dink_func_closure_t *closure = vm_closure(state->arena, f_main, 0, state->vm.root_table);
		ng_value_t args = ng_array(state->arena);
		for (int i = 2; i < state->argc; i++) {
			ng_arr_append(state->arena, ng_arr(args), NG_STR(state->arena, state->argv[i]));
		}
		vm_call_root_closure(closure, 0, args);
	} else {
		fprintf(stderr, "Can't find _main function\n");
	}

	scene_set_layout((ng_point_t){backend_window_widthf(), backend_window_heightf()}, state->scene.window_margins, state->scene.reference_screen_size);
	arena_restore(state->temp_arena, temp_arena_pos);
}

static int to_mouse_button(backend_mouse_button_t button) {
	switch (button) {
	case BACKEND_MOUSE_LEFT:
		return BUTTON_MOUSE_LEFT;
	case BACKEND_MOUSE_RIGHT:
		return BUTTON_MOUSE_RIGHT;
	case BACKEND_MOUSE_MIDDLE:
		return BUTTON_MOUSE_MIDDLE;
	default:
		return 0;
	}
}

static void button_callback(ng_value_t *code, ng_value_t *button_id, int event, ng_point_t pos, int flags) {
	if (code->type != NGClosure)
		return;
	dink_thread_t *thread = vm_new_thread();
	vm_push(thread, *button_id);
	vm_push(thread, ng_integer(event));
	vm_push(thread, ng_point(pos.x, pos.y));
	vm_push(thread, ng_integer(flags));
	int32_t status = vm_call_closure(thread, ng_null(), ng_func(*code), 4, 0);
	vm_thread_release(thread, status);
}

static uint8_t _update_button_drag(ng_point_t pos) {
	// TODO: use an id instead of a direct pointer to the button ?
	ng_button_t *button = state->scene.drag_button_id;

	if (button) {
		button_callback(&button->code, &button->id, BUTTON_EVENT_DRAG, pos, 0);
		return 1;
	}

	return 0;
}

static void app_invalidate_button_hover(ng_point_t pos) {
	ng_button_t *b = state->down_button;
	if (b && !b->deleted)
		button_callback(&b->code, &b->id, BUTTON_EVENT_LEAVE, pos, 0);
	state->hover_button = NULL;
	state->down_button = NULL;
}

static void app_cancel_hover(ng_point_t pos) {
	if (!state->hover_entity)
		return;
	ng_point_t room_pos = screen_to_room(pos, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE | CAM_OPT_SHAKE);
	vm_call_root_func(NG_STRING("_hoverObject"),
					  ng_integer(HOVER_LEAVE),
					  state->hover_entity->table,
					  ng_point(room_pos.x, room_pos.y));
	state->hover_entity = NULL;
}

static void app_event(const backend_event_t *event) {
	switch (event->type) {
	case BACKEND_EVENT_FOCUSED:
	case BACKEND_EVENT_UNFOCUSED: {
		int focus_state = event->type == BACKEND_EVENT_FOCUSED;
		vm_call_root_func(NG_STRING("_receiveGameFocus"), ng_integer(focus_state));
		scene_pause_game(focus_state ^ 1, 0x100);
		break;
	}
	case BACKEND_EVENT_TOUCH_MOVED: {
		uint32_t move_touch_id = event->touch_id ? event->touch_id : 1;
		if (state->settings.FORCE_CONTROLLER || move_touch_id != state->scene.active_touch_id)
			break;
		state->scene.input_mode |= (1u << 23);
		if (!state->settings.FORCE_CONTROLLER)
			state->scene.input_mode &= ~(1u << 24);
		/* fall through: the active finger drives the cursor like the mouse */
	}
	case BACKEND_EVENT_MOUSE_MOVE: {
		if (event->type == BACKEND_EVENT_MOUSE_MOVE) {
			state->scene.input_mode &= ~(1u << 23);
			if (!state->settings.FORCE_CONTROLLER)
				state->scene.input_mode &= ~(1u << 24);
		}
		if (state->pan_button_enabled) {
			ng_point_t delta = (ng_point_t){state->pan_pos.x - event->mouse_x,
											event->mouse_y - state->pan_pos.y};
			state->scene.camera_position = (ng_point_t){state->scene.camera_position.x + delta.x,
														state->scene.camera_position.y - delta.y};
			state->pan_pos = (ng_point_t){event->mouse_x, event->mouse_y};
		}
		float x = NG_CLAMP(event->mouse_x, state->scene.screen_frame.x1, state->scene.screen_frame.x2);
		float y = NG_CLAMP(event->mouse_y, state->scene.screen_frame.y1, state->scene.screen_frame.y2);
		state->cursor.pos = scene_translate_touch_location((ng_point_t){x, y});
		uint8_t inside_frame = event->mouse_x >= 0 && event->mouse_x < backend_window_widthf() && event->mouse_y >= 0 && event->mouse_y < backend_window_heightf();
		backend_show_mouse(!inside_frame || state->debug.show_debug);

		if (!(state->game.game_running_state & 0x11) && !state->scene.input_on_delay) {
			ng_point_t ip = {(float)(int)state->cursor.pos.x, (float)(int)state->cursor.pos.y};
			int hit = (state->game.input_state & NG_INPUT_BUTTONS) ? app_update_button_hover() : 0;
			if (hit) {
				vm_call_root_func(NG_STRING("_receiveMouseMoved"), ng_point(ip.x, ip.y));
			} else if ((state->game.input_state & 0x11)
					   || (event->type == BACKEND_EVENT_TOUCH_MOVED && scene_is_hover_active())) {
				vm_call_root_func(NG_STRING("_receiveMouseMoved"), ng_point(ip.x, ip.y));
				PHASE("app_update_hover", app_update_hover());
			}
		}

		{
			float dx = state->cursor.pos.x - state->touchbegan_pos.x;
			float dy = state->cursor.pos.y - state->touchbegan_pos.y;
			if (sqrtf(dx * dx + dy * dy) > (state->settings.TOUCH_MOVED_SLOP)) {
				if (event->type == BACKEND_EVENT_TOUCH_MOVED && !state->touchmoved)
					printf("touchMoved: %u {%g,%g}\n", event->touch_id ? event->touch_id : 1, event->mouse_x, event->mouse_y);
				state->touchmoved = true;
			}
		}

		if (state->touchmoved) {
			if (!state->scene.drag_button_id) {
				state->scene.drag_button_id = state->down_button;
				if (state->scene.drag_button_id) {
					app_invalidate_button_hover(state->cursor.pos);
				}
			}
			if (state->scene.drag_button_id) {
				app_cancel_hover(state->cursor.pos);
				if (state->game.input_state & 4) {
					_update_button_drag(state->cursor.pos);
				}
			} else {
				if (event->type == BACKEND_EVENT_TOUCH_MOVED)
					state->scene.touch_scanning = 1;
				if (state->scene.touchbegan_time != 0
					&& !state->scene.input_on_delay
					&& (state->game.input_state & NG_INPUT_MOUSE)
					&& !(state->game.game_running_state & 0x11)
					&& !(state->game.game_running_state & 0x780)) {
					vm_call_root_func(NG_STRING("_receiveClickedDragAt"), ng_point((float)(int)state->cursor.pos.x, (float)(int)state->cursor.pos.y));
				}
			}
		}
		break;
	}
	case BACKEND_EVENT_MOUSE_SCROLL: {
		vm_call_root_func(NG_STRING("_receiveMouseWheel"), ng_point(event->scroll_x * state->settings.WHEEL_SPEED, event->scroll_y * state->settings.WHEEL_SPEED));
		break;
	}
	case BACKEND_EVENT_TOUCH_BEGAN:
	case BACKEND_EVENT_TOUCH_ENDED:
	case BACKEND_EVENT_TOUCH_CANCELED: {
		uint32_t touch_id = event->touch_id ? event->touch_id : 1;
		bool synthesize = false;
		if (event->type == BACKEND_EVENT_TOUCH_BEGAN) {
			if (!state->settings.FORCE_CONTROLLER && !(state->game.game_running_state & 0x780)) {
				state->scene.input_mode |= (1u << 23);
				state->scene.input_mode &= ~(1u << 24);
				float x = NG_CLAMP(event->mouse_x, state->scene.screen_frame.x1, state->scene.screen_frame.x2);
				float y = NG_CLAMP(event->mouse_y, state->scene.screen_frame.y1, state->scene.screen_frame.y2);
				ng_point_t pos = scene_translate_touch_location((ng_point_t){x, y});
				if (state->scene.active_touch_id == 0) {
					state->scene.multigesture_fingers = 1;
					state->scene.finger_1_touch_id = touch_id;
					state->scene.active_touch_id = touch_id;
					state->cursor.pos = pos;
					state->touchbegan_pos = pos;
					state->scene.touchbegan_time = state->game.game_time;
					printf("touchBegan: %u {%g,%g}\n", touch_id, pos.x, pos.y);
					state->scene.touch_scanning = 0;
					synthesize = true;
				} else {
					state->scene.multigesture_fingers++;
					state->scene.active_touch_id = touch_id;
					state->touchbegan_pos = pos;
					state->scene.touchbegan_time = state->game.game_time;
					printf("touchBegan: %u {%g,%g} (multigesture %u)\n", touch_id, pos.x, pos.y, state->scene.multigesture_fingers);
					vm_call_root_func_a(NG_STRING("_receiveTouchCanceled"), 0, 0, 0);
				}
			}
		} else {
			state->scene.touch_scanning = 0;
			bool consumed = false;
			if (event->type == BACKEND_EVENT_TOUCH_CANCELED && !state->settings.FORCE_CONTROLLER) {
				if (state->scene.multigesture_fingers >= 1
					&& state->scene.touchbegan_time != 0
					&& !state->touchmoved
					&& state->game.game_time >= state->scene.touchbegan_time + state->settings.LONG_HOLD_TIME) {
					printf("longHold (%u)\n", state->scene.multigesture_fingers);
					vm_call_root_func(NG_STRING("_longHold"), ng_integer(0), ng_integer((int32_t)state->scene.multigesture_fingers));
				}
				state->scene.active_touch_id = 0;
				state->down_button = NULL;
				state->scene.touchbegan_time = 0;
				state->touchmoved = false;
				if (state->scene.drag_button_id)
					scene_cancel_drag();
			}
			if (event->type == BACKEND_EVENT_TOUCH_ENDED
				&& !state->settings.FORCE_CONTROLLER
				&& state->scene.multigesture_fingers >= 1
				&& state->scene.touchbegan_time != 0
				&& !state->touchmoved
				&& !(state->game.game_running_state & 0x11)
				&& state->game.game_time >= state->scene.touchbegan_time + state->settings.LONG_HOLD_TIME) {
				printf("longHold (%u)\n", state->scene.multigesture_fingers);
				vm_call_root_func(NG_STRING("_longHold"), ng_integer(0), ng_integer((int32_t)state->scene.multigesture_fingers));
				state->scene.multigesture_fingers = 0;
				state->scene.active_touch_id = 0;
				state->scene.finger_1_touch_id = 0;
				state->scene.touchbegan_time = 0;
				consumed = true;
			}
			bool swiped = false;
			if (!consumed && event->type == BACKEND_EVENT_TOUCH_ENDED
				&& !state->settings.FORCE_CONTROLLER
				&& state->scene.multigesture_fingers >= 1
				&& state->scene.touchbegan_time != 0
				&& !(state->game.game_running_state & 0x11)
				&& state->game.game_time < state->scene.touchbegan_time + state->settings.SWIPE_TIME) {
				float ex = NG_CLAMP(event->mouse_x, state->scene.screen_frame.x1, state->scene.screen_frame.x2);
				float ey = NG_CLAMP(event->mouse_y, state->scene.screen_frame.y1, state->scene.screen_frame.y2);
				ng_point_t pos = scene_translate_touch_location((ng_point_t){ex, ey});
				float dx = state->touchbegan_pos.x - pos.x;
				float dy = state->touchbegan_pos.y - pos.y;
				float absx = fabsf(dx);
				float absy = fabsf(dy);
				float min_dist = (float)state->settings.TOUCH_SWIPE_DISTANCE;
				uint32_t fingers = state->scene.multigesture_fingers;
				uint32_t fallback_key = 0;
				bool call_swipe = false;
				if (absy <= absx || absy <= min_dist) {
					if (absx > absy && absx > min_dist) {
						call_swipe = true;
						swiped = true;
						if (dx >= 0) {
							printf("Swipe left\n");
							fallback_key = kNGKeyRightArrow;
						} else {
							printf("Swipe right\n");
							fallback_key = kNGKeyLeftArrow;
						}
					}
				} else if (dy <= 0) { /* swipe up */
					printf("Swipe up (%u)\n", fingers);
					swiped = true;
					if (fingers == 1) {
						call_swipe = true;
						fallback_key = kNGKeyDownArrow;
					} else if (fingers == 2 || fingers == 3) {
						call_swipe = true;
						fallback_key = kNGKeyEscape;
					}
				} else { /* swipe down */
					printf("Swipe down (%u)\n", fingers);
					swiped = true;
					if (fingers == 1) {
						call_swipe = true;
						fallback_key = kNGKeyUpArrow;
					} else if (fingers == 2) {
						call_swipe = true;
						fallback_key = kNGKeyPeriod;
					} else if (fingers == 3) {
						call_swipe = true;
					}
				}
				if (swiped) {
					bool handled = false;
					if (call_swipe) {
						ng_value_t ret = vm_call_root_func(NG_STRING("_receiveSwipe"),
														   ng_point((float)(int32_t)dx, (float)(int32_t)dy),
														   ng_integer((int32_t)fingers));
						handled = to_int(ret) == 1;
					}
					if (!handled && fallback_key)
						scene_key_down(fallback_key, 0);
					state->scene.multigesture_fingers = 0;
					state->scene.active_touch_id = 0;
					state->scene.finger_1_touch_id = 0;
					state->scene.touchbegan_time = 0;
				}
			}
			if (!swiped && !consumed) {
				if (event->type == BACKEND_EVENT_TOUCH_ENDED && state->scene.multigesture_fingers == 1) {
					float ex = NG_CLAMP(event->mouse_x, state->scene.screen_frame.x1, state->scene.screen_frame.x2);
					float ey = NG_CLAMP(event->mouse_y, state->scene.screen_frame.y1, state->scene.screen_frame.y2);
					state->cursor.pos = scene_translate_touch_location((ng_point_t){ex, ey});
					synthesize = true;
				}
				if (state->scene.multigesture_fingers > 0)
					state->scene.multigesture_fingers--;
				if (touch_id == state->scene.finger_1_touch_id)
					state->scene.finger_1_touch_id = 0;
				if (touch_id == state->scene.active_touch_id)
					state->scene.active_touch_id = state->scene.finger_1_touch_id;
				if (state->scene.multigesture_fingers == 0) {
					state->scene.active_touch_id = 0;
					state->scene.finger_1_touch_id = 0;
					state->scene.touchbegan_time = 0;
				}
			}
		}
		if (!synthesize)
			break;
	}
	case BACKEND_EVENT_MOUSE_DOWN:
	case BACKEND_EVENT_MOUSE_UP: {
		if (event->type == BACKEND_EVENT_MOUSE_DOWN || event->type == BACKEND_EVENT_MOUSE_UP) {
			state->scene.input_mode &= ~(1u << 23);
			if (!state->settings.FORCE_CONTROLLER)
				state->scene.input_mode &= ~(1u << 24);
		}
		int flags = (event->type == BACKEND_EVENT_TOUCH_BEGAN || event->type == BACKEND_EVENT_TOUCH_ENDED) ? BUTTON_MOUSE_LEFT : to_mouse_button(event->mouse_button);
		const bool is_down = (event->type == BACKEND_EVENT_MOUSE_DOWN || event->type == BACKEND_EVENT_TOUCH_BEGAN);

		if (is_down) {
			state->touchmoved = false;
			state->touchbegan_pos = state->cursor.pos;
			state->scene.touchbegan_time = state->game.game_time;
			state->down_button = NULL;
			if ((state->game.game_time - state->scene.last_click_time) < state->settings.DOUBLE_CLICK_TIME) {
				flags |= 0x80;
			}
			state->scene.last_click_time = state->game.game_time;
		} else {
			state->down_button = NULL;
			state->scene.touchbegan_time = 0;
			if (state->scene.drag_button_id) {
				ng_button_t *d = state->scene.drag_button_id;
				button_callback(&d->code, &d->id, BUTTON_EVENT_DROP, state->cursor.pos, flags);
				state->scene.drag_button_id = 0;
				break;
			}
		}

		if (!is_down && (state->scene.input_on_delay || !(state->game.input_state & (NG_INPUT_MOUSE | NG_INPUT_BUTTONS)))) {
			vm_call_root_func_a(NG_STRING("_receiveClickedBlocked"), 0, 0, 0);
			break;
		}

		if (state->game.input_state & NG_INPUT_BUTTONS) {
			ng_button_t *b = scene_find_button_at(state->cursor.pos, 0.0f);

			if (b) {
				if (is_down) {
					state->down_button = b;
				}
				button_callback(&b->code, &b->id, is_down ? BUTTON_EVENT_DOWN : BUTTON_EVENT_UP, state->cursor.pos, flags);
				break;
			}

			if (!(state->game.input_state & 1)) {
				if(!is_down) {
					vm_call_root_func(NG_STRING("_receiveClickedUpOffButton"), ng_point((float)(int)state->cursor.pos.x, (float)(int)state->cursor.pos.y));
				}
				break;
			}
		} else if (!(state->game.input_state & 1)) {
			break;
		}

		ng_point_t room_pos = screen_to_room(state->cursor.pos, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE | CAM_OPT_SHAKE);
		entity_t *e = room_find_actor_at(state->scene.room, room_pos, state->scene.actor, 0, 0.0f);
		if (!e)
			e = find_object_at(room_pos);

		ng_point_t sp = (ng_point_t){(float)(int)state->cursor.pos.x, (float)(int)state->cursor.pos.y};
		const char *func_name = is_down ? "_receiveClickedDownAt" : "_receiveClickedUpAt";
		vm_call_root_func(NG_STRING(func_name), ng_point(sp.x, sp.y), e ? e->table : ng_null(), ng_integer(flags));
		break;
	}
	case BACKEND_EVENT_KEY_DOWN:
	case BACKEND_EVENT_KEY_UP: {
		int mapped_key = event->key_code;
		if (mapped_key) {
			ng_modifier_key_t mod_keys = event->modifiers;
			if (event->type == BACKEND_EVENT_KEY_DOWN) {
				scene_key_down(mapped_key, mod_keys);
			} else {
				if ((mod_keys & kNGKeyModifierControl) && mapped_key == kNGKeyD) {
					state->debug.show_debug = !state->debug.show_debug;
				} else {
					scene_key_up(mapped_key, mod_keys);
				}
			}
		}
		break;
	}
	case BACKEND_EVENT_RESIZED: {
		scene_set_layout((ng_point_t){event->window_width, event->window_height}, state->scene.window_margins, state->scene.reference_screen_size);
		break;
	}
	default:
		break;
	}
}

static void _app_update_sound_pos(void) {
	float x, y;
	entity_t *selected_actor = state->scene.actor;

	if (state->scene.sound_listener == 0x10000000 && selected_actor && selected_actor->room == state->scene.room) {
		ng_point_t actor_pos;
		entity_room_position(selected_actor, &actor_pos);

		x = actor_pos.x;
		y = actor_pos.y;
	} else {
		x = state->scene.camera_position.x;
		y = state->scene.camera_position.y;
	}

	audio_set_listener_at(x, y, 0.0f);
}

static void app_gc(void) {
	gc_mark_range(&ng_spritesheets, &ng_spritesheets + 1);
	gc_mark_dict_map(&state->cache.spritesheets);
	for (arena_t *a = state->arena->current; a; a = a->prev)
		gc_mark_range(a->memory + ARENA_HEADER_SIZE, a->memory + a->offset);
	for (uint32_t i = 0; i < state->entities.count; i++) {
		entity_t *e = &state->entities.data[i];
		gc_mark_range(e->sayline_queue, e->sayline_queue + ng_arrlen(e->sayline_queue));
	}
	gc_finish();
}

static void app_frame(void) {
	arena_reset(state->temp_arena);
	state->cache.touch_frame++;
	if (gc_wanted())
		app_gc();
	PHASE("audio_update", audio_update());

	if (!(state->game.game_running_state & 0x780)) {
		state->frame_count++;
		ng_room_t *room = state->scene.room;

		// update
		double frame_time_s = backend_frame_duration();
		frame_time_s *= state->game.game_speed;
		state->game.game_time += frame_time_s;

		PHASE("scene_check_events", scene_check_events());
		PHASE("camera_update", camera_update(frame_time_s));
		_app_update_sound_pos();
		PHASE("room_update", room_update(room, frame_time_s));
		PHASE("scene_update", scene_update(frame_time_s));
		PHASE("vm_run_threads", vm_run_threads(frame_time_s));
		PHASE("backend_poll_controller", backend_poll_controller());
		PHASE("sayline_update", sayline_update(frame_time_s));
		if(!state->scene.input_on_delay && state->game.input_state & 1) {
			app_update_hover();
		}
	} else if (state->game.game_running_state & 8) {
		backend_poll_controller();
	}

	float dw = backend_window_widthf();
	float dh = backend_window_heightf();
	float dpi = backend_window_dpi_scale();

	// draw
	backend_imgui_new_frame(dw, dh, dpi, backend_frame_duration());
	if (state->debug.show_debug) {
		PHASE("dbg_draw", dbg_draw());
	}
	backend_defaults();

	ng_rect_t viewport;
	scene_screen_frame(&viewport, LAYOUT_PIXELS);
	for (int32_t layer = MAX_LAYERS; layer >= -1; layer--) {
		backend_layer(layer);
		backend_viewport(viewport.x1, viewport.y1, rect_width(viewport), rect_height(viewport), true);
	}
	backend_layer(0);

	backend_set_blend(BACKEND_BLEND_NORMAL);
	backend_enable_texture();
	font_clear_state();

	PHASE("scene_render", scene_render());

	PHASE("font_flush", font_flush());

	// render
	bool overlay_active = scene_has_overlay_entities();
	backend_overlay_configure(overlay_active);
	uint8_t postprocess = state->scene.distortion.enabled || state->scene.spyglass.enabled || state->scene.lighting.enabled || overlay_active;
	bool lighting_active = state->scene.lighting.enabled;
	backend_lighting_params_t lighting_params = {0};
	if (lighting_active) {
		memcpy(lighting_params.ambient, state->scene.lighting.ambient_factor, sizeof(lighting_params.ambient));
		memcpy(lighting_params.dynamic, state->scene.lighting.dynamic_factor, sizeof(lighting_params.dynamic));
		memcpy(lighting_params.shadow, state->scene.lighting.shadow_color, sizeof(lighting_params.shadow));
		memcpy(lighting_params.midtone, state->scene.lighting.midtone_color, sizeof(lighting_params.midtone));
		memcpy(lighting_params.highlight, state->scene.lighting.highlight_color, sizeof(lighting_params.highlight));
		lighting_params.highlight_intensity = state->scene.lighting.highlight_intensity;
		lighting_params.highlight_power = state->scene.lighting.highlight_power;
	}
	backend_lighting_configure(lighting_active, &lighting_params);

	bool spyglass_active = state->scene.spyglass.enabled &&
		ng_packs_has_entry(NG_STRING("SpyglassNormal.ktxbz")) &&
		ng_packs_has_entry(NG_STRING("SpyglassOverlay.ktxbz"));
	backend_spyglass_params_t spyglass_params = {0};
	backend_texture_t spyglass_normal = {0}, spyglass_overlay = {0};
	if (spyglass_active) {
		spyglass_normal = gfx_load_ktx(NG_STRING("SpyglassNormal.ktxbz"));
		spyglass_overlay = gfx_load_ktx(NG_STRING("SpyglassOverlay.ktxbz"));
		ng_point_t screen_size;
		scene_screen_size(&screen_size, LAYOUT_POINTS);
		spyglass_params.iris_origin[0] = screen_size.x > 0.0f
										? state->scene.spyglass.iris_origin.x / screen_size.x * 2.0f - 1.0f
										: 0.0f;
		spyglass_params.iris_origin[1] = screen_size.y > 0.0f
										? state->scene.spyglass.iris_origin.y / screen_size.y * 2.0f - 1.0f
										: 0.0f;
		spyglass_params.iris_radius = state->scene.spyglass.iris_radius;
		spyglass_params.distortion = state->scene.spyglass.distortion;
		color_t iris_color = state->scene.spyglass.iris_color;
		color_t overlay_color = state->scene.spyglass.overlay_color;
		spyglass_params.iris_color[0] = iris_color.r;
		spyglass_params.iris_color[1] = iris_color.g;
		spyglass_params.iris_color[2] = iris_color.b;
		spyglass_params.iris_color[3] = iris_color.a;
		spyglass_params.overlay_color[0] = overlay_color.r;
		spyglass_params.overlay_color[1] = overlay_color.g;
		spyglass_params.overlay_color[2] = overlay_color.b;
		spyglass_params.overlay_color[3] = overlay_color.a;
		ng_rect_t frame;
		scene_screen_frame(&frame, LAYOUT_PIXELS);
		spyglass_params.viewport[0] = frame.x1;
		spyglass_params.viewport[1] = frame.y1;
		spyglass_params.viewport[2] = rect_width(frame);
		spyglass_params.viewport[3] = rect_height(frame);
	}
	backend_spyglass_configure(spyglass_active, &spyglass_params, spyglass_normal, spyglass_overlay);

	if (postprocess) {
		backend_render_begin_postprocess();
		if (state->scene.distortion.enabled)
			scene_render_postprocess();
		if (backend_lighting_begin()) {
			scene_render_light_entities();
			backend_lighting_end();
		}
		if (backend_overlay_begin()) {
			scene_render_overlay_entities();
			backend_overlay_end();
		}
		backend_render_side_passes();
		backend_render_prepare();
		for (int32_t layer = MAX_LAYERS; layer >= 0; layer--)
			backend_render_layer(layer);
		backend_render_effect();
		backend_render_layer(-1);
	} else {
		backend_render_begin();
		for (int32_t layer = MAX_LAYERS; layer >= -1; layer--)
			backend_render_layer(layer);
	}

	backend_imgui_render();
	if (state->save.pending == 1)
		backend_request_screenshot();
	backend_render_end();


	if(state->save.pending == 1) {
		state->save.pending = 0;
		ng_pack_data_t screenshot_data = backend_take_screenshot();
		state->save.screenshot_data = screenshot_data;
		if(state->save.slot == 0) {
			ng_game_image_t* img = savegame_image_with_data(screenshot_data, NG_STRING("Savegame"));
			scene_add(img);
			vm_call_root_func(NG_STRING("_receiveSaveUI2"), ng_pointer(img));
		} else {
			savegame_save_to_slot(-state->save.slot);
		}
	}
}

static void app_cleanup(void) {
	prefs_sync(&state->default_prefs, 2);
	prefs_sync(&state->private_prefs, 2);
}

static void app_joystick_vibrate_pause(uint8_t state) {
	if (state) {
		float amplitudes[] = {0.0f, 1.0f};
		backend_joystick_vibrate(0xf, 0.0f, amplitudes, 2);
	}
}

static uint8_t app_is_fullscreen(void) {
	return backend_is_fullscreen();
}

static void app_set_fullscreen(uint8_t fullscreen) {
	if (fullscreen != app_is_fullscreen()) {
		backend_toggle_fullscreen();
	}
}

static int32_t app_render_quality(void) {
	int32_t cached_render_quality = state->cached_render_quality;
	if (cached_render_quality < 0 || cached_render_quality > 4) {
		cached_render_quality = ng_dict_int_or(ng_dict(state->default_prefs.dict), NG_STRING("renderQuality"), -1);
		state->cached_render_quality = cached_render_quality;

		if (cached_render_quality < 0 || cached_render_quality > 4) {
			int res_x, res_y;
			backend_max_display_resolution(&res_x, &res_y);
			int32_t max_tex_size = backend_max_texture_size();
			
			int32_t value;
			if (!(res_y < 2160.f) && max_tex_size >= 4096) {
				value = 4;
			} else if (res_y < 1440.f || max_tex_size < 4096) {
				value = 2;
				if (!(res_y >= 1080.f))
					value = 1;
			} else {
				value = 3;
			}
			state->cached_render_quality = value;
			prefs_set_int(&state->default_prefs, NG_STRING("renderQuality"), value);
			return state->cached_render_quality;
		}
	}
        
	return (int32_t)cached_render_quality;
}

static void app_apply_asset_scale(void) {
	int32_t max_tex_size = backend_max_texture_size();
	int32_t render_quality = app_render_quality();
	
	if (!render_quality) {
		state->packfile_scale = kNGPackfileScale720p;
		return;
	}
	
	ng_packfile_scale_t scale;
	if (render_quality != 1 && render_quality != 2 && (render_quality == 3 || render_quality == 4) && max_tex_size >= 4096) {
		scale = kNGPackfileScale4K;
	}

	if (render_quality == 1 || render_quality == 2 || (render_quality != 3 && render_quality != 4) || max_tex_size < 4096) {
		scale = kNGPackfileScale1080p;
	}

	state->packfile_scale = scale;
}

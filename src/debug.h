static void dbg_add_var(ng_string_t name, ng_value_t value);
static void _dbg_remove_var(ng_string_t name);
static void _dbg_img_node(ng_game_image_t *image);
void dbg_add_log(const char *fmt, ...);

typedef struct _dbg_var_t {
	ng_string_t name;
	ng_value_t value;
} _dbg_var_t;

static struct {
	struct {
		_dbg_var_t data[256];
		uint32_t count;
		ImGuiTextFilter filter;
	} vars;
	struct {
		ImGuiTextFilter filter;
	} objs;
	struct {
		char **items;
		ImGuiTextFilter filter;
		uint8_t disabled;
		bool p_open;
		bool auto_scroll;
		bool scroll_to_bottom;
		char input_buf[256];
	} console;
	arena_t *dbg_arena;
	arena_t *log_arena; // console lines outlive the per-frame dbg_arena reset
	ImGuiID dockspace_id;
} _dbg_state;

static void ng_log_force(const char *format, ...) {
	uint8_t disabled = _dbg_state.console.disabled;
	_dbg_state.console.disabled = 0;
	va_list args;
	va_start(args, format);
	dbg_add_logv(format, args);
	va_end(args);
	_dbg_state.console.disabled = disabled;
}

static void dbg_init(void) {
	_dbg_state.dbg_arena = arena_init(MB(1));
	_dbg_state.log_arena = arena_init(MB(4));
	dbg_add_log("Debug console initialized.");
	ImGuiTextFilter_Clear(&_dbg_state.console.filter);
	ng_arrsetcap(_dbg_state.console.items, 1024 * 1024);

	backend_debug_init();
	_dbg_state.dockspace_id = igGetMainViewport()->ID;
}

void dbg_add_log(const char *fmt, ...) {
	va_list args;
	va_start(args, fmt);
	dbg_add_logv(fmt, args);
	va_end(args);
}

void dbg_add_logv(const char *fmt, va_list args) {
	if (_dbg_state.console.disabled)
		return;
	char buf[1024];
	vsnprintf(buf, IM_ARRAYSIZE(buf), fmt, args);
	buf[IM_ARRAYSIZE(buf) - 1] = 0;
	char *buf_copy = ARENA_ALLOC_ARRAY(_dbg_state.log_arena, char, strlen(buf) + 1);
	memcpy(buf_copy, buf, strlen(buf) + 1);
	ng_arrput(_dbg_state.console.items, buf_copy);
}

static void dbg_clear_log(void) {
	ng_arrsetlen(_dbg_state.console.items, 0);
	arena_reset(_dbg_state.log_arena);
}

int text_edit_callback(ImGuiInputTextCallbackData *data) {
	// AddLog("cursor: %d, selection: %d-%d", data->CursorPos, data->SelectionStart, data->SelectionEnd);
	switch (data->EventFlag) {
	case ImGuiInputTextFlags_CallbackCompletion: {
		// Example of TEXT COMPLETION
		// Locate beginning of current word
		// const char* word_end = data->Buf + data->CursorPos;
		// const char* word_start = word_end;
		// while (word_start > data->Buf)
		// {
		//     const char c = word_start[-1];
		//     if (c == ' ' || c == '\t' || c == ',' || c == ';')
		//         break;
		//     word_start--;
		// }
		// // Build a list of candidates
		// ImVector<const char*> candidates;
		// for (int i = 0; i < Commands.Size; i++)
		//     if (Strnicmp(Commands[i], word_start, (int)(word_end - word_start)) == 0)
		//         candidates.push_back(Commands[i]);
		// if (candidates.Size == 0)
		// {
		//     // No match
		//     AddLog("No match for \"%.*s\"!\n", (int)(word_end - word_start), word_start);
		// }
		// else if (candidates.Size == 1)
		// {
		//     // Single match. Delete the beginning of the word and replace it entirely so we've got nice casing.
		//     data->DeleteChars((int)(word_start - data->Buf), (int)(word_end - word_start));
		//     data->InsertChars(data->CursorPos, candidates[0]);
		//     data->InsertChars(data->CursorPos, " ");
		// }
		// else
		// {
		//     // Multiple matches. Complete as much as we can..
		//     // So inputting "C"+Tab will complete to "CL" then display "CLEAR" and "CLASSIFY" as matches.
		//     int match_len = (int)(word_end - word_start);
		//     for (;;)
		//     {
		//         int c = 0;
		//         bool all_candidates_matches = true;
		//         for (int i = 0; i < candidates.Size && all_candidates_matches; i++)
		//             if (i == 0)
		//                 c = toupper(candidates[i][match_len]);
		//             else if (c == 0 || c != toupper(candidates[i][match_len]))
		//                 all_candidates_matches = false;
		//         if (!all_candidates_matches)
		//             break;
		//         match_len++;
		//     }
		//     if (match_len > 0)
		//     {
		//         data->DeleteChars((int)(word_start - data->Buf), (int)(word_end - word_start));
		//         data->InsertChars(data->CursorPos, candidates[0], candidates[0] + match_len);
		//     }
		//     // List matches
		//     AddLog("Possible matches:\n");
		//     for (int i = 0; i < candidates.Size; i++)
		//         AddLog("- %s\n", candidates[i]);
		// }
		break;
	}
	case ImGuiInputTextFlags_CallbackHistory: {
		// // Example of HISTORY
		// const int prev_history_pos = HistoryPos;
		// if (data->EventKey == ImGuiKey_UpArrow)
		// {
		//     if (HistoryPos == -1)
		//         HistoryPos = History.Size - 1;
		//     else if (HistoryPos > 0)
		//         HistoryPos--;
		// }
		// else if (data->EventKey == ImGuiKey_DownArrow)
		// {
		//     if (HistoryPos != -1)
		//         if (++HistoryPos >= History.Size)
		//             HistoryPos = -1;
		// }
		// // A better implementation would preserve the data on the current input line along with cursor position.
		// if (prev_history_pos != HistoryPos)
		// {
		//     const char* history_str = (HistoryPos >= 0) ? History[HistoryPos] : "";
		//     data->DeleteChars(0, data->BufTextLen);
		//     data->InsertChars(0, history_str);
		// }
	}
	}
	return 0;
}

void exec_command(const char *command_line) {
	ng_log("# %s\n", command_line);
	// Insert into history. First find match and delete it so it can be pushed to the back.
	// This isn't trying to be smart or optimal.
	// HistoryPos = -1;
	// for (int i = _dbg_state.console.History.Size - 1; i >= 0; i--)
	//     if (Stricmp(_dbg_state.console.History[i], command_line) == 0)
	//     {
	//         ImGui::MemFree(_dbg_state.console.History[i]);
	//         _dbg_state.console.History.erase(_dbg_state.console.History.begin() + i);
	//         break;
	//     }
	// _dbg_state.console.History.push_back(Strdup(command_line));
	// Process command
	if (strcmp(command_line, "CLEAR") == 0) {
		dbg_clear_log();
	} else if (!strncmp(command_line, "watch ", 6)) {
		ng_value_t value = ng_dict_get(ng_dict(state->vm.root_table), NG_STRING(command_line + 6));
		dbg_add_var(NG_STRING(command_line + 6), value);
	}
	// else if (Stricmp(command_line, "HELP") == 0)
	// {
	//     AddLog("Commands:");
	//     for (int i = 0; i < _dbg_state.console.Commands.Size; i++)
	//         AddLog("- %s", _dbg_state.console.Commands[i]);
	// }
	// else if (Stricmp(command_line, "HISTORY") == 0)
	// {
	//     int first = _dbg_state.console.History.Size - 10;
	//     for (int i = first > 0 ? first : 0; i < _dbg_state.console.History.Size; i++)
	//         AddLog("%3d: %s\n", i, _dbg_state.console.History[i]);
	// }
	else {
		ng_log_force("[error]Unknown command: '%s'\n", command_line);
	}
	// On command input, we scroll to bottom even if AutoScroll==false
	_dbg_state.console.scroll_to_bottom = true;
}

static void dbg_console(void) {
	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Debug Console", &_dbg_state.console.p_open, 0)) {
		// As a specific feature guaranteed by the library, after calling Begin() the last Item represent the title bar. So e.g. IsItemHovered() will return true when hovering the title bar.
		// Here we create a context menu only available from the title bar.
		if (igBeginPopupContextItem()) {
			if (igMenuItem("Close Console"))
				_dbg_state.console.p_open = false;
			igEndPopup();
		}

		igTextWrapped("Enter 'HELP' for help, press TAB to use text completion.");

		igCheckbox("Disabled", &_dbg_state.console.disabled);
		igSameLine();
		if (igSmallButton("Clear")) {
			dbg_clear_log();
		}
		igSameLine();
		bool copy_to_clipboard = igSmallButton("Copy");
		igSeparator();

		// Options menu
		if (igBeginPopup("Options", 0)) {
			igCheckbox("Auto-scroll", &_dbg_state.console.auto_scroll);
			igEndPopup();
		}

		// Options, Filter
		if (igButton("Options"))
			igOpenPopup("Options", 0);
		igSameLine();
		ImGuiTextFilter_Draw(&_dbg_state.console.filter, "Filter (\"incl,-excl\") (\"error\")", 180);
		igSeparator();

		const float footer_height_to_reserve =
			igGetStyle()->ItemSpacing.y + igGetFrameHeightWithSpacing(); // 1 separator, 1 input text
		igBeginChild("ScrollingRegion",
					 (ImVec2){0, -footer_height_to_reserve},
					 false,
					 ImGuiWindowFlags_HorizontalScrollbar); // Leave room for 1 separator + 1 InputText
		if (igBeginPopupContextWindow()) {
			if (igSelectable("Clear"))
				dbg_clear_log();
			igEndPopup();
		}

		// Display every line as a separate entry so we can change their color or add custom widgets. If you only want raw text you can use igTextUnformatted(log.begin(), log.end());
		// NB- if you have thousands of entries this approach may be too inefficient and may require user-side clipping to only process visible items.
		// You can seek and display only the lines that are visible using the ImGuiListClipper helper, if your elements are evenly spaced and you have cheap random access to the elements.
		// To use the clipper we could replace the 'for (int i = 0; i < Items.Size; i++)' loop with:
		//     ImGuiListClipper clipper(Items.Size);
		//     while (clipper.Step())
		//         for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
		// However, note that you can not use this code as is if a filter is active because it breaks the 'cheap random-access' property. We would need random-access on the post-filtered list.
		// A typical application wanting coarse clipping and filtering may want to pre-compute an array of indices that passed the filtering test, recomputing this array when user changes the filter,
		// and appending newly elements as they are inserted. This is left as a task to the user until we can manage to improve this example code!
		// If your items are of variable size you may want to implement code similar to what ImGuiListClipper does. Or split your data into fixed height items to allow random-seeking into your list.
		igPushStyleVarImVec2(ImGuiStyleVar_ItemSpacing, (ImVec2){4, 1}); // Tighten spacing
		if (copy_to_clipboard)
			igLogToClipboard(-1);
		for (int i = NG_MAX(0, ng_arrlen(_dbg_state.console.items) - 1024); i < ng_arrlen(_dbg_state.console.items); i++) {
			const char *item = _dbg_state.console.items[i];
			if (!ImGuiTextFilter_PassFilter(&_dbg_state.console.filter, item, 0))
				continue;

			// Normally you would store more information in your item (e.g. make Items[] an array of structure, store color/type etc.)
			bool pop_color = false;
			if (strstr(item, "[error]")) {
				item += 7;
				igPushStyleColorImVec4(ImGuiCol_Text, (ImVec4){1.0f, 0.4f, 0.4f, 1.0f});
				pop_color = true;
			} else if (strncmp(item, "> ", 2) == 0) {
				igPushStyleColorImVec4(ImGuiCol_Text, (ImVec4){1.0f, 0.8f, 0.6f, 1.0f});
				pop_color = true;
			}
			igTextUnformatted(item);
			if (pop_color)
				igPopStyleColor();
		}
		if (copy_to_clipboard)
			igLogFinish();

		if (_dbg_state.console.scroll_to_bottom || (_dbg_state.console.auto_scroll && igGetScrollY() >= igGetScrollMaxY()))
			igSetScrollHereY(1.0f);
		_dbg_state.console.scroll_to_bottom = false;

		igPopStyleVar();
		igEndChild();
		igSeparator();

		// Command-line
		bool reclaim_focus = false;
		ImGuiInputTextFlags input_text_flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_EscapeClearsAll | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory;
		if (igInputTextEx("Input", _dbg_state.console.input_buf, IM_ARRAYSIZE(_dbg_state.console.input_buf), input_text_flags, text_edit_callback, 0)) {
			char *s = _dbg_state.console.input_buf;
			// Strtrim(s);
			if (s[0])
				exec_command(s);
			strcpy(s, "");
			reclaim_focus = true;
		}

		// Auto-focus on window apparition
		igSetItemDefaultFocus();
		if (reclaim_focus)
			igSetKeyboardFocusHere(); // Auto focus previous widget
	}
	igEnd();
}

static void _dbg_img_node(ng_game_image_t *image);

static const char *_dbg_get_entity_type_str(entity_type_t type) {
	switch (type) {
	case ENTITY_TYPE_ACTOR:
		return "Actor";
	case ENTITY_TYPE_OBJECT:
		return "Object";
	case ENTITY_TYPE_PROP:
		return "Prop";
	case ENTITY_TYPE_SPOT:
		return "Spot";
	case ENTITY_TYPE_TRIGGER:
		return "Trigger";
	case ENTITY_TYPE_EMITTER:
		return "Emitter";
	default:
		return "Unknown";
	}
}

static void dbg_room_objects(void) {
	static bool room_objects_open = true;
	static int hidden = 2;

	if (!state->scene.room)
		return;

	// sort objects
	sort_entity_t *nodes = ARENA_ALLOC_ARRAY(_dbg_state.dbg_arena, sort_entity_t, state->scene.room->entities.count);
	NG_ASSERT(nodes);
	for (uint32_t i = 0; i < state->scene.room->entities.count; i++) {
		entity_t *e = state->scene.room->entities.data[i];
		nodes[i].e = e;
		nodes[i].index = i;
		nodes[i].zsort_id = e->zsort_id;
	}
	qsort(nodes, state->scene.room->entities.count, sizeof(nodes[0]), sort_entity_compare);

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Room Objects", &room_objects_open, 0)) {
		if (igSmallButton("hidden")) {
			hidden = (hidden + 1) % 3;
		}
		ImGuiTextFilter_Draw(&_dbg_state.objs.filter, "Filter (\"incl,-excl\") (\"error\")", 180);
		if (state->scene.room) {
			for (uint32_t i = 0; i < state->scene.room->entities.count; i++) {
				entity_t *ent = nodes[i].e;
				if (ent->deleted || ent->hidden == hidden)
					continue;
				ng_string_t key = ent->key;
				if (!ImGuiTextFilter_PassFilter(&_dbg_state.objs.filter, (char *)key.data, (char *)key.data + key.size))
					continue;

				if (igTreeNodePtr(ent, "Object %.*s (%u) zsort=%d id=%u", (int)ent->key.size, ent->key.data, ent->id, ent->zsort, ent->zsort_id)) {
					if (igSmallButton("Table...")) {
						char entity_key[256];
						snprintf(entity_key, sizeof(entity_key), "%.*s.%.*s", (int)state->scene.room->name.size, state->scene.room->name.data, (int)key.size, key.data);
						uint32_t len = strlen(entity_key);
						ng_string_t var_key = {ARENA_ALLOC_ARRAY(_dbg_state.log_arena, uint8_t, len), len};
						memcpy(var_key.data, entity_key, len);
						dbg_add_var(var_key, ent->table);
					}
					igText("Type: %s", _dbg_get_entity_type_str(ent->type));
					igDragFloat2("Room position", &ent->pos.x);
					igDragFloat2("Origin", &ent->origin.x);
					igDragFloat2Ex("Scale", &ent->scale.x, 0.1f, 0.01f, 10.f, "%.2f", ImGuiSliderFlags_None);
					igDragFloat2Ex("Room Scale", &ent->room_scale.x, 0.1f, 0.01f, 10.f, "%.2f", ImGuiSliderFlags_None);
					igDragFloat2Ex("Master Scale", &ent->master_scale.x, 0.1f, 0.01f, 10.f, "%.2f", ImGuiSliderFlags_None);
					igDragInt("Zsort", &ent->zsort);
					igText("Layer %u", ent->layer);
					igCheckbox("hidden", &ent->hidden);
					igCheckbox("untouchable", &ent->untouchable);
					if (ent->sprite) {
						igColorEdit4("Color", (float *)&ent->sprite->color.r, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
					}
					_dbg_img_node(ent->sprite);
					igTreePop();
				}
			}
		}
	}
	igEnd();
}

static void dbg_objects(void) {
	static bool objects_open = true;
	static int hidden = 2;

	// sort objects
	sort_entity_t *nodes = ARENA_ALLOC_ARRAY(_dbg_state.dbg_arena, sort_entity_t, state->entities.count);
	for (uint32_t i = 0; i < state->entities.count; i++) {
		entity_t *e = &state->entities.data[i];
		nodes[i].e = e;
		nodes[i].index = i;
		nodes[i].zsort_id = e->zsort_id;
	}
	qsort(nodes, state->entities.count, sizeof(nodes[0]), sort_entity_compare);

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Objects", &objects_open, 0)) {
		if (igSmallButton("hidden")) {
			hidden = (hidden + 1) % 3;
		}
		ImGuiTextFilter_Draw(&_dbg_state.objs.filter, "Filter (\"incl,-excl\") (\"error\")", 180);
		if (state->entities.count) {
			for (uint32_t i = 0; i < state->entities.count; i++) {
				entity_t *ent = nodes[i].e;
				if (ent->deleted || ent->hidden == hidden)
					continue;
				ng_string_t key = ng_dict_str(ng_dict(ent->table), NG_STRING("_key"));
				if (!ImGuiTextFilter_PassFilter(&_dbg_state.objs.filter, (char *)key.data, (char *)key.data + key.size))
					continue;

				if (igTreeNodePtr(ent, "Object %.*s (%u) zsort=%d id=%u", (int)ent->key.size, ent->key.data, ent->id, ent->zsort, ent->zsort_id)) {
					if (igSmallButton("Table...")) {
						ng_string_t entity_key = str_format(_dbg_state.log_arena, "%.*s", (int)key.size, key.data);
						dbg_add_var(entity_key, ent->table);
					}
					igText("Type: %s", _dbg_get_entity_type_str(ent->type));
					igDragFloat2("Room position", &ent->pos.x);
					igDragFloat2("Origin", &ent->origin.x);
					igDragFloat2Ex("Scale", &ent->scale.x, 0.1f, 0.01f, 10.f, "%.2f", ImGuiSliderFlags_None);
					igDragFloat2Ex("Room Scale", &ent->room_scale.x, 0.1f, 0.01f, 10.f, "%.2f", ImGuiSliderFlags_None);
					igDragFloat2Ex("Master Scale", &ent->master_scale.x, 0.1f, 0.01f, 10.f, "%.2f", ImGuiSliderFlags_None);
					igDragInt("Zsort", &ent->zsort);
					igText("Layer %u", ent->layer);
					igCheckbox("hidden", &ent->hidden);
					igCheckbox("untouchable", &ent->untouchable);
					igCheckbox("Use Lighting", &ent->use_lighting);
					if (ent->sprite) {
						igColorEdit4("Color", (float *)&ent->sprite->color.r, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
					}
					_dbg_img_node(ent->sprite);
					igTreePop();
				}
			}
		}
	}
	igEnd();
}

static void _dbg_var_value(ng_value_t *value, bool filter) {
	switch (value->type) {
	case NGNull:
		igText("null");
		break;
	case NGInteger:
		igPushIDPtr(value);
		igDragInt("##integer", &value->value.integer);
		igPopID();
		break;
	case NGString:
		igText("\"%.*s\"", (int)value->value.string->size, value->value.string->data);
		break;
	case NGFloat:
		igPushIDPtr(value);
		igDragFloat("##float", &value->value.fvalue);
		igPopID();
		break;
	case NGArray: {
		ng_array_t *arr = ng_arr(*value);
		for (uint32_t i = 0; i < ng_arr_count(arr); i++) {
			ng_value_t *val = ng_arr_v_ref(arr, i);
			if (val->type == NGDictionary || val->type == NGArray) {
				igPushIDPtr(val->type == NGDictionary ? (void *)ng_dict(*val) : (void *)ng_arr(*val));
				if (igTreeNode(val->type == NGDictionary ? "{}" : "[]")) {
					_dbg_var_value(val, false);
					igTreePop();
				}
				igPopID();
			} else {
				_dbg_var_value(val, false);
			}
		}
		break;
	}
	case NGDictionary: {
		ng_dictionary_t *dict = ng_dict(*value);
		ng_dict_iter_t iter = ng_dict_iter(dict);
		ng_string_t key;
		char tmp[256];
		while (ng_dict_next(&iter, &key)) {
			snprintf(tmp, sizeof(tmp), "%.*s", (int)key.size, key.data);
			if (filter && !ImGuiTextFilter_PassFilter(&_dbg_state.vars.filter, tmp, 0))
				continue;
			ng_value_t *val = ng_dict_get_ref(dict, key);
			if (val->type == NGDictionary || val->type == NGArray || val->type == NGClosure) {
				char buf[256];
				snprintf(buf, sizeof(buf), "%.*s = %s", (int)key.size, key.data, val->type == NGDictionary ? "{}" : val->type == NGArray ? "[]"
																																		 : "(closure)");
				if (igTreeNode(buf)) {
					_dbg_var_value(val, false);
					igTreePop();
				}
			} else {
				igText("%.*s = ", (int)key.size, key.data);
				igSameLine();
				_dbg_var_value(val, false);
			}
		}
		break;
	}
	case NGClosure: {
		dink_func_closure_t *closure = ng_func(*value);
		igPushIDPtr(closure);
		if (igTreeNode("(this)")) {
			_dbg_var_value(&closure->table, false);
			igTreePop();
		}
		igPopID();
		break;
	}
	case NGPoint: {
		ng_point_t point = ng_pt(*value);
		igText("POINT(%.1f, %.1f)", point.x, point.y);
		break;
	}
	case NGNatFunction:
		igText("(native function: %.*s)", state->vm.nat_funcs.data[value->value.integer].name.size, state->vm.nat_funcs.data[value->value.integer].name.data);
		break;
	case NGNatPtr:
		igText("(native pointer: 0x%p)", value->value.nat_ptr);
		break;
	default:
		igText("(unknown type)");
		break;
	}
}

static void dbg_add_var(ng_string_t name, ng_value_t value) {
	for (uint32_t i = 0; i < _dbg_state.vars.count; i++) {
		if (str_equals(_dbg_state.vars.data[i].name, name)) {
			return;
		}
	}
	if (_dbg_state.vars.count >= 256)
		return;
	_dbg_state.vars.data[_dbg_state.vars.count++] = (_dbg_var_t){name, value};
}

static void _dbg_remove_var(ng_string_t name) {
	for (uint32_t i = 0; i < _dbg_state.vars.count; i++) {
		if (str_equals(_dbg_state.vars.data[i].name, name)) {
			if (i != 0) {
				_dbg_state.vars.data[i] = _dbg_state.vars.data[_dbg_state.vars.count - 1];
			}
			_dbg_state.vars.count--;
			return;
		}
	}
}

static void dbg_var(ng_string_t name, ng_value_t value) {
	bool var_open = true;
	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	char buf[256];
	snprintf(buf, sizeof(buf), "Watch %.*s", (int)name.size, name.data);
	if (igBegin(buf, &var_open, 0)) {
		ImGuiTextFilter_Draw(&_dbg_state.vars.filter, "Filter (\"incl,-excl\") (\"error\")", 180);
		_dbg_var_value(&value, true);
	}
	if (!var_open) {
		_dbg_remove_var(name);
	}
	igEnd();
}

static void dbg_vars(void) {
	for (uint32_t i = 0; i < _dbg_state.vars.count; i++) {
		ng_string_t name = _dbg_state.vars.data[i].name;
		dbg_var(name, _dbg_state.vars.data[i].value);
	}
}

static const char *_dbg_img_type_name(ng_game_image_type_t type) {
	switch (type) {
	case IMG_IMAGE:
		return "Image";
	case IMG_TEXT:
		return "Text";
	case IMG_SHAPE:
		return "Shape";
	case IMG_SPINE:
		return "Spine";
	case IMG_LINE:
		return "Line";
	case IMG_ANIM_SPRITE:
		return "AnimSprite";
	default:
		return "Unknown";
	}
}

static ng_string_t dbg_img_name(ng_game_image_t *image) {
	ng_string_t s = {0, 0};
	if (image->type == IMG_IMAGE && image->image && image->image->ss_img) {
		s = image->image->ss_img->name;
	} else if (image->type == IMG_TEXT) {
		s = image->text->text;
	}
	return s;
}

static void _dbg_img_node(ng_game_image_t *image) {
	if (!image || image->deleted)
		return;
	ng_string_t s = {0, 0};
	if (image->type == IMG_IMAGE && image->image && image->image->ss_img) {
		s = image->image->ss_img->name;
	} else if (image->type == IMG_TEXT) {
		s = image->text->text;
	}

	igPushIDPtr(image);
	char buf[256];
	snprintf(buf, sizeof(buf), "Image %p (%.*s)", image, (int)s.size, s.data);
	if (igTreeNode(buf)) {
		igText("Type: %s", _dbg_img_type_name(image->type));
		igDragInt("Sort", &image->sort);
		igDragFloat2("Position", &image->pos.x);
		igDragFloat2("Origin", &image->origin.x);
		igDragFloat2Ex("Scale", &image->scale.x, 0.1f, 0.01f, 10.f, "%.2f", ImGuiSliderFlags_None);
		igDragFloat("Rotation", &image->rotation);
		if (image->type == IMG_TEXT) {
			igSeparator();
			igText("Font name: %.*s", (int)image->text->font->name.size, image->text->font->name.data);
			igText("Font size: %.1f", image->text->font->size);
		} else if (image->type == IMG_SHAPE) {
			igSeparator();
			igDragFloat("Radius", &image->shape.radius);
			igDragFloat2("Pos1", &image->shape.rect.x1);
			igDragFloat2("Pos2", &image->shape.rect.x2);
		} else if (image->type == IMG_LINE) {
			igSeparator();
			igDragFloat("Line width", &image->line.width);
			igDragFloat2("P1", &image->line.p1.x);
			igDragFloat2("P2", &image->line.p2.x);
		}
		igColorEdit4("Color picker", (float *)&image->color.r, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
		igCheckbox("hidden", &image->hidden);
		igSameLine();
		igCheckbox("untouchable", &image->untouchable);
		ng_point_t size = img_size(image);
		igText("Image size: %.0fx%.0f", size.x, size.y);
		for (uint32_t i = 0; i < state->gfx.images.count; i++) {
			ng_game_image_t *child = state->gfx.images.data[i];
			if (!child->hidden && !child->deleted && child->parent == image) {
				_dbg_img_node(child);
			}
		}
		igTreePop();
	}
	igPopID();
}

static void dbg_fonts(void) {
	static bool fonts_open = true;

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Fonts", &fonts_open, 0)) {
		igText("Num fonts: %d", state->fonts.count);
		if (igBeginTable("Fonts", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg)) {
			igTableSetupColumnEx("Name", 0, 200, 0);
			igTableSetupColumnEx("Size", 0, 40, 0);
			igTableHeadersRow();
			for (uint32_t i = 0; i < state->fonts.count; i++) {
				ng_font_t *font = &state->fonts.data[i];
				igTableNextRow();
				igTableNextColumn();
				igText("%.*s", (int)font->name.size, font->name.data);
				igTableNextColumn();
				igText("%.1f", font->size);
			}
			igEndTable();
		}
	}
	igEnd();
}

static void dbg_images(void) {
	static bool images_open = true;

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("UI Images", &images_open, 0)) {
		for (uint32_t i = 0; i < ng_shlenu(state->cache.images); i++) {
			ng_image_entry_t *entry = &state->cache.images[i];
			ng_string_t name = entry->key;
			float age = state->game.game_time - entry->value.access_time;
			color_t color;
			if (age < 2) {
				color = (color_t){1, 1, 1, 1};
			} else if (age < 3) {
				color = ps_lerp_color((color_t){1, 1, 1, 1}, (color_t){1, 165.0 / 255, 0, 1}, (age - 2) / (3 - 2));
			} else if (age < 6) {
				color = ps_lerp_color((color_t){1, 165.0 / 255, 0, 1}, (color_t){1, 0, 0, 1}, (age - 3) / (6 - 3));
			} else {
				color = (color_t){1, 0, 0, 1};
			}
			igTextColored((ImVec4){color.r, color.g, color.b, color.a}, "%.*s: %.2f", (int)name.size, name.data, age);
		}
		igSeparator();
		for (uint32_t i = 0; i < state->gfx.images.count; i++) {
			ng_game_image_t *image = state->gfx.images.data[i];
			if (!image->parent && !image->deleted) {
				_dbg_img_node(image);
			}
		}
		igSeparator();
		for (uint32_t i = 0; i < state->scene.buttons.count; i++) {
			ng_button_t *button = state->scene.buttons.data[i];
			if (button->deleted || !button->img || button->img->deleted || !button->parent || button->parent->deleted)
				continue;
			ng_string_t s = dbg_img_name(button->img);
			ng_string_t ps = dbg_img_name(button->parent);
			igText("Button %p for image %p (%.*s) parent %p (%.*s) zsort %d", button, button->img, (int)s.size, s.data, button->parent, (int)ps.size, ps.data, button->zsort);
		}
	}
	igEnd();
}

static void dbg_room(void) {
	static bool room_open = true;

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Room info", &room_open, 0)) {
		if (state->scene.room) {
			igText("Room: %.*s(%u)", (int)state->scene.room->name.size, state->scene.room->name.data, state->scene.room->id);
			igSameLine();
			if (igSmallButton("Table...")) {
				dbg_add_var(state->scene.room->name, state->scene.room->table);
			}
		}
		if (!state->hover_entity) {
			igText("Entity hover: (none)");
		} else {
			igText("Entity hover: %.*s", (int)state->hover_entity->key.size, state->hover_entity->key.data);
		}
		if (!state->hover_image) {
			igText("Image hover: (none)");
		} else {
			ng_string_t s = dbg_img_name(state->hover_image);
			igText("Image hover: %.*s", (int)s.size, s.data);
		}
		if (state->hover_button) {
			ng_string_t s = {0, 0};
			ng_game_image_t *image = state->hover_button->img;
			if (image) {
				if (image->type == IMG_IMAGE && image->image && image->image->ss_img) {
					s = image->image->ss_img->name;
				} else if (image->type == IMG_TEXT) {
					s = image->text->text;
				}
				igText("Button hover: %p (%.*s)", image, (int)s.size, s.data);
			} else {
				igText("Button hover: %p", state->hover_button);
			}
		} else {
			igText("Button hover: (none)");
		}
		igText("Game time: %.1f", state->game.game_time);
		igSameLine();
		if (igSmallButton("x0")) {
			state->game.game_speed = 0.0f;
		}
		igSameLine();
		if (igSmallButton("x0.25")) {
			state->game.game_speed = 0.25f;
		}
		igSameLine();
		if (igSmallButton("x1")) {
			state->game.game_speed = 1.0f;
		}
		igSameLine();
		if (igSmallButton("x5")) {
			state->game.game_speed = 5.0f;
		}
		igSameLine();
		if (igSmallButton("x10")) {
			state->game.game_speed = 10.0f;
		}
		igSameLine();
		if (igSmallButton("x25")) {
			state->game.game_speed = 25.0f;
		}
		igCheckbox("Snap camera", &state->scene.snap_camera);
		igCheckbox("Camera detached", &state->scene.camera_detached);
		igDragFloat2("Camera pos", &state->scene.camera_position.x);
		igDragFloatEx("Camera zoom", &state->scene.camera_zoom_motor.float_value, 0.01f, 0.0f, 10.0f, "%.1f", ImGuiSliderFlags_None);
		igInputScalar("Input state", ImGuiDataType_U8, &state->game.input_state);
		igText("Screen pos: %.1f, %.1f", state->cursor.pos.x, state->cursor.pos.y);
		ng_point_t room_pos = screen_to_room(state->cursor.pos, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE);
		igText("Room pos: %.1f, %.1f", room_pos.x, room_pos.y);
		igCheckbox("Show hotspot", &state->debug.show_hotspot);
		igCheckbox("Show path", &state->debug.show_path);
		igCheckbox("Ignore walkbox set", &state->debug.ignore_walkbox_set);
		igColorEdit4("Fade color", &state->room_fade_color_motor.color_value.r, 0);
		igColorEdit4("Scene Fade color", &state->scene.master_fade_color_motor.color_value.r, 0);
		{
			static color_t lightning_color = {0.82f, 1.0f, 1.0f, 1.0f};
			static float lightning_intensity = 4.0f;
			static float lightning_flicker = 50.0f;
			static float lightning_time = 0.5f;
			igColorEdit4("Lightning color", &lightning_color.r, 0);
			igDragFloatEx("Lightning intensity", &lightning_intensity, 0.1f, 0.0f, 10.0f, "%.2f", 0);
			igDragFloatEx("Lightning flicker", &lightning_flicker, 0.1f, 0.0f, 100.0f, "%.2f", 0);
			igDragFloatEx("Lightning time", &lightning_time, 0.01f, 0.0f, 5.0f, "%.2f", 0);
			if (igSmallButton("Flash lightning")) {
				scene_overlay_lightning(lightning_color, lightning_intensity, lightning_flicker, lightning_time);
			}
		}
		if (state->scene.room) {
			igColorEdit4("Room overlay color", &state->scene.room_overlay_color.r, 0);
			igText("Room bounds: %d,%d x %d,%d", (int)state->scene.room->room_bounds.x1, (int)state->scene.room->room_bounds.y1, (int)rect_width(state->scene.room->room_bounds), (int)rect_height(state->scene.room->room_bounds));
			igText("Room layers:");
			for (int32_t layer = MAX_LAYERS - 1; layer >= 0; layer--) {
				if (!state->scene.room->layer_images[layer])
					continue;
				char name[256];
				snprintf(name, sizeof(name), "Hide %s %d", layer >= 5 ? "Background" : "Foreground", layer - 5);
				if (igTreeNode(name)) {
					igCheckbox("Hide", &state->scene.room->layer_hidden[layer]);
					igDragFloat2("Parallax", &state->scene.room->layer_parallax[layer].x);
					igDragFloat2("Offset", &state->scene.room->layer_offset[layer].x);
					igText("Fit: %s", state->scene.room->layer_fit[layer] == FIT_X ? "X" : "None");
					igTreePop();
				}
			}
			for (uint32_t i = 0; i < state->scene.room->walkboxes.walkboxes_count; i++) {
				char buf[64];
				walkbox_t *wb = &state->scene.room->walkboxes.walkboxes[i];
				if (wb->name.size) {
					snprintf(buf, sizeof(buf), "Walkbox %.*s hidden", (int)wb->name.size, wb->name.data);
				} else {
					snprintf(buf, sizeof(buf), "Walkbox %d hidden", i);
				}
				if (igCheckbox(buf, &wb->hidden)) {
					state->scene.room->walkboxes.needs_glue_walkboxes = 1;
					state->scene.room->walkboxes.needs_build_graph = 1;
				}
			}
			igColorEdit3("Ambient Light", &state->scene.room->ambient_light.r, 0);
			for (uint32_t i = 0; i < MAX_LIGHTS; i++) {
				ng_light_t *light = &state->scene.room->lights[i];
				igPushIDInt(i);
				char buf[64];
				snprintf(buf, sizeof(buf), "Light %d", i);
				if(igCollapsingHeader(buf, 0)) {
					igCheckbox("Enabled", &light->enabled);
					igDragFloat2("Position", &light->pos.x);
					igColorEdit3("Color", &light->color.r, 0);
					igColorEdit3("Color1", &light->color1.r, 0);
					igColorEdit3("Color2", &light->color2.r, 0);
					igDragFloat("Inner radius", &light->inner_radius);
					igDragFloat("Outer radius", &light->outer_radius);
					igDragFloat("Rate", &light->rate);
					igDragFloat("Rate countdown", &light->rate_countdown);
					igDragFloat("Brightness", &light->brightness);
					igDragFloat("Clipping Rect X1", &light->clipping_rect.x1);
					igDragFloat("Clipping Rect Y1", &light->clipping_rect.y1);
					igDragFloat("Clipping Rect X2", &light->clipping_rect.x2);
					igDragFloat("Clipping Rect Y2", &light->clipping_rect.y2);
				}
				igPopID();
			}
		}
	}
	igEnd();
}

static ng_string_t bk_to_str(dink_thread_t *t) {
	switch (t->break_kind) {
	case BK_NONE:
		return NG_STRING("NONE");
	case BK_TIME:
		return NG_STRING("TIME");
	case BK_FRAMES:
		return NG_STRING("FRAMES");
	case BK_RUNNING:
		return NG_STRING("RUNNING");
	case BK_ANIMATING:
		return NG_STRING("ANIMATING");
	case BK_YACKING:
		return NG_STRING("YACKING");
	case BK_TALKING:
		return NG_STRING("TALKING");
	case BK_CUTSCENE:
		return NG_STRING("CUTSCENE");
	case BK_WALKING:
		return NG_STRING("WALKING");
	case BK_UNTIL_EVENT:
		return NG_STRING("UNTIL_EVENT");
	case BK_INPUT_OFF:
		return NG_STRING("INPUT_OFF");
	case BK_CAMERA:
		return NG_STRING("CAMERA");
	case BK_SOUND:
		return NG_STRING("SOUND");
	}
	return NG_STRING("?");
}

static void dbg_threads(void) {
	static bool threads_open = true;
	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Threads", &threads_open, 0)) {
		if (igBeginTable("Threads", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg)) {
			igTableSetupColumnEx("Type", 0, 40, 0);
			igTableSetupColumnEx("Id", 0, 100, 0);
			igTableSetupColumnEx("Name", 0, 200, 0);
			igTableSetupColumnEx("Filename", 0, 200, 0);
			igTableSetupColumnEx("Break", 0, 100, 0);
			igTableHeadersRow();
			for (size_t i = 0; i < state->vm.threads.count; i++) {
				dink_thread_t *thread = &state->vm.threads.data[i];
				if (thread->state == THREAD_DEAD || !thread->closure)
					continue;
				igTableNextRow();
				igTableNextColumn();
				igText("%s", thread->global ? "global" : "local");
				igTableNextColumn();
				igText("%5u", thread->id);
				igTableNextColumn();
				igText("%.*s (%.*s)", (int)thread->closure->func->name.size, thread->closure->func->name.data, (int)thread->closure->func->uid.size, thread->closure->func->uid.data);
				igTableNextColumn();
				igText("%.*s:%u", (int)thread->closure->func->script_name.size, thread->closure->func->script_name.data, thread->closure->pc);
				igTableNextColumn();
				ng_string_t break_kind = bk_to_str(thread);
				igText("%.*s", break_kind.size, break_kind.data);
			}
			igEndTable();
		}
	}
	igEnd();
}

static void dbg_backend_gfx(void) {
	if (igBeginMainMenuBar()) {
		backend_debug_menu();
		igText("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / igGetIO()->Framerate, igGetIO()->Framerate);
		igEndMainMenuBar();
	}
	backend_debug_draw();
}

static void dbg_actors(void) {
	static bool actors_open = true;

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Actors", &actors_open, 0)) {
		for (uint32_t i = 0; i < state->entities.count; i++) {
			entity_t *e = &state->entities.data[i];
			if (e->type != ENTITY_TYPE_ACTOR || !e->spine || !e->sprite)
				continue;
			ng_string_t skin = e->spine_skin;
			ng_string_t current_name = spine_get_track(&e->sprite->spine, 0);
			if (current_name.size == 0) {
				current_name = NG_STRING("(none)");
			}
			igText("%.*s (%u): %.*s (skin: %.*s)", (int)e->key.size, e->key.data, e->id, current_name.size, current_name.data, (int)skin.size, skin.data);
		}
	}
	igEnd();
}

static void dbg_sayline(void) {
	static bool sayline_open = true;

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Sayline", &sayline_open, 0)) {
		for (uint8_t i = 0; i < MAX_SAY_LINES; i++) {
			sayline_slot_t *slot = &state->say_lines[i];
			if (slot->actor) {
				igText("#%u Actor %.*s %s: %.2f", i, (int)slot->actor->key.size, slot->actor->key.data, slot->is_talking ? "talking" : "silent", slot->time_left);
			}
		}
	}
	igEnd();
}

static void dbg_attachments(void) {
	static bool attachments_open = true;

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Attachments", &attachments_open, 0)) {
		for (uint32_t i = 0; i < state->entities.count; i++) {
			entity_t *e = &state->entities.data[i];
			if (e->type != ENTITY_TYPE_ACTOR)
				continue;

			int count = 0;
			for (uint32_t j = 0; j < MAX_ATTACHED_IMAGES; j++) {
				attached_image_t *a = &e->attached_images[j];
				if (!a->image)
					continue;
				count++;
			}

			if (count == 0)
				continue;

			igPushIDInt(i);
			igText("Actor %.*s (%u)", (int)e->key.size, e->key.data, e->id);
			for (uint32_t j = 0; j < MAX_ATTACHED_IMAGES; j++) {
				attached_image_t *a = &e->attached_images[j];
				if (!a->image)
					continue;

				igPushIDInt(j);
				ng_string_t img_name = dbg_img_name(a->image);
				igText("Attachment #%d %.*s (%u) 0x%X: %p", j, (int)img_name.size, img_name.data, j, a->flags, a->image);
				igDragFloat2("Offset", &a->offset.x);
				igPopID();
			}
			igPopID();
		}
	}
	igEnd();
}

static ng_string_t _format_size(uint64_t size) {
	uint8_t *buf_copy = ARENA_ALLOC_ARRAY(_dbg_state.dbg_arena, uint8_t, 64);
	return str_format_size((char *)buf_copy, 64, size);
}

static uint64_t _dbg_total_arena_size(arena_t *arena) {
	uint64_t total_size = 0;
	// return the total size of all arenas in the chain
	arena_t *a = arena->current;
	while (a) {
		total_size += a->size;
		a = a->prev;
	}
	return total_size;
}

static uint64_t _dbg_total_arena_used(arena_t *arena) {
	return arena_pos(arena);
}

static void _dbg_memory_line(const char *label, uint64_t used, uint64_t total) {
	ng_string_t str_used = _format_size(used);
	ng_string_t str_total = _format_size(total);
	if (total) {
		igText("%s: %.*s / %.*s (%.0f%%)", label,
			   (int)str_used.size, str_used.data,
			   (int)str_total.size, str_total.data,
			   100.0 * (double)used / (double)total);
	} else {
		igText("%s: %.*s", label, (int)str_used.size, str_used.data);
	}
}

static void _dbg_memory_line_peak(const char *label, uint64_t used, uint64_t peak) {
	ng_string_t str_used = _format_size(used);
	ng_string_t str_peak = _format_size(peak);
	igText("%s: %.*s (peak %.*s)", label, (int)str_used.size, str_used.data, (int)str_peak.size, str_peak.data);
}

static void dbg_stats(void) {
	static bool stats_open = true;
	static uint64_t peak_process_memory;
	static uint64_t peak_gc_live;
	static uint64_t peak_arena_used;

	uint64_t process_memory = os_memory_usage();
	uint64_t gc_carved = (uint64_t)gc.pages << GC_PAGE_SHIFT;
	uint64_t gc_reserved = (uint64_t)GC_MAX_PAGES << GC_PAGE_SHIFT;
	uint64_t arena_used = _dbg_total_arena_used(state->arena) + _dbg_total_arena_used(state->temp_arena) +
						  _dbg_total_arena_used(state->audio.arena) + _dbg_total_arena_used(_dbg_state.dbg_arena);
	peak_process_memory = NG_MAX(peak_process_memory, process_memory);
	peak_gc_live = NG_MAX(peak_gc_live, gc.live);
	peak_arena_used = NG_MAX(peak_arena_used, arena_used);

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Stats", &stats_open, 0)) {
		igText("Entities: %u/%u", state->entities.count, MAX_ENTITIES);
		igText("Threads: %u/%u", state->vm.threads.count, MAX_THREADS);
		igText("Rooms: %u/%u", state->rooms.count, MAX_ROOMS);
		igText("Functions: %u/%u", state->vm.dink->funcs.count, MAX_FUNCS);
		igText("Instructions: %u/%u", state->vm.dink->inst_count, MAX_INSTS);
		igText("Constants: %u/%u", state->vm.dink->const_count, MAX_CONSTS);
		igText("Animations: %u/%u", state->animation_count, MAX_ANIMATIONS);
		igText("Images: %u/%u", state->gfx.images.count, 1024);
		igText("Buttons: %u", state->scene.buttons.count);
		igText("Fonts: %u/%u", state->fonts.count, MAX_FONTS);
		igSeparator();

		_dbg_memory_line_peak("Process memory (RSS)", process_memory, peak_process_memory);

		// rolling history, one sample per second, to spot leaks at a glance
		static float mem_history[60];
		static int mem_history_offset;
		static float mem_history_last_time;
		if (state->game.game_time - mem_history_last_time >= 1.0f) {
			mem_history_last_time = state->game.game_time;
			mem_history[mem_history_offset] = (float)(process_memory / (1024.0 * 1024.0));
			mem_history_offset = (mem_history_offset + 1) % (int)NG_ARRAY_SIZE(mem_history);
		}
		igPlotLinesEx("Process memory (RSS, MB)", mem_history, (int)NG_ARRAY_SIZE(mem_history), mem_history_offset,
					  NULL, FLT_MAX, FLT_MAX, (ImVec2){0, 50}, sizeof(float));
		igSeparator();

		_dbg_memory_line("GC heap carved", gc_carved, gc_reserved);
		_dbg_memory_line("GC live", gc.live, gc_carved);
		_dbg_memory_line("GC allocated since collection", gc.allocated, gc.threshold);
		_dbg_memory_line_peak("GC live peak", gc.live, peak_gc_live);
		igText("GC collections: %llu", (unsigned long long)gc.collections);
		igSeparator();

		_dbg_memory_line("Main arena", _dbg_total_arena_used(state->arena), _dbg_total_arena_size(state->arena));
		_dbg_memory_line("Temp arena", _dbg_total_arena_used(state->temp_arena), _dbg_total_arena_size(state->temp_arena));
		_dbg_memory_line("Audio arena", _dbg_total_arena_used(state->audio.arena), _dbg_total_arena_size(state->audio.arena));
		_dbg_memory_line("Debug arena", _dbg_total_arena_used(_dbg_state.dbg_arena), _dbg_total_arena_size(_dbg_state.dbg_arena));
		_dbg_memory_line_peak("Arena used (total)", arena_used, peak_arena_used);
		igSeparator();

		uint32_t texture_count = ng_shlenu(state->cache.images);
		uint64_t texture_bytes = 0;
		for (uint32_t i = 0; i < texture_count; i++) {
			texture_bytes += state->cache.images[i].value.bytes;
		}
		ng_string_t str_textures = _format_size(texture_bytes);
		igText("Cached textures: %u (%.*s)", texture_count, (int)str_textures.size, str_textures.data);
		igText("Cached spritesheets: %u", ng_dict_count(&state->cache.spritesheets));
		igSeparator();

		ng_string_t str_state = _format_size(sizeof(*state));
		igText("sizeof(state): %.*s", (int)str_state.size, str_state.data);
		ng_string_t str_vm = _format_size(sizeof(state->vm));
		igText("sizeof(vm): %.*s", (int)str_vm.size, str_vm.data);
		ng_string_t str_say_lines = _format_size(sizeof(state->say_lines));
		igText("sizeof(say_lines): %.*s", (int)str_say_lines.size, str_say_lines.data);
		ng_string_t str_image = _format_size(sizeof(ng_game_image_t));
		igText("sizeof(ng_game_image_t): %.*s", (int)str_image.size, str_image.data);
		ng_string_t str_anim_sprite = _format_size(sizeof(ng_anim_sprite_t));
		igText("sizeof(ng_anim_sprite_t): %.*s", (int)str_anim_sprite.size, str_anim_sprite.data);
		ng_string_t str_spine = _format_size(sizeof(ng_spine_t));
		igText("sizeof(ng_spine_t): %.*s", (int)str_spine.size, str_spine.data);
		ng_string_t str_thread = _format_size(sizeof(dink_thread_t));
		igText("sizeof(dink_thread_t): %.*s", (int)str_thread.size, str_thread.data);

		if (igButton("Reset peaks")) {
			peak_process_memory = 0;
			peak_gc_live = 0;
			peak_arena_used = 0;
		}
	}
	igEnd();
}

static char* _dbg_loading_state(FMOD_STUDIO_LOADING_STATE loading_state) {
	switch(loading_state) {
		case FMOD_STUDIO_LOADING_STATE_UNLOADING:
			return "UNLOADING";
		case FMOD_STUDIO_LOADING_STATE_UNLOADED:
			return "UNLOADED";
		case FMOD_STUDIO_LOADING_STATE_LOADING:
			return "LOADING";
		case FMOD_STUDIO_LOADING_STATE_LOADED:
			return "LOADED";
		case FMOD_STUDIO_LOADING_STATE_ERROR:
			return "ERROR";
		default:
			return "UNKNOWN";
	}
}

static char* _dbg_playback_state(FMOD_STUDIO_PLAYBACK_STATE playback_state) {
	switch(playback_state) {
		case FMOD_STUDIO_PLAYBACK_PLAYING:
			return "PLAYING";
		case FMOD_STUDIO_PLAYBACK_SUSTAINING:
			return "SUSTAINING";
		case FMOD_STUDIO_PLAYBACK_STOPPED:
			return "STOPPED";
		case FMOD_STUDIO_PLAYBACK_STARTING:
			return "STARTING";
		case FMOD_STUDIO_PLAYBACK_STOPPING:
			return "STOPPING";
		default:
			return "UNKNOWN";
	}
}

static void dbg_audio(void) {
	static bool sounds_open = true;

	igSetNextWindowDockID(_dbg_state.dockspace_id, ImGuiCond_FirstUseEver);
	igSetNextWindowSize((ImVec2){520, 600}, ImGuiCond_FirstUseEver);
	if (igBegin("Sounds", &sounds_open, 0)) {
		igText("Num Sounds: %zu", ng_hmlenu(state->audio.event_cached_event_map));
		if (igBeginTable("Sounds", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg)) {
			igTableSetupColumnEx("Name", 0, 200, 0);
			igTableSetupColumnEx("Instance", 0, 40, 0);
			igTableSetupColumnEx("P. State", 0, 40, 0);
			igTableSetupColumnEx("L. State", 0, 40, 0);
			igTableSetupColumnEx("Volume", 0, 40, 0);
			igTableHeadersRow();
			
			for (uint32_t i = 0; i < ng_hmlen(state->audio.event_cached_event_map); i++) {
				event_cached_event_map_item_t *entry = &state->audio.event_cached_event_map[i];
				char path[256];
				FMOD_Studio_EventDescription_GetPath(entry->value, path, sizeof(path), 0);
				int instance_count = 0;
				FMOD_Studio_EventDescription_GetInstanceCount(entry->value, &instance_count);
				FMOD_STUDIO_LOADING_STATE loading_state;
				FMOD_Studio_EventDescription_GetSampleLoadingState(entry->value, &loading_state);
				FMOD_STUDIO_EVENTINSTANCE *instances[32];
				int instance_count_list = 0;
				FMOD_Studio_EventDescription_GetInstanceList(entry->value, instances, 32, &instance_count_list);
				
				for (uint32_t j = 0; j < instance_count_list; j++) {
					FMOD_STUDIO_PLAYBACK_STATE playback_state;
					FMOD_Studio_EventInstance_GetPlaybackState(instances[j], &playback_state);
					float volume, final_volume;
					FMOD_Studio_EventInstance_GetVolume(instances[j], &volume, &final_volume);

					igTableNextRow();
					igTableNextColumn();
					igText("%s", path);
					igTableNextColumn();
					igText("#%d", j);
					igTableNextColumn();
					igText("%s", _dbg_playback_state(playback_state));
					igTableNextColumn();
					igText("%s", _dbg_loading_state(loading_state));
					igTableNextColumn();
					igText("%.2f - %.2f", volume, final_volume);
				}
			}
			igEndTable();
		}
	}
	igEnd();

	
}

static void dbg_draw(void) {
	arena_reset(_dbg_state.dbg_arena);
	dbg_stats();
	dbg_sayline();
	dbg_console();
	dbg_images();
	dbg_fonts();
	dbg_objects();
	dbg_room_objects();
	dbg_vars();
	dbg_room();
	dbg_threads();
	dbg_backend_gfx();
	dbg_actors();
	dbg_attachments();
	dbg_audio();
}

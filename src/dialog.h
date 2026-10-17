static void scene_end_yack(void);

static void _dlg_jump_to_label(ng_string_t label) {
    if(!label.size) {
        label = NG_STRING("start");
    }
    
    state->dialog.is_done = 0;
    //state->dialog.doing_init = str_equals(label, NG_STRING("init"));

    for (uint32_t i = 0; i < state->dialog.yack.num_statements; i++) {
        yack_statement_t *s = &state->dialog.yack.statements[i];
        if (s->opcode ==  YACK_LABEL) {
            if(str_equals(label, s->param1)) {
                state->dialog.pc = i;
                return;
            }
        }
    }
}

static uint8_t _dlg_yack_error(yack_statement_t* statement, ng_string_t message) {
    fprintf(stderr, "YACK Error in dialog '%.*s' at line %d: %.*s\n", (int)state->dialog.name.size, state->dialog.name.data, statement->line, (int)message.size, message.data);
    exit(EXIT_FAILURE);
    return 0;
}

static bool evaluate_dinky_expression(yack_statement_t* statement, ng_string_t expr) {
    ng_string_t code = str_format(state->arena, "return %.*s", expr.size, expr.data);
    
    ng_value_t result = vm_exec_string(code, state->dialog.name);

    if (result.type & 0xc) {
        _dlg_yack_error(statement, NG_STRING("Exec error."));
        return false;
    }

    uint64_t val = to_int(result);
    return val != 0;
}

static float get_time(ng_string_t cond) {
    if (!cond.size) {
        return state->game.game_time + 99999.0f;
    }
    
    str_find_result_t result = str_find(cond, ':');
    if (result.found) {
        int minutes = atoi((char*)cond.data + result.index + 1);
        if (minutes > 0) {
            float expire_time = state->game.game_time + (float)(minutes * 60);
            return expire_time;
        }
    }

    return state->game.game_time + 99999.0f;
}

static bool check_time_dict(ng_value_t dict, ng_string_t key) {
    if (ng_dict_has_key(ng_dict(dict), key)) {
        float stored_time = ng_dict_float(ng_dict(dict), key);
        if (stored_time > state->game.game_time) {
            return false;
        }
    }
    return true;
}

static uint8_t _dlg_check_conditions(yack_statement_t* statement, uint32_t flags) {
    if(!statement->num_conditions) return 1;

    for (uint32_t i = 0; i < statement->num_conditions; i++) {
        ng_string_t cond = statement->conditions[i];

        if (cond.size == 0 || (cond.data[0] != '?' && cond.data[0] != '#' && cond.data[0] != '^' && cond.data[0] != '*'))  {
            if (!evaluate_dinky_expression(statement, cond)) {
                return 0;
            }
        } else  {
            char prefix = cond.data[0];
            bool is_temp = (prefix == '^' || prefix == '*');
            ng_value_t dict   = is_temp ? state->temp_first_dict : state->first_dict;

            if (!check_time_dict(dict, cond)) {
                return 0;
            }

            bool should_add = false;
            if (prefix == '?')       should_add = (flags & 1) != 0;
            else if (prefix == '#')  should_add = (flags & 2) != 0;
            else if (prefix == '^')  should_add = (flags & 1) == 0;
            else if (prefix == '*')  should_add = (flags & 2) == 0;

            if (should_add) {
                double time_val = get_time(cond);
                ng_dict_set(state->arena, ng_dict(dict), cond, ng_integer((uint32_t)time_val));
            }
        }
    }
    
    return 1;
}

static int32_t _dlg_find_label(ng_string_t label) {
    for (uint32_t i = 0; i < state->dialog.yack.num_statements; i++) {
        yack_statement_t *s = &state->dialog.yack.statements[i];
        if(s->opcode == YACK_LABEL) {
            if(str_equals(label, s->param1)) {
                return i;
            }
        }
    }
    return -1;
}

static ng_string_t dlg_expand_string(ng_string_t text) {
    return translate(state->vm.vm->arena, text).text;
}

static void yack_override_label(dialog_t* self, ng_string_t label) {
    // TODO: check this code
    for (uint32_t i = 0; i < self->yack.num_statements; i++) {
        yack_statement_t *s = &self->yack.statements[i];
        if (s->opcode == YACK_LABEL) {
            if(str_equals(label, s->param1)) {
                self->pc = i;
                return;
            }
        }
    }
}

static ng_string_t yack_expand_string(ng_string_t str) {
    if (!str.size) {
        return str;
    }

    uint8_t first_char = str.data[0];
    if (first_char == '$') {
        ng_string_t expr = (ng_string_t){str.data + 1, str.size - 1};
        ng_string_t script = str_format(state->arena, "return %.*s", (int)expr.size, expr.data);

        // const char* filename = this->_filename ? this->_filename->getCString() : "";
        // int32_t lineNumber = this->_line_number;

        ng_value_t result = vm_exec_string(script, state->dialog.name);

        if (result.type != NGString) {
            return script;
        }

        ng_string_t evaluated_str = ng_str(result);
        if (!evaluated_str.size) {
            return evaluated_str;
        }

        return evaluated_str;
    }

    if (first_char == '"') {
        return (ng_string_t){str.data + 1, str.size - 2};
    }

    return str;
}

static uint8_t _dlg_exec(void) {
    dialog_t* this = &state->dialog;
    if (this->deleted || /*this->has_error ||*/ this->showing_choices) {
        return 0;
    }

    if (this->wait_for_talking && is_talking(0)) {
        return 0;
    }

    if (this->wait_until_gametime > 0.0f && state->game.game_time < this->wait_until_gametime) {
        return 0;
    }

    while (this->pc < this->yack.num_statements) {
        if (this->pc < 0) {
            fprintf(stderr, "pc out of range (%d)\n", this->pc);
            return THREAD_ERROR;
        }

        if (this->wait_for_tid && vm_get_thread(this->wait_for_tid)) {
            return 0;
        }

        int32_t current_pc = this->pc++;
        NG_ASSERT(current_pc >= 0 && current_pc < this->yack.num_statements);
        yack_statement_t* cmd = &this->yack.statements[current_pc];

        if (!cmd) {
            continue;
        }

        this->line_number = cmd->line;

        if (cmd->opcode == 1 && is_talking(0)) {
            this->pc--;
            this->wait_for_talking = 1;
            return 0;
        }

        bool should_execute = false;
        if (cmd->opcode == YACK_IF_GOTO) {
            if (!_dlg_check_conditions(cmd, cmd->opcode - 0x12)) {
                int32_t target_pc = _dlg_find_label(cmd->param1);
                this->pc = target_pc;
                if (target_pc < 0) {
                    return _dlg_yack_error(cmd, str_format(state->arena, "Node '%.*s' not found.", (int)cmd->param1.size, cmd->param1.data));
                }
                continue;
            }
            should_execute = true;
        } 
        else if ((cmd->opcode < 100 || cmd->opcode > 150)) {
            should_execute = _dlg_check_conditions(cmd, 1);
        } else {
            should_execute = true;
        }

        if (!should_execute) {
            continue;
        }

        int32_t opcode = cmd->opcode;
        switch (opcode) {
            case YACK_ACTOR_SAY:  // SayLine
            case YACK_SAYLINE_EXPANSION: {
                  // SayLine (with expansion of variables)
                if (is_talking(0)) {
                    this->pc--;
                    this->wait_for_talking = 1;
                    return 0;
                }

                entity_t* actor = vm_get_entity_by_key(cmd->param1);
                if (!actor) {
                    ng_value_t ret = ng_dict_get(ng_dict(state->vm.vm->root_table), cmd->param1);
                    actor = vm_get_entity_by_id(to_int(ret));
                }

                if (!actor) {
                    return _dlg_yack_error(cmd, str_format(state->arena, "Actor '%.*s' not found.", (int)cmd->param1.size, cmd->param1.data));
                }

                ng_string_t text = (opcode == YACK_SAYLINE_EXPANSION) ? yack_expand_string(cmd->param2) : cmd->param2;
                ng_value_t ret = vm_call_root_func(NG_STRING("_receiveYackSayLine"), actor->table, ng_string(state->arena, text.data, text.size), 0);
                int32_t handled_by_script = to_int(ret);
                if (!handled_by_script && actor) {
                    _say_line(actor, text);
                }
                break;
            }

            case YACK_WAITFOR_TALKING: {
                // Wait for talking
                if (is_talking(0)) {
                    this->pc--;
                    return 0;
                }
                break;
            }

            case YACK_NO_OP: // NOP / Pause
                break;

            case YACK_PAUSE: {
                // Wait delay (Temporisation)
                if (is_talking(0)) {
                    this->pc--;
                    return 0;
                }

                if (!cmd->param1.size) {
                    this->wait_until_gametime = 0.0f;
                } else {
                    float duration = str_parse_f32(cmd->param1).value;
                    this->wait_until_gametime = (float)(state->game.game_time + duration);
                }
                return 0;
            }

            case YACK_REDIRECT:
            case 0xd:
                goto handle_choice_option;

            case YACK_WAIT_FOR: {
                // Wait until actor stops walking/talking
                entity_t* actor = cmd->param1.size ? vm_get_entity_by_key(cmd->param1) : 0;
                if (!cmd->param1.size || !actor) {
                    if (is_talking(0)) {
                        this->pc--;
                    }
                    return 0;
                }

                if (actor->walking_flag || (actor->talking_flag && actor->talkie_id)) {
                    this->pc--;
                }
                return 0;
            }

            case YACK_EMIT_CODE:  {
                if (cmd->param1.size) {
                    this->wait_for_tid = vm_exec_string_in_thread(cmd->param1);
                    if (this->deleted) {
                        return 0;
                    }
                }
                break;
            }

            case YACK_LABEL: {
                if (this->doing_init) {
                    return _dlg_yack_error(cmd, NG_STRING("Missing ->exit on === init ==="));
                }
                break;
            }

            case YACK_GOTO: {
                // Goto / Jump Label 
                if (str_cequals(cmd->param1, "exit")) {
                    this->is_done = 1;
                    return 1;
                }

                int32_t target = _dlg_find_label(cmd->param1);
                this->pc = target;
                if (target < 0) {
                    return _dlg_yack_error(cmd, str_format(state->arena, "Node '%.*s' not found.", (int)cmd->param1.size, cmd->param1.data));
                }
                break;
            }

            case YACK_END_CHOICES: {
                 // Show Choices
                if (this->choice_count > 0) {
                    vm_call_root_func(NG_STRING("_receiveShowYackChoices"), 0);
                    this->showing_choices = 1;
                    this->choice_limit = 0;
                    return 0;
                }
                break;
            }

            case YACK_START_CHOICES: {
                // Begin Choices Block
                if (is_talking(0)) {
                    this->pc--;
                    this->wait_for_talking = 1;
                    return 0;
                }

                this->choice_count = 0;
                memset(&this->choice_redirect, 0xFF, sizeof(this->choice_redirect));

                vm_call_root_func(NG_STRING("_receiveBeginYackChoices"), 0);
                break;
            }

            case YACK_SHUTUP: {
                sayline_stop(0);
                return 0;
            }

            case YACK_PARROT: {
                this->parrot_choices = 1;
                if (cmd->param1.size) {
                    if (str_cequals(cmd->param1, "off")) {
                        this->parrot_choices = 0;
                    }
                }
                return 0;
            }

            case YACK_LIMIT: {
                // Set Choice Limit
                this->choice_limit = cmd->param1.size ? str_parse_i32(cmd->param1).value : 0;
                return 0;
            }

            case YACK_OVERRIDE: {
                // Override Label
                yack_override_label(this, cmd->param1);
                break;
            }

            default:
            handle_choice_option: {
                if (this->choice_limit == 0) {
                    this->choice_limit = 9;
                }
                int32_t limit = this->choice_limit;
                if ((opcode >= 100 && opcode <= 150) && (this->choice_count < limit || opcode == 0x6c)) {
                    if (_dlg_check_conditions(cmd, 0)) {
                        int64_t slot = (int64_t)opcode - 100;

                        if (!this->choices[slot]) {
                            this->choices[slot] = cmd;
                            this->choice_redirect[this->choice_count] = slot;

                            _dlg_check_conditions(cmd, 2);

                            ng_value_t p1 = ng_integer((int32_t)(opcode - 99));
                            ng_value_t p2 = ng_integer((int32_t)this->choice_count);

                            sayline_t sayline = parse_sayline(yack_expand_string(cmd->param1));
                            ng_value_t p3 = ng_string(state->arena, sayline.text.data, sayline.text.size);
                            ng_value_t p4 = ng_string(state->arena, cmd->param2.data, cmd->param2.size);

                            vm_call_root_func(NG_STRING("_receiveAddYackChoice"), p1, p2, p3, p4, 0);

                            if (state->game.game_running_state & 1) {
                                return 0;
                            }

                            this->choice_count++;
                        }
                    }
                }
                break;
            }
        }
    }

    this->is_done = 1;
    return 1;
}

static void dlg_start(ng_string_t name, entity_t* e1, entity_t* e2) {
    scene_end_yack();
    
    printf("dlg_start: %.*s\n", (int)name.size, name.data);

    str_find_result_t result = str_find(name, ':');

    ng_string_t buf = str_format(state->arena, "%.*s.yack", result.found ? result.index : name.size, (char*)name.data);
    ng_pack_data data = ng_packs_read_yack(buf);
    memset(&state->dialog, 0, sizeof(state->dialog));
    yack_parse(data, &state->dialog.yack);

    state->dialog.name = (ng_string_t){(uint8_t*)name.data, result.found ? result.index : name.size};
    ng_string_t node = result.found ?  (ng_string_t){(uint8_t*)name.data + result.index + 1, name.size - result.index - 1} : NG_STRING("start");

    // ng_point_t pos = { 0.0f, 0.0f };
    // scene_cancel_hover(pos);

    if(!str_cequals(node, "init")) {
        state->dialog.yack_started = 1;
        vm_call_root_func(NG_STRING("_receiveStartYack"), e1 ? e1->table : ng_null(), e2 ? e2->table : ng_null(), 0);
    }
  
    state->dialog.actor1 = e1 ? e1->key : (ng_string_t){0};
    _dlg_jump_to_label(node);
    _dlg_exec();

    if(!str_cequals(node, "init")) {
        if (state->dialog.is_done) {
            scene_end_yack();
        }
    }
}

static void dlg_update(void) {
    _dlg_exec();
}

static void dlg_end_choices(void) {
    if (!state->dialog.showing_choices) {
        return;
    }

    state->dialog.choice_count = 0;
    vm_call_root_func(NG_STRING("_receiveEndYackChoices"),0);
    state->dialog.showing_choices = 0;

    for (int i = 0; i < 50; ++i) {
        if (state->dialog.choices[i] && state->dialog.choices[i]->param1.size) {
            state->dialog.choices[i]->param1.size = 0;
        }
    }
}

static int32_t dlg_choose_choice(int32_t index) {
    if (index < 0 || index > state->dialog.choice_count) {
        fprintf(stderr, "choice %d out of range", index);
        return THREAD_ERROR;
    }

    int32_t choice_id = state->dialog.choice_redirect[index];
    if (choice_id < 0 || choice_id > 49) {
        fprintf(stderr, "choice %d out of range", choice_id);
        return THREAD_ERROR;
    }

    yack_statement_t* cmd = state->dialog.choices[choice_id];
    ng_string_t target_node_name = cmd->param2;
    int32_t next_pc = _dlg_find_label(target_node_name);
    state->dialog.pc = next_pc;

    if (next_pc < 0) {
        return _dlg_yack_error(cmd, str_format(state->arena, "Node '%.*s' not found.", target_node_name.size, (char*)target_node_name.data));
    }

    _dlg_check_conditions(cmd, 1);
    
    ng_string_t expanded_text = dlg_expand_string(cmd->param1);
    vm_call_root_func(NG_STRING("_receiveYackChoice"), ng_integer(choice_id), ng_string(state->arena, expanded_text.data, expanded_text.size), 0);

    if (state->dialog.parrot_choices && state->dialog.actor1.size)  {
        entity_t* actor = vm_get_entity_by_key(state->dialog.actor1);
        ng_value_t param_actor = actor ? actor->table : ng_null();
        ng_value_t return_value = vm_call_root_func(NG_STRING("_receiveYackSayLine"), param_actor, ng_string(state->arena, expanded_text.data, expanded_text.size), 0);

        int32_t handled_by_script = to_float(return_value);
        if (!handled_by_script && actor) {
            _say_line(actor, expanded_text);
        }
    }

    dlg_end_choices();
    return _dlg_exec();
}
static void _dlg_jump_to_label(ng_string_t label) {
    for (size_t i = 0; i < state->dialog.yack.num_statements; i++) {
        yack_statement_t *s = &state->dialog.yack.statements[i];
        if (s->opcode ==  YACK_LABEL) {
            yack_label_t lbl = yack_to_label(&state->dialog.yack, s);
            if(str_cequals(label, lbl.label)) {
                state->dialog.pc = i;
                return;
            }
        }
    }
}

static uint8_t _dlg_check_conditions(yack_statement_t* statement, uint32_t flags) {
    // TODO:
    printf("_dlg_check_conditions: Not implemented yet\n");
    return 1;
}

static int32_t _dlg_find_label(ng_string_t label) {
    for (size_t i = 0; i < state->dialog.yack.num_statements; i++) {
        yack_statement_t *s = &state->dialog.yack.statements[i];
        if(s->opcode == YACK_LABEL) {
            yack_label_t lbl = yack_to_label(&state->dialog.yack, s);
            if(str_cequals(label, lbl.label)) {
                return i;
            }
        }
    }
    return -1;
}

static uint8_t _dlg_yack_error(yack_statement_t* statement, ng_string_t message) {
    fprintf(stderr, "YACK Error at line %d: %.*s\n", statement->line, (int)message.size, message.data);
    exit(EXIT_FAILURE);
    return 0;
}

static ng_string_t dlg_expand_string(ng_string_t text) {
    return translate(state->vm.vm->arena, text).text;
}

static ng_string_t str_format(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char buffer[1024];
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    ng_string_t result = {(uint8_t*)strdup(buffer), strlen(buffer)};
    return result;
}

static void yack_override_label(dialog_t* self, const char* label) {
    // TODO: check this code
    for (size_t i = 0; i < self->yack.num_statements; i++) {
        yack_statement_t *s = &self->yack.statements[i];
        if (s->opcode == YACK_LABEL) {
            yack_label_t lbl = yack_to_label(&self->yack, s);
            if(str_cequals((ng_string_t){(uint8_t*)label, strlen(label)}, lbl.label)) {
                self->pc = i;
                return;
            }
        }
    }
}

static uint8_t _dlg_exec(void) {
    dialog_t* self = &state->dialog;
    if (self->showing_choices) {
        return 0;
    }

    if(self->wait_for_talking && !is_talking(0)) {
        return 0;
    }

    if (self->wait_until_gametime > 0 && state->game.game_time < self->wait_until_gametime) {
        return 0;
    }

    self->wait_for_talking = false;
    self->wait_until_gametime = 0;
    self->wait_for_tid = 0;

    if (self->pc >= self->yack.num_statements) {
        return 0;
    }

    while (self->pc < self->yack.num_statements) {

        if (self->wait_for_tid != 0 && vm_thread_is_running(self->wait_for_tid)) {
            return 0;
        }

        int pc = self->pc;
        self->pc++;
        yack_statement_t *s = &self->yack.statements[pc];
        NG_ASSERT(s);
        self->line_number = s->line;

        if (s->opcode == YACK_ACTOR_SAY && is_talking(0)) {
            self->pc--;
            self->wait_for_talking = 1;
            goto end_frame;
        }

        int32_t opcode = s->opcode;

        if(opcode == YACK_IF_GOTO) {
            yack_goto_t g = yack_to_goto(&self->yack, s);
            if (!_dlg_check_conditions(s, 1)) {
                int32_t target_node = _dlg_find_label(NG_STRING(g.label));
                self->pc = target_node;
                if (target_node < 0) {
                    return _dlg_yack_error(s, str_format("Node '%s' not found.", g.label));
                }
                continue;
            }
        } else {
            if (opcode < 100 || opcode > 150) {
                if (!_dlg_check_conditions(s, 1)) {
                    continue;
                }
            }

            if (self->trace) {
                printf("%s", yack_command_to_str(&self->yack, s));
            }
        }

        if(opcode >= YACK_DIALOG_CHOICE_FIRST && opcode <= YACK_DIALOG_CHOICE_LAST) {
            goto process_choice_block;
        } else {
            switch(opcode) {
                case YACK_ACTOR_SAY:
                case YACK_ASSIGN: {
                    if(is_talking(0)) {
                        self->pc--;
                        self->wait_for_talking = 1;
                        goto end_frame;
                    }
                    yack_say_t say = yack_to_say(&self->yack, s);
                    entity_t* actor = vm_get_entity_by_key((ng_string_t){(uint8_t*)say.actor, strlen(say.actor)});
                    if(!actor) {
                        return _dlg_yack_error(s, str_format("Actor '%s' not found.", say.actor));
                    }
                    ng_string_t text = (ng_string_t){(uint8_t*)say.text, strlen(say.text)};
                    if(opcode == YACK_ASSIGN) {
                        text = dlg_expand_string((ng_string_t){(uint8_t*)say.text, strlen(say.text)});
                    }

                    ng_value_t ret = vm_run_func_with_args("receiveYackSayLine", actor->table, text, 0);
                    int should_say = ng_int(ret);
                    if (!should_say && actor) {
                        say_lines(actor, text);
                    }
                    break;
                }
                case YACK_WAITFOR_TALKING: {
                    if(is_talking(0)) {
                        self->pc--;
                        goto end_frame;
                    }
                    break;
                }
                case YACK_NO_OP: {
                    break;
                }
                case YACK_PAUSE: {
                    if(is_talking(0)) {
                        self->pc--;
                        goto end_frame;
                    }
                    yack_pause_t pause = yack_to_pause(&self->yack, s);
                    self->wait_until_gametime = pause.time > 0 ? state->game.game_time + pause.time : 0;
                    goto end_frame;
                }
                case YACK_REDIRECT: {
                    goto process_choice_block;
                }
                case YACK_WAIT_FOR: {
                    yack_waitfor_t waitfor = yack_to_waitfor(&self->yack, s);
                    ng_string_t actor_key = (ng_string_t){(uint8_t*)waitfor.actor, strlen(waitfor.actor)};
                    entity_t* actor = vm_get_entity_by_key(actor_key);
                    if(!actor) {
                        if (is_talking(0)) {
                            self->pc--;
                        }
                        goto end_frame;
                    }

                    if (actor->walking_flag || (actor->talking_flag && actor->talkie_id)) {
                        self->pc--;
                        goto end_frame;
                    }
                    break;
                }
                case YACK_EMIT_CODE: {
                    yack_code_t emit = yack_to_code(&self->yack, s);
                    uint32_t tid = vm_exec_string_in_thread(NG_STRING(emit.code));
                    self->wait_for_tid = tid;

                    if (self->deleted) goto end_frame;
                    break;
                }
                case YACK_LABEL: {
                    if (self->doing_init) {
                        return _dlg_yack_error(s, NG_STRING("Missing ->exit on === init ==="));
                    }
                    break;
                }
                case YACK_GOTO: {
                    yack_goto_t g = yack_to_goto(&self->yack, s);
                    if(!strcmp(g.label, "exit")) {
                        goto end_frame;
                    }
                    int32_t target_node = _dlg_find_label(NG_STRING(g.label));
                    self->pc = target_node;
                    if (target_node < 0) {
                        return _dlg_yack_error(s, str_format("Node '%s' not found.", g.label));
                    }
                    continue;
                }
                case YACK_END_CHOICES: {
                    if(self->choice_count > 0) {
                        vm_run_with_args2("receiveShowYackChoices", 0);
                        self->showing_choices = 1;
                        self->choice_limit = 0;
                        goto end_frame;
                    }
                    break;
                }
                case YACK_START_CHOICES: {
                    if (is_talking(0)) {
                        self->pc--;
                        self->wait_for_talking = 1;
                        goto end_frame;
                    }

                    self->choice_count = 0;
                    memset(self->choice_redirect, 0xFF, sizeof(self->choice_redirect));

                    vm_run_with_args2("receiveBeginYackChoices", 0);
                    break;
                }
                case YACK_SHUTUP: {
                    sayline_stop(0);
                    goto end_frame;
                }
                case YACK_PARROT: {
                    yack_parrot_t parrot = yack_to_parrot(&self->yack, s);
                    self->parrot_choices = str_cequals(NG_STRING(parrot.enabled), "off") ? 0 : 1;
                    goto end_frame;
                }
                case YACK_LIMIT: {
                    yack_limit_t limit = yack_to_limit(&self->yack, s);
                    self->choice_limit = limit.limit;
                    goto end_frame;
                }
                case YACK_OVERRIDE: {
                    yack_override_t override = yack_to_override(&self->yack, s);
                    yack_override_label(self, override.label);
                    break;
                }
                default: {
                    return _dlg_yack_error(s, str_format("Unknown opcode %d", opcode));
                }
            } 
        }

        continue;

process_choice_block:
        {
            int choice_limit = self->choice_limit ? self->choice_limit : 9;
            self->choice_limit = choice_limit;
                    
            if (self->choice_count < choice_limit || opcode == YACK_CHOICE_OVERRIDE) {
                if (_dlg_check_conditions(s, 0)) {
                    int slot = opcode;
                    if (!self->choice_slots[slot]) {
                        self->choice_slots[slot] = s;
                        self->choice_redirect[self->choice_count] = opcode - 0x64;
                        
                        yack_choice_t choice = yack_to_choice(&self->yack, s);
                        _dlg_check_conditions(s, 2);

                        // Préparation des paramètres DinkyVM
                        ng_value_t p1 = ng_integer(opcode - 0x63);
                        ng_value_t p2 = ng_integer(self->choice_count);
                        
                        ng_string_t text_expanded = dlg_expand_string((ng_string_t){(uint8_t*)choice.text, strlen(choice.text)});
                        sayline_t say_line = parse_sayline(text_expanded);
                        
                        ng_value_t p3 = ng_string(state->arena, say_line.text.data, say_line.text.size);
                        ng_value_t p4 = ng_string(state->arena, (uint8_t*)choice.label, strlen(choice.label));

                        vm_run_with_args2("receiveAddYackChoice", p1, p2, p3, p4, 0);

                        // TODO:Check if the game is still running after executing the VM function
                        // if (state->game.game_running_state & 1) {
                        //     goto end_frame;
                        // }

                        self->choice_count++;
                    }
                }
            }
        }
    }

    self->is_done = true;
    
end_frame:
    return 1;
}

static void dlg_start(ng_string_t name, entity_t* e1, entity_t* e2) {
    printf("dlg_start: %.*s\n", (int)name.size, name.data);
    str_find_result_t result = str_find(name, ':');
    NG_ASSERT(result.found && "Invalid dialog format");

    char buf[64];
    strncpy(buf, (char*)name.data, result.index);
    buf[result.index] = '\0';
    strcat(buf, ".yack");

    ng_pack_data data = ng_packs_read_yack(buf);
    memset(&state->dialog.yack, 0, sizeof(state->dialog.yack));
    yack_parse(data, &state->dialog.yack);

    ng_string_t node = {(uint8_t*)name.data + result.index + 1, name.size - result.index - 1};
  
    if(str_cequals(node, "init")) {
        _dlg_jump_to_label(node);
        _dlg_exec();
    } else {
        // TODO:
        NG_ASSERT(0 && "Not implemented");
    }
}
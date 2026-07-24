
typedef struct yack_visitor_t {
    void (*say)(yack_t* yack, yack_say_t* say, void* data);
    void (*goto_)(yack_t* yack, yack_goto_t* goto_, void* data);
    void (*label)(yack_t* yack, yack_label_t* label, void* data);
    void (*code)(yack_t* yack, yack_code_t* code, void* data);
    void (*waitfor)(yack_t* yack, yack_waitfor_t* waitfor, void* data);
    void (*waitfortalking)(yack_t* yack, yack_waitfortalking_t* shutup, void* data);
    void (*if_goto)(yack_t* yack, yack_if_t* if_goto, void* data);
    void (*choice)(yack_t* yack, yack_choice_t* choice, void* data);
    void (*pause)(yack_t* yack, yack_pause_t* pause, void* data);
    void (*assign)(yack_t* yack, yack_assign_t* assign, void* data);
    void (*parrot)(yack_t* yack, yack_parrot_t* parrot, void* data);
    void (*limit)(yack_t* yack, yack_limit_t* limit, void* data);
    void (*override)(yack_t* yack, yack_override_t* override, void* data);
    void (*shutup)(yack_t* yack, yack_shutup_t* shutup, void* data);
    void (*unknown)(yack_t* yack, yack_statement_t* unknown, void* data);
} yack_visitor_t;

static void stream_seek(stream_t *s, int pos) { s->pos = pos; }

static int32_t read_int32(stream_t *s) {
  NG_ASSERT(s->pos < s->data.size);
  int32_t result = *(int32_t *)(s->data.data + s->pos);
  s->pos += 4;
  return result;
}

static uint8_t read_uint8(stream_t *s) {
  NG_ASSERT(s->pos < s->data.size);
  uint8_t result = *(uint8_t *)(s->data.data + s->pos);
  s->pos++;
  return result;
}

static const char *yack_get_str(const yack_t *yack, int index) {
  NG_ASSERT((index < yack->num_strings) && (index >= 0));
  return yack->strings[index];
}

static yack_label_t yack_to_label(const yack_t *yack, const yack_statement_t *statement) {
  yack_label_t label = {0};
  label.opcode = statement->opcode;
  label.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  if (statement->cond_flag > 0) {
    label.condition = yack_get_str(yack, statement->params[0]);
    label.label = yack_get_str(yack, statement->params[1]);
  } else {
    label.label = yack_get_str(yack, statement->params[0]);
  }
  return label;
}

static yack_code_t yack_to_code(const yack_t *yack, const yack_statement_t *statement) {
  yack_code_t code = {0};
  code.opcode = statement->opcode;
  code.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  if (statement->cond_flag > 0) {
    code.condition = yack_get_str(yack, statement->params[0]);
    code.code = yack_get_str(yack, statement->params[1]);
  } else {
    code.code = yack_get_str(yack, statement->params[0]);
  }
  return code;
}

static yack_goto_t yack_to_goto(const yack_t *yack, const yack_statement_t *statement) {
  yack_goto_t g = {0};
  g.opcode = statement->opcode;
  g.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  if (statement->cond_flag > 0) {
    g.condition = yack_get_str(yack, statement->params[0]);
    g.label = yack_get_str(yack, statement->params[1]);
  } else {
    g.label = yack_get_str(yack, statement->params[0]);
  }
  return g;
}

static yack_say_t yack_to_say(const yack_t *yack, const yack_statement_t *statement) {
  yack_say_t say = {0};
  say.opcode = statement->opcode;
  say.line = statement->line;
  say.actor = yack_get_str(yack, statement->params[0]);
  say.text = yack_get_str(yack, statement->params[1]);
  NG_ASSERT(statement->cond_flag<=3);
  if (statement->cond_flag > 0) {
    say.condition = yack_get_str(yack, statement->params[2]);
  }
  return say;
}

static yack_waitfor_t yack_to_waitfor(const yack_t *yack, const yack_statement_t *statement) {
  yack_waitfor_t waitfor = {0};
  waitfor.opcode = statement->opcode;
  waitfor.line = statement->line;
  waitfor.actor = yack_get_str(yack, statement->params[0]);
  NG_ASSERT(statement->cond_flag<=2);
  if (statement->cond_flag > 0) {
    waitfor.condition = yack_get_str(yack, statement->params[1]);
  }
  return waitfor;
}

static yack_if_t yack_to_else(const yack_t *yack, const yack_statement_t *statement) {
  yack_if_t e = {0};
  e.opcode = statement->opcode;
  e.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  if (statement->cond_flag > 0) {
    e.condition = yack_get_str(yack, statement->params[0]);
    e.label = yack_get_str(yack, statement->params[1]);
  } else {
    e.label = yack_get_str(yack, statement->params[0]);
  }
  return e;
}

static yack_choice_t yack_to_choice(const yack_t *yack, const yack_statement_t *statement) {
  yack_choice_t c = {0};
  c.opcode = statement->opcode;
  c.line = statement->line;
  NG_ASSERT(statement->cond_flag<=3);
  if (statement->cond_flag > 0) {
    c.condition = yack_get_str(yack, statement->params[0]);
    c.text = yack_get_str(yack, statement->params[1]);
    c.label = yack_get_str(yack, statement->params[2]);
  } else {
    c.text = yack_get_str(yack, statement->params[0]);
    c.label = yack_get_str(yack, statement->params[1]);
  }
  return c;
}

static yack_pause_t yack_to_pause(const yack_t *yack, const yack_statement_t *statement) {
  yack_pause_t p = {0};
  p.opcode = statement->opcode;
  p.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  p.time = atof(yack_get_str(yack, statement->params[0]));
  if (statement->cond_flag > 0) {
    p.condition = yack_get_str(yack, statement->params[1]);
  }
  return p;
}

static yack_assign_t yack_to_assign(const yack_t *yack, const yack_statement_t *statement) {
  yack_assign_t a = {0};
  a.opcode = statement->opcode;
  a.line = statement->line;
  NG_ASSERT(statement->cond_flag<=3);
  a.left = yack_get_str(yack, statement->params[0]);
  a.right = yack_get_str(yack, statement->params[1]);
  if (statement->cond_flag > 0) {
    a.condition = yack_get_str(yack, statement->params[2]);
  }
  return a;
}

static yack_parrot_t yack_to_parrot(const yack_t *yack, const yack_statement_t *statement) {
  yack_parrot_t p = {0};
  p.opcode = statement->opcode;
  p.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  p.enabled = yack_get_str(yack, statement->params[0]);
  if (statement->cond_flag > 0) {
    p.condition = yack_get_str(yack, statement->params[1]);
  }
  return p;
}

static yack_override_t yack_to_override(const yack_t *yack, const yack_statement_t *statement) {
  yack_override_t o = {0};
  o.opcode = statement->opcode;
  o.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  o.label = yack_get_str(yack, statement->params[0]);
  if (statement->cond_flag > 0) {
    o.condition = yack_get_str(yack, statement->params[1]);
  }
  return o;
}

static yack_shutup_t yack_to_shutup(const yack_t *yack, const yack_statement_t *statement) {
  yack_shutup_t s = {0};
  s.opcode = statement->opcode;
  s.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  s.actor = yack_get_str(yack, statement->params[0]);
  if (statement->cond_flag > 0) {
    s.condition = yack_get_str(yack, statement->params[1]);
  }
  return s;
}

static yack_limit_t yack_to_limit(const yack_t *yack, const yack_statement_t *statement) {
  yack_limit_t l = {0};
  l.opcode = statement->opcode;
  l.line = statement->line;
  NG_ASSERT(statement->cond_flag<=2);
  l.limit = atoi(yack_get_str(yack, statement->params[0]));
  if (statement->cond_flag > 0) {
    l.condition = yack_get_str(yack, statement->params[1]);
  }
  return l;
}

static yack_waitfortalking_t yack_to_waitfortalking(const yack_t *yack, const yack_statement_t *statement) {
  yack_waitfortalking_t w = {0};
  w.opcode = statement->opcode;
  w.line = statement->line;
  NG_ASSERT(statement->cond_flag<=1);
  if (statement->cond_flag > 0) {
    w.condition = yack_get_str(yack, statement->params[0]);
  }
  return w;
}

static void yack_parse(ng_pack_data data, yack_t *yack) {
  stream_t s = stream_init(data);
  if (read_uint32(&s) != 0xDCE67800)
    return;
  uint32_t offset = read_uint32(&s) + 4;
  stream_seek(&s, offset);
  uint32_t count = read_uint32(&s);
  NG_ASSERT(count < NG_MAX_STRINGS);
  for (uint32_t i = 0; i < count; i++) {
    NG_ASSERT(yack->num_strings < NG_YACK_MAX_STRINGS);
    yack->strings[yack->num_strings] = read_string(&s);
    yack->num_strings++;
  }
  stream_seek(&s, 8);
  while (1) {
    enum yack_opcode_t opcode = (enum yack_opcode_t)read_uint8(&s);
    if (!opcode)
      break;
    uint32_t line = read_uint32(&s);
    uint32_t unk = read_uint32(&s);
    uint8_t cond_flag = read_uint8(&s);
    int num_parameters = 2 + cond_flag;
    NG_ASSERT(yack->num_statements < NG_YACK_MAX_STATEMENTS);
    yack->statements[yack->num_statements] =
        (yack_statement_t){.opcode = opcode,
                           .line = line,
                           .unk = unk,
                           .cond_flag = cond_flag,
                           .num_parameters = num_parameters};
    for (int i = 0; i < num_parameters; i++) {
      yack->statements[yack->num_statements].params[i] = read_int32(&s);
    }
    yack->num_statements++;
  }
}

static void _yack_command_to_str(yack_t *yack, yack_statement_t *s, yack_visitor_t *visitor, void *data) {
  switch (s->opcode) {
    case YACK_LABEL: {
      yack_label_t label = yack_to_label(yack, s);
      visitor->label(yack, &label, data);
    } break;
    case YACK_EMIT_CODE: {
      yack_code_t code = yack_to_code(yack, s);
      visitor->code(yack, &code, data);
    } break;
    case YACK_ACTOR_SAY: {
      yack_say_t say = yack_to_say(yack, s);
      visitor->say(yack, &say, data);
    } break;
    case YACK_GOTO: {
      yack_goto_t g = yack_to_goto(yack, s);
      visitor->goto_(yack, &g, data);
    } break;
    case YACK_WAIT_FOR: {
      yack_waitfor_t w = yack_to_waitfor(yack, s);
      visitor->waitfor(yack, &w, data);
    } break;
    case YACK_IF_GOTO: {
      yack_if_t e = yack_to_else(yack, s);
      visitor->if_goto(yack, &e, data);
    } break;
    case YACK_WAITFOR_TALKING: {
      yack_waitfortalking_t w = yack_to_waitfortalking(yack, s);
      visitor->waitfortalking(yack, &w, data);
    } break;
    case YACK_PAUSE: {
      yack_pause_t p = yack_to_pause(yack, s);
      visitor->pause(yack, &p, data);
    } break;
    case YACK_ASSIGN: {
      yack_assign_t p = yack_to_assign(yack, s);
      visitor->assign(yack, &p, data);
    } break;
    case YACK_START_CHOICES:
    case YACK_END_CHOICES:
      break;
    case YACK_SHUTUP: {
      yack_shutup_t shutup = yack_to_shutup(yack, s);
      visitor->shutup(yack, &shutup, data);
    } break;
    case YACK_PARROT: {
      yack_parrot_t p = yack_to_parrot(yack, s);
      visitor->parrot(yack, &p, data);
    } break;
    case YACK_LIMIT: {
      yack_limit_t l = yack_to_limit(yack, s);
      visitor->limit(yack, &l, data);
    } break;
    case YACK_NO_OP: {
    } break;
    case YACK_OVERRIDE: {
      yack_override_t o = yack_to_override(yack, s);
      visitor->override(yack, &o, data);
    } break;
    default: {
      if(s->opcode >= YACK_DIALOG_CHOICE_FIRST && s->opcode <= YACK_DIALOG_CHOICE_LAST) {
        yack_choice_t c = yack_to_choice(yack, s);
        visitor->choice(yack, &c, data);
      } else {
        visitor->unknown(yack, s, data);
      }
    } break;
  }
}

static void yack_visit(yack_t *yack, yack_visitor_t *visitor, void *data) {
  for (size_t i = 0; i < yack->num_statements; i++) {
    yack_statement_t *s = &yack->statements[i];
    _yack_command_to_str(yack, s, visitor, data);  
  }
}

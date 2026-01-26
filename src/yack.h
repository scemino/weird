#define NG_MAX_STRINGS      1200
#define NG_MAX_STATEMENTS   2048

enum yack_opcode_t
{
    NONE = 0,
    ACTOR_SAY = 1,
    ASSIGN = 2,
    WAITFOR_TALKING = 3,
    EXIT = 4,
    PAUSE = 5,
    WAIT_FOR = 7,
    EMIT_CODE = 8,
    LABEL = 9,
    GOTO = 10,
    END_CHOICES = 11,
    START_CHOICES = 12,
	SHUTUP = 14,
    PARROT = 15,
    LIMIT = 16,
	OVERRIDE = 17,
    IF_GOTO = 19,
    DIALOG_CHOICE_1 = 100,
    DIALOG_CHOICE_2 = 101,
    DIALOG_CHOICE_3 = 102,
    DIALOG_CHOICE_4 = 103,
    DIALOG_CHOICE_5 = 104,
    DIALOG_CHOICE_6 = 105,
    DIALOG_CHOICE_7 = 106,
    DIALOG_CHOICE_8 = 107,
    DIALOG_CHOICE_9 = 108,
};

typedef struct yack_statement_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    uint32_t unk;
    uint32_t cond_flag;
    int num_parameters;
    int32_t params[16];
} yack_statement_t;

typedef struct yack_t {
    stream_t stream;
    const char* strings[NG_MAX_STRINGS];
    size_t num_strings;
    yack_statement_t statements[NG_MAX_STATEMENTS];
    size_t num_staments;
} yack_t;

typedef struct yack_label_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* label;
    const char* condition;
} yack_label_t;

typedef struct yack_code_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* code;
    const char* condition;
} yack_code_t;

typedef struct yack_goto_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* label;
    const char* condition;
} yack_goto_t;

typedef struct yack_say_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* actor;
    const char* text;
    const char* condition;
} yack_say_t;

typedef struct yack_waitfor_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* actor;
    const char* condition;
} yack_waitfor_t;

typedef struct yack_if_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* label;
    const char* condition;
} yack_if_t;

typedef struct yack_choice_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* label;
    const char* text;
    const char* condition;
} yack_choice_t;

typedef struct yack_pause_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* condition;
    double time;
} yack_pause_t;

typedef struct yack_assign_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* left;
    const char* right;
    const char* condition;
} yack_assign_t;

typedef struct yack_parrot_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* enabled;
    const char* condition;
} yack_parrot_t;

typedef struct yack_waitfortalking_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* condition;
} yack_waitfortalking_t;

typedef struct yack_limit_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    int limit;
    const char* condition;
} yack_limit_t;

typedef struct yack_override_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* label;
    const char* condition;
} yack_override_t;

typedef struct yack_exit_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* label;
    const char* condition;
} yack_exit_t;

typedef struct yack_shutup_t {
    enum yack_opcode_t opcode;
    uint32_t line;
    const char* actor;
    const char* condition;
} yack_shutup_t;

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
    void (*exit)(yack_t* yack, yack_exit_t* exit, void* data);
    void (*override)(yack_t* yack, yack_override_t* override, void* data);
    void (*shutup)(yack_t* yack, yack_shutup_t* shutup, void* data);
    void (*unknown)(yack_t* yack, yack_statement_t* unknown, void* data);
} yack_visitor_t;

static void stream_seek(stream_t *s, int pos) { s->pos = pos; }

static int32_t read_int32(stream_t *s) {
  assert(s->pos < s->data.size);
  int32_t result = *(int32_t *)(s->data.data + s->pos);
  s->pos += 4;
  return result;
}

static uint8_t read_uint8(stream_t *s) {
  assert(s->pos < s->data.size);
  uint8_t result = *(uint8_t *)(s->data.data + s->pos);
  s->pos++;
  return result;
}

const char *yack_get_str(const yack_t *yack, int index) {
  assert((index < yack->num_strings) && (index >= 0));
  return yack->strings[index];
}

static yack_label_t yack_to_label(const yack_t *yack, const yack_statement_t *statement) {
  yack_label_t label = {0};
  label.opcode = statement->opcode;
  label.line = statement->line;
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=3);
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
  assert(statement->cond_flag<=2);
  if (statement->cond_flag > 0) {
    waitfor.condition = yack_get_str(yack, statement->params[1]);
  }
  return waitfor;
}

static yack_if_t yack_to_else(const yack_t *yack, const yack_statement_t *statement) {
  yack_if_t e = {0};
  e.opcode = statement->opcode;
  e.line = statement->line;
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=3);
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
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=3);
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
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=2);
  o.label = yack_get_str(yack, statement->params[0]);
  if (statement->cond_flag > 0) {
    o.condition = yack_get_str(yack, statement->params[1]);
  }
  return o;
}

static yack_exit_t yack_to_exit(const yack_t *yack, const yack_statement_t *statement) {
  yack_exit_t e = {0};
  e.opcode = statement->opcode;
  e.line = statement->line;
  assert(statement->cond_flag<=2);
  e.label = yack_get_str(yack, statement->params[0]);
  if (statement->cond_flag > 0) {
    e.condition = yack_get_str(yack, statement->params[1]);
  }
  return e;
}

static yack_shutup_t yack_to_shutup(const yack_t *yack, const yack_statement_t *statement) {
  yack_shutup_t s = {0};
  s.opcode = statement->opcode;
  s.line = statement->line;
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=2);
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
  assert(statement->cond_flag<=1);
  if (statement->cond_flag > 0) {
    w.condition = yack_get_str(yack, statement->params[0]);
  }
  return w;
}

void yack_parse(ng_pack_data data, yack_t *yack) {
  stream_t s = stream_init(data);
  if (read_uint32(&s) != 0xDCE67800)
    return;
  uint32_t offset = read_uint32(&s) + 4;
  stream_seek(&s, offset);
  uint32_t count = read_uint32(&s);
  assert(count < NG_MAX_STRINGS);
  for (uint32_t i = 0; i < count; i++) {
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
    assert(yack->num_staments < NG_MAX_STATEMENTS);
    yack->statements[yack->num_staments] =
        (yack_statement_t){.opcode = opcode,
                           .line = line,
                           .unk = unk,
                           .cond_flag = cond_flag,
                           .num_parameters = num_parameters};
    for (int i = 0; i < num_parameters; i++) {
      yack->statements[yack->num_staments].params[i] = read_int32(&s);
    }
    yack->num_staments++;
  }
}

void yack_visit(yack_t *yack, yack_visitor_t *visitor, void *data) {
  for (size_t i = 0; i < yack->num_staments; i++) {
    yack_statement_t *s = &yack->statements[i];
    switch (s->opcode) {
    case LABEL: {
      yack_label_t label = yack_to_label(yack, s);
      visitor->label(yack, &label, data);
    } break;
    case EMIT_CODE: {
      yack_code_t code = yack_to_code(yack, s);
      visitor->code(yack, &code, data);
    } break;
    case ACTOR_SAY: {
      yack_say_t say = yack_to_say(yack, s);
      visitor->say(yack, &say, data);
    } break;
    case GOTO: {
      yack_goto_t g = yack_to_goto(yack, s);
      visitor->goto_(yack, &g, data);
    } break;
    case WAIT_FOR: {
      yack_waitfor_t w = yack_to_waitfor(yack, s);
      visitor->waitfor(yack, &w, data);
    } break;
    case IF_GOTO: {
      yack_if_t e = yack_to_else(yack, s);
      visitor->if_goto(yack, &e, data);

    } break;
	case WAITFOR_TALKING: {
      yack_waitfortalking_t w = yack_to_waitfortalking(yack, s);
      visitor->waitfortalking(yack, &w, data);

    } break;
    case DIALOG_CHOICE_1:
    case DIALOG_CHOICE_2:
    case DIALOG_CHOICE_3:
    case DIALOG_CHOICE_4:
    case DIALOG_CHOICE_5:
    case DIALOG_CHOICE_6:
    case DIALOG_CHOICE_7:
    case DIALOG_CHOICE_8:
    case DIALOG_CHOICE_9: {
      yack_choice_t c = yack_to_choice(yack, s);
      visitor->choice(yack, &c, data);
    } break;
    case PAUSE: {
      yack_pause_t p = yack_to_pause(yack, s);
      visitor->pause(yack, &p, data);
    } break;
    case ASSIGN: {
      yack_assign_t p = yack_to_assign(yack, s);
      visitor->assign(yack, &p, data);
    } break;
    case START_CHOICES:
    case END_CHOICES:
      break;
    case SHUTUP: {
	  yack_shutup_t shutup = yack_to_shutup(yack, s);
      visitor->shutup(yack, &shutup, data);
	} break;
    case PARROT: {
      yack_parrot_t p = yack_to_parrot(yack, s);
      visitor->parrot(yack, &p, data);
    } break;
    case LIMIT: {
      yack_limit_t l = yack_to_limit(yack, s);
      visitor->limit(yack, &l, data);
    } break;
	case EXIT: {
      yack_exit_t l = yack_to_exit(yack, s);
      visitor->exit(yack, &l, data);
    } break;
	case OVERRIDE: {
      yack_override_t o = yack_to_override(yack, s);
      visitor->override(yack, &o, data);
    } break;
    default:
      visitor->unknown(yack, s, data);
      break;
    }
  }
}

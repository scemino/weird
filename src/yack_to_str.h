typedef struct to_str_context_t {
    const char* data;
} to_str_context_t;

static void label_to_str(yack_t* yack, yack_label_t* label, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
    ctx->data = cstr_format("%s\n===%s===\n", (const char*)ctx->data, label->label);
}

static void code_to_str(yack_t* yack, yack_code_t* code, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
    if(code->condition)
        ctx->data = cstr_format("%sif %s\n{%s\n}", ctx->data, code->condition, code->code);
    else
        ctx->data = cstr_format("%s{ %s }\n", ctx->data, code->code);
}

static void say_to_str(yack_t* yack, yack_say_t* say, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(say->condition)
    	ctx->data = cstr_format("%sif %s\n%s: SAY(\"%s\")\n", ctx->data, say->condition, say->actor, say->text);
	else
        ctx->data = cstr_format("%s%s: SAY(\"%s\")\n", ctx->data, say->actor, say->text);
}

static void goto_to_str(yack_t* yack, yack_goto_t* goto_, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(goto_->condition)
    	ctx->data = cstr_format("%sif %s\n-> %s\n", ctx->data, goto_->condition, goto_->label);
	else
    	ctx->data = cstr_format("%s-> %s\n", ctx->data, goto_->label);
}

static void waitfor_to_str(yack_t* yack, yack_waitfor_t* waitfor, void* data) {
    to_str_context_t* ctx = (to_str_context_t*)data;
    (void)yack;
	if(waitfor->condition)
    	ctx->data = cstr_format("%sif %s\nwaitfor %s\n", ctx->data, waitfor->condition, waitfor->actor);
	else
    	ctx->data = cstr_format("%swaitfor %s\n", ctx->data, waitfor->actor);
}

static void waitfortalking_to_str(yack_t* yack, yack_waitfortalking_t* waitfor, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(waitfor->condition)
    	ctx->data = cstr_format("%sif %s\nwaitfortalking\n", ctx->data, waitfor->condition);
	else
    	ctx->data = cstr_format("%swaitfortalking\n", ctx->data);
}

static void ifgoto_to_str(yack_t* yack, yack_if_t* i, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
    if(i->condition)
        ctx->data = cstr_format("%sif %s -> %s\n", ctx->data, i->condition, i->label);
    else
    ctx->data = cstr_format("%s-> %s\n", ctx->data, i->label);
}

static void choice_to_str(yack_t* yack, yack_choice_t* c, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
    ctx->data = cstr_format("%s%d: SAY(\"%s\") -> %s [%s]\n", ctx->data, (c->opcode - YACK_DIALOG_CHOICE_FIRST)+1, c->text, c->label, c->condition);
}

static void pause_to_str(yack_t* yack, yack_pause_t* pause, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(pause->condition)
    	ctx->data = cstr_format("%sif %s\npause %f\n", ctx->data, pause->condition, pause->time);
	else
    	ctx->data = cstr_format("%spause %f\n", ctx->data, pause->time);
}

static void assign_to_str(yack_t* yack, yack_assign_t* assign, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(assign->condition)
    	ctx->data = cstr_format("%sif %s\n%s = %s\n", ctx->data, assign->condition, assign->left, assign->right);
	else
    	ctx->data = cstr_format("%s%s = %s\n", ctx->data, assign->left, assign->right);
}

static void shutup_to_str(yack_t* yack, yack_shutup_t* shutup, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
    if(shutup->condition)
    	ctx->data = cstr_format("%sif %s\nshutup %s\n", ctx->data, shutup->condition, shutup->actor);
	else
    	ctx->data = cstr_format("%sshutup %s\n", ctx->data, shutup->actor);
}

static void parrot_to_str(yack_t* yack, yack_parrot_t* parrot, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(parrot->condition)
    	ctx->data = cstr_format("%sif %s\n%s\n", ctx->data, parrot->condition, parrot->enabled);
	else
    	ctx->data = cstr_format("%s%s\n", ctx->data, parrot->enabled);
}

static void limit_to_str(yack_t* yack, yack_limit_t* limit, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(limit->condition)
    	ctx->data = cstr_format("%sif %s\nlimit %d\n", ctx->data, limit->condition, limit->limit);
	else
    	ctx->data = cstr_format("%slimit %d\n", ctx->data, limit->limit);
}

static void override_to_str(yack_t* yack, yack_override_t* override, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
	if(override->condition)
    	ctx->data = cstr_format("%sif %s\noverride %s\n", ctx->data, override->condition, override->label);
	else
    	ctx->data = cstr_format("%soverride %s\n", ctx->data, override->label);
}

static void unknown_to_str(yack_t* yack, yack_statement_t* s, void* data) {
    (void)yack;
    to_str_context_t* ctx = (to_str_context_t*)data;
    ctx->data = cstr_format("%sunknown: %d, cond_flag: %u, params=[", ctx->data, s->opcode, s->cond_flag);
    for(int j=0;j<s->num_parameters;j++) {
        if(s->params[j]!=-1) {
            ctx->data = cstr_format("%s%s, ", ctx->data, yack_get_str(yack, s->params[j]));
        }
    }
    ctx->data = cstr_cat(ctx->data, "]\n");
}

static const char* yack_to_str(yack_t* yack) {
    (void)yack;
    yack_visitor_t visitor = {
        .label = label_to_str,
        .assign = assign_to_str,
        .code = code_to_str,
        .say = say_to_str,
        .goto_ = goto_to_str,
        .waitfor = waitfor_to_str,
        .if_goto = ifgoto_to_str,
        .choice = choice_to_str,
        .pause = pause_to_str,
        .shutup = shutup_to_str,
        .parrot = parrot_to_str,
        .limit = limit_to_str,
		.override = override_to_str,
		.waitfortalking = waitfortalking_to_str,
        .unknown = unknown_to_str
    };
    to_str_context_t ctx = {
        .data = cstr("")
    };
    yack_visit(yack, &visitor, &ctx);
    return ctx.data;
}

static const char* yack_command_to_str(yack_t *yack, yack_statement_t *s) {
  yack_visitor_t visitor = {
        .label = label_to_str,
        .assign = assign_to_str,
        .code = code_to_str,
        .say = say_to_str,
        .goto_ = goto_to_str,
        .waitfor = waitfor_to_str,
        .if_goto = ifgoto_to_str,
        .choice = choice_to_str,
        .pause = pause_to_str,
        .shutup = shutup_to_str,
        .parrot = parrot_to_str,
        .limit = limit_to_str,
		.override = override_to_str,
		.waitfortalking = waitfortalking_to_str,
        .unknown = unknown_to_str
    };
    to_str_context_t ctx = {
        .data = cstr("")
    };
    _yack_command_to_str(yack, s, &visitor, &ctx);
    return ctx.data;
}
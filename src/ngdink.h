#define NG_PARAM1(inst)  (inst>>7)
#define NG_PARAM2(inst)  (inst>>0x0F)
#define NG_PARAM3(inst)  (inst>>0x17)
#define NG_OP(inst) ((enum dink_opcode_t)(inst & 0x3F))

static stream_t stream_init(ng_pack_data data) {
  return (stream_t){.data = data, .pos = 0};
}

static uint32_t read_uint32(stream_t *s) {
  NG_ASSERT(s->pos + 4 <= s->data.size);
  uint32_t result;
  memcpy(&result, s->data.data + s->pos, sizeof result);
  s->pos += 4;
  return result;
}

static uint16_t read_uint16(stream_t *s) {
  NG_ASSERT(s->pos + 2 <= s->data.size);
  uint16_t result;
  memcpy(&result, s->data.data + s->pos, sizeof result);
  s->pos += 2;
  return result;
}

static const char* read_string(stream_t *s) {
  NG_ASSERT(s->pos < s->data.size);
  uint8_t *ptr = s->data.data + s->pos;
  uint32_t len = (uint32_t)strlen((const char*)ptr);
  s->pos +=  len + 1;
  return (const char*)ptr;
}

static void _dink_parse_func(arena_t* arena, ng_pack_data data, dink_func_t* func) {
	stream_t s = stream_init(data);
	while(s.pos < s.data.size) {
		uint32_t tag = read_uint32(&s);
		switch (tag) {
			case 0x7F46a125: {
				// 0 1 401
                /* uint32_t unk1 = */read_uint32(&s);
                /* uint32_t unk2 = */read_uint32(&s);
                /* uint16_t unk3 = */read_uint16(&s);
				break;
			}
			case 0x16F94B62: { // functions
				uint32_t len = read_uint32(&s);
				uint32_t end = s.pos + len;
				const char* name = read_string(&s);
				func->uid = NG_STRING(name);
				name = read_string(&s);
				func->name = NG_STRING(name);
				name = read_string(&s);
				func->script_name = NG_STRING(name);
				uint32_t t = read_uint32(&s);
				func->param_count = (t & 0xFF);
				func->param_defaults.count = ((t>>8) & 0xFF);
				func->local_count = ((t>>16) & 0xFF);
				func->uses_upvars = ((t>>24) & 0xFF);
				/* uint32_t num_const = */read_uint32(&s);
				if(func->param_defaults.count > 0) {
					NG_ASSERT(func->param_defaults.count < MAX_PARAM_DEFAULTS);
					for (size_t i = 0; i < func->param_defaults.count; i++) {
						func->param_defaults.data[i] = read_uint32(&s);						
					}
				}
				uint8_t marker = s.data.data[s.pos++];
				NG_ASSERT(marker == 0xFF);
				NG_ASSERT(s.pos == end);
				s.pos = end;
				break;
			}
			case 0x983f1cfa: { // strings
				uint32_t len = read_uint32(&s);
				func->strings = (ng_pack_data){
					.data = s.data.data + s.pos,
					.size = len
				};
				s.pos += len;
				break;
			}
			case 0x62D34042: { // line infos
				uint32_t len = read_uint32(&s);
				// skip for now, we don't need line infos
				s.pos += len;
				break;
			}
			case 0xfd4bc33a: { // consts
				uint32_t len = read_uint32(&s);
				uint32_t end = s.pos + len;
				func->consts.count = 0;
				func->consts.start = state->vm.dink->const_count;
				while(s.pos < end) {
					NG_ASSERT(state->vm.dink->const_count < MAX_CONSTS);
					uint32_t type = read_uint32(&s);
					uint32_t value = read_uint32(&s);
					func->consts.count++;
					switch(type) {
						case 0x102:
						state->vm.dink->consts[state->vm.dink->const_count++] = ng_integer((int32_t)value);
						break;
						case 0x103:
						state->vm.dink->consts[state->vm.dink->const_count++] = ng_float(*(float*)(uint32_t*)(&value));
						break;
						case 0x204:
						state->vm.dink->consts[state->vm.dink->const_count++] = NG_STR(arena, (const char*)(func->strings.data + value));
						break;
						default:
						NG_ASSERT(0 && "Unknown const type");
						break;
					}
				}
				NG_ASSERT(s.pos == end);
				break;
			}
			case 0x55ed4d1d: { // instructions
				uint32_t len = read_uint32(&s);
				uint32_t end = s.pos + len;
				func->insts.count = len / sizeof(uint32_t);
				func->insts.start = state->vm.dink->inst_count;
				func->insts.count = func->insts.count;
				memcpy(state->vm.dink->insts + state->vm.dink->inst_count, s.data.data + s.pos, len);
				state->vm.dink->inst_count += func->insts.count;
				
				s.pos = end;
				break;
			}
			case 0x470DA31C: { // end marker
				uint32_t len = read_uint32(&s);
				NG_ASSERT(len == 0);
				return;
			}
			default: {
				uint32_t len = read_uint32(&s);
				NG_ASSERT(len == 0);
				s.pos += len;
				break;
			}
		}
	}
}

static uint32_t dink_parse_funcs(arena_t* arena, ng_pack_data data, dink_func_t* out_funcs, uint32_t max_out) {
  stream_t s = stream_init(data);
  uint32_t count = 0;
  while(s.pos < s.data.size) {
    if (read_uint32(&s) != 0x3441789C)
      return 0;
    uint32_t data_length = read_uint32(&s);
    ng_pack_data func_data = {.data = s.data.data + s.pos, .size = data_length};
    NG_ASSERT(count < max_out);
    dink_func_t* func = &out_funcs[count++];
    _dink_parse_func(arena, func_data, func);
    s.pos += data_length;
  }
  return count;
}

static dink_t* dink_parse(arena_t* arena, ng_pack_data data) {
  stream_t s = stream_init(data);
  dink_t* dink = ARENA_ALLOC(arena, dink_t);
  dink->funcs.count = 0;
  state->vm.dink = dink;

  while(s.pos < s.data.size) {
	if (read_uint32(&s) != 0x3441789C)
		return 0;
	uint32_t data_length = read_uint32(&s);
	ng_pack_data func_data = {.data = s.data.data + s.pos, .size = data_length};
	NG_ASSERT(dink->funcs.count < MAX_FUNCS);
	dink_func_t* func = &dink->funcs.data[dink->funcs.count++];
	_dink_parse_func(arena, func_data, func);
	s.pos += data_length;
  }
  return dink;
}

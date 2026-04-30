#define MAX_FUNCS 8192
#define MAX_STRINGS 512
#define MAX_INST_SEGMENTS 4096
#define MAX_CONSTS 512
#define MAX_INSTS 4096
#define MAX_PARAM_DEFAULTS 8

#define NG_PARAM1(inst)  ((inst)>>7)
#define NG_PARAM2(inst) (((inst)>>0x0F) & 0xFF)
#define NG_PARAM3(inst) ((inst)>>0x17)
#define NG_OP(inst) ((enum dink_opcode_t)((inst) & 0x3F))

typedef enum dink_opcode_t {
	OP_NOP = 0x00,
	OP_PUSH_CONST = 0x01,
	OP_PUSH_NULL = 0x02,
	OP_PUSH_LOCAL = 0x03,
	OP_PUSH_UPVAR = 0x04,
	OP_PUSH_GLOBAL = 0x05,
	OP_PUSH_FUNCTION = 0x06,
	OP_PUSH_VAR = 0x07,
	OP_PUSH_GLOBALREF = 0x08,
	OP_PUSH_LOCALREF = 0x09,
	OP_PUSH_UPVARREF = 0x0A,
	OP_PUSH_VARREF = 0x0B,
	OP_PUSH_INDEXREF = 0x0C,
	OP_DUP_TOP = 0x0D,
	OP_UNOT = 0x0E,
	OP_UMINUS = 0x0F,
	OP_UONECOMP = 0x10,
	OP_MATH = 0x11,
	OP_LAND = 0x12,
	OP_LOR = 0x13,
	OP_INDEX = 0x14,
	OP_ITERATE = 0x15,
	OP_ITERATEKV = 0x16,
	OP_CALL = 0x17,
	OP_FCALL = 0x18,
	OP_CALLINDEXED = 0x19,
	OP_CALL_NATIVE = 0x1A,
	OP_FCALL_NATIVE = 0x1B,
	OP_POP = 0x1C,
	OP_STORE_LOCAL = 0x1D,
	OP_STORE_UPVAR = 0x1E,
	OP_STORE_ROOT = 0x1F,
	OP_STORE_VAR = 0x20,
	OP_STORE_INDEXED = 0x21,
	OP_SET_LOCAL = 0x22,
	OP_NULL_LOCAL = 0x23,
	OP_MATH_REF = 0x24,
	OP_INC_REF = 0x25,
	OP_DEC_REF = 0x26,
	OP_ADD_LOCAL = 0x27,
	OP_JUMP = 0x28,
	OP_JUMP_TRUE = 0x29,
	OP_JUMP_FALSE = 0x2A,
	OP_JUMP_TOPTRUE = 0x2B,
	OP_JUMP_TOPFALSE = 0x2C,
	OP_TERNARY = 0x2D,
	OP_NEW_TABLE = 0x2E,
	OP_NEW_ARRAY = 0x2F,
	OP_NEW_SLOT = 0x30,
	OP_NEW_THIS_SLOT = 0x31,
	OP_DELETE_SLOT = 0x32,
	OP_RETURN = 0x33,
	OP_CLONE = 0x34,
	OP_BREAKPOINT = 0x35,
	OP_REMOVED = 0x36,
	__OP_LAST__ = 0x37,
	_OP_LABEL_ = 0x38,
	_OP_COMMENT_ = 0x48,
} dink_opcode_t;

typedef struct strings_t {
	const char* data[MAX_STRINGS];
	uint32_t count;
} strings_t;

typedef struct line_info_t {
    uint32_t line;
    uint32_t from;
    uint32_t to;
} line_info_t;

typedef struct line_infos_t {
	line_info_t data[MAX_INST_SEGMENTS];
	uint32_t count;
} line_infos_t;

typedef struct dink_consts_t {
	ng_value_t data[MAX_CONSTS];
	uint32_t count;
} dink_consts_t;

typedef struct dink_insts_t {
	uint32_t data[MAX_INSTS];
	uint32_t count;
} dink_insts_t;

typedef struct dink_param_defaults_t {
	uint32_t data[MAX_PARAM_DEFAULTS];
	uint32_t count;
} dink_param_defaults_t;

typedef struct dink_func_t {
	const char* uid;
	const char* name;
	const char* script_name;
	uint8_t param_count;
	uint8_t local_count;
	uint8_t uses_upvars;
	ng_pack_data strings;
	line_infos_t line_infos;
	dink_consts_t consts;
	dink_insts_t insts;
	dink_param_defaults_t param_defaults;
} dink_func_t;

typedef struct dink_func_closure_t {
	dink_consts_t locals;
	uint32_t expect_return;
	dink_func_t* func;
	dink_func_closure_t* parent_closure;
  	uint32_t pc;
	ng_value_t table; /// the environment object
	ng_value_t enclosing_table;
} dink_func_closure_t;

typedef struct dink_funcs_t {
	dink_func_t data[MAX_FUNCS];
	uint32_t count;
} dink_funcs_t;

typedef struct dink_t {
	dink_funcs_t funcs;
} dink_t;

typedef struct stream_t {
    ng_pack_data data;
    uint32_t pos;
} stream_t;

static stream_t stream_init(ng_pack_data data) {
  return (stream_t){.data = data, .pos = 0};
}

static uint32_t read_uint32(stream_t *s) {
  assert(s->pos < s->data.size);
  uint32_t result = *(uint32_t *)(s->data.data + s->pos);
  s->pos += 4;
  return result;
}

static uint16_t read_uint16(stream_t *s) {
  assert(s->pos < s->data.size);
  uint16_t result = *(uint16_t *)(s->data.data + s->pos);
  s->pos += 2;
  return result;
}

static const char* read_string(stream_t *s) {
  assert(s->pos < s->data.size);
  uint8_t *ptr = s->data.data + s->pos;
  uint32_t len = strlen((const char*)ptr);
  s->pos +=  len + 1;
  return (const char*)ptr;
}

static const char* _dink_const_tostr(dink_func_t* func, ng_value_t local) {
	switch (local.type)
	{
		case NGInteger:
			// int
			return cstr_format("%d", ng_int(local));
		case NGFloat:
			// float
			return cstr_format("%g", ng_flt(local));
		case NGString: {
			return (const char*)ng_str(local).data;
		}
		default:
			NG_ASSERT(false);
			return "??";
	}
}

static const char* _dink_const_str(dink_func_t* func, uint32_t i) {
	if (i >= func->consts.count) return cstr_format("Invalid const: %u", i);
    return _dink_const_tostr(func, func->consts.data[i]);
}

static void _dink_parse_func(arena_t* arena, ng_pack_data data, dink_t* dink) {
	NG_ASSERT(dink->funcs.count<MAX_FUNCS);
	dink_func_t* func = &dink->funcs.data[dink->funcs.count++];
	stream_t s = stream_init(data);
	while(s.pos < s.data.size) {
		uint32_t tag = read_uint32(&s);
		switch (tag) {
			case 0x7F46a125: {
				// 0 1 401
				uint32_t unk1 = read_uint32(&s);
				uint32_t unk2 = read_uint32(&s);
				uint16_t unk3 = read_uint16(&s);
				break;
			}
			case 0x16F94B62: { // functions
				uint32_t len = read_uint32(&s);
				uint32_t end = s.pos + len;
				func->uid = read_string(&s);
				func->name = read_string(&s);
				func->script_name = read_string(&s);
				uint32_t t = read_uint32(&s);
				func->param_count = (t & 0xFF);
				func->param_defaults.count = ((t>>8) & 0xFF);
				func->local_count = ((t>>16) & 0xFF);
				func->uses_upvars = ((t>>24) & 0xFF);
				uint32_t num_const = read_uint32(&s);
				if(func->param_defaults.count>0) {
					NG_ASSERT(func->param_defaults.count<MAX_PARAM_DEFAULTS);
					for (size_t i = 0; i < func->param_defaults.count; i++) {
						func->param_defaults.data[i] = read_uint32(&s);						
					}
				}
				uint8_t marker = s.data.data[s.pos++];
				NG_ASSERT(marker==0xFF);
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
				s.pos+=len;
				break;
			}
			case 0x62D34042: { // line infos
				uint32_t len = read_uint32(&s);
				uint32_t end = s.pos + len;
				while(s.pos<end) {
					NG_ASSERT(func->line_infos.count<MAX_INST_SEGMENTS);
					func->line_infos.data[func->line_infos.count++] = (line_info_t) {
						.line = read_uint32(&s),
						.from = read_uint32(&s),
						.to = read_uint32(&s),
					};
				}
				NG_ASSERT(s.pos == end);
				break;
			}
			case 0xfd4bc33a: { // consts
				uint32_t len = read_uint32(&s);
				uint32_t end = s.pos + len;
				while(s.pos<end) {
					NG_ASSERT(func->consts.count<MAX_CONSTS);
					uint32_t type = read_uint32(&s);
					uint32_t value = read_uint32(&s);
					switch(type) {
						case 0x102:
						func->consts.data[func->consts.count++] = ng_integer((int32_t)value);
						break;
						case 0x103:
						func->consts.data[func->consts.count++] = ng_float(*(float*)(uint32_t*)(&value));
						break;
						case 0x204:
						func->consts.data[func->consts.count++] = NG_STR(arena, (const char*)(func->strings.data + value));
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
				while(s.pos<end) {
					NG_ASSERT(func->insts.count<MAX_INSTS);
					func->insts.data[func->insts.count++] = read_uint32(&s);
				}
				NG_ASSERT(s.pos == end);
				break;
			}
			case 0x470DA31C: { // end marker
				uint32_t len = read_uint32(&s);
				NG_ASSERT(len==0);
				return;
			}
			default: {
				uint32_t len = read_uint32(&s);
				NG_ASSERT(len==0);
				s.pos += len;
				break;
			}
		}
	}
}

dink_t* dink_parse(arena_t* arena, ng_pack_data data) {
  stream_t s = stream_init(data);
  dink_t* dink = ARENA_ALLOC(arena, dink_t);
  memset(dink, 0, sizeof(dink_t));

  while(s.pos < s.data.size) {
	if (read_uint32(&s) != 0x3441789C)
		return 0;
	uint32_t data_length = read_uint32(&s);
	ng_pack_data func_data = {.data = s.data.data + s.pos, .size = data_length};
	_dink_parse_func(arena, func_data, dink);
	s.pos += data_length;
  }
  return dink;
}

uint32_t _dink_get_line(dink_func_t* func, uint32_t inst_index) {
	for(uint32_t i=0; i<func->line_infos.count; i++) {
		line_info_t* line_info = &func->line_infos.data[i];
		if(inst_index >= line_info->from && inst_index < line_info->to) {
			return line_info->line;
		}
	}
	return 0xFFFFFFFF;
}

const char* _dink_type_to_str(ng_value_type type) {
	switch(type) {
		case NGInteger:
			return "int";
		case NGFloat:
			return "float";
		case NGString: 
			return "string";
		default:
			return cstr_format("type %x", type);
	}
}

const char* dink_func_tostr(uint32_t index, dink_t* dink) {
	dink_func_t* func = &dink->funcs.data[index];
	const char* result = cstr("");
	result = cstr_cat(result, cstr_format("const: %u, locals: %u, param_count: %u, param_def_count: %u, uses_upvars: %s\n", func->consts.count, func->local_count, func->param_count, func->param_defaults.count, func->uses_upvars?"true":"false"));
	for (uint32_t i = 0; i < func->param_defaults.count; i++) {
		uint32_t def = func->param_defaults.data[i];
		result = cstr_cat(result, cstr_format("default %02u %08x\n", i, def));
	}
	
	for(uint32_t i=0; i<func->consts.count; i++) {
		ng_value_t local = func->consts.data[i];
		result = cstr_cat(result, cstr_format("const %02u %s %s\n", i, _dink_type_to_str(local.type), _dink_const_tostr(func, local)));
	}
	uint32_t last_line = 0xFFFFFFFF;
	for(uint32_t i=0; i<func->insts.count; i++) {
		uint32_t inst = func->insts.data[i];
		// display instruction index and source code line
		uint32_t line = _dink_get_line(func, i);
		if(line != 0xFFFFFFFF && line != last_line) {
			result = cstr_cat(result, cstr_format("%04u: %04u: ", i, line));
			last_line = line;
		} else {
			result = cstr_cat(result, cstr_format("%04u:       ", i));
		}
		// display instruction byte codes
		result = cstr_cat(result, cstr_format("%08x ", NG_PARAM1(inst)));

		switch(NG_OP(inst)) {
			case OP_JUMP: {
				int jumpAmount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
				result = cstr_cat(result, cstr_format("JUMP %d\n", jumpAmount));
			}
			break;
			case OP_JUMP_FALSE: {
				int jumpAmount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
				result = cstr_cat(result, cstr_format("JUMP_FALSE %d\n", jumpAmount));
			}
			break;
			case OP_JUMP_TOPFALSE: {
				int jumpAmount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
				result = cstr_cat(result, cstr_format("JUMP_TOPFALSE %d\n", jumpAmount));
			}
			break;
			case OP_JUMP_TOPTRUE: {
				int jumpAmount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
				result = cstr_cat(result, cstr_format("JUMP_TOPTRUE %d\n", jumpAmount));
			}
			break;
			case OP_JUMP_TRUE: {
				int jumpAmount = (int)((NG_PARAM1(inst) & 0xFFFF) - 0x7FFF);
				result = cstr_cat(result, cstr_format("JUMP_TRUE %d\n", jumpAmount));
			}
			break;
			case OP_NOP:                
				result = cstr_cat(result, "NOP\n");
				break;
			case OP_RETURN:             
				result = cstr_cat(result, "RETURN\n");
				break;
			case OP_PUSH_NULL:          
				result = cstr_cat(result, "PUSH_NULL\n");
				break;
			case OP_PUSH_VAR:           
                result = cstr_cat(result, cstr_format("PUSH_VAR %s\n", _dink_const_str(func, NG_PARAM3(inst))));
				break;
			case OP_PUSH_CONST:        
                result = cstr_cat(result, cstr_format("PUSH_CONST %s\n", _dink_const_str(func, NG_PARAM3(inst))));
				break;
			case OP_PUSH_LOCAL:        
                result = cstr_cat(result, cstr_format("PUSH_LOCAL %u\n", NG_PARAM3(inst)));
				break; 
			case OP_PUSH_GLOBAL:        
                result = cstr_cat(result, cstr_format("PUSH_GLOBAL ::%s\n", _dink_const_str(func, NG_PARAM3(inst))));
				break;
			case OP_PUSH_FUNCTION:        
                result = cstr_cat(result, cstr_format("PUSH_FUNCTION %s\n", _dink_const_str(func, NG_PARAM3(inst))));
				break;
			case OP_PUSH_GLOBALREF:        
                result = cstr_cat(result, cstr_format("PUSH_GLOBALREF &::%s\n", _dink_const_str(func, NG_PARAM3(inst))));
				break;
			case OP_PUSH_LOCALREF:        
                result = cstr_cat(result, cstr_format("PUSH_LOCALREF &%s\n", _dink_const_str(func, NG_PARAM3(inst))));
				break;
			case OP_PUSH_VARREF:
				result = cstr_cat(result, cstr_format("PUSH_VARREF &%s\n", _dink_const_str(func, NG_PARAM3(inst))));
				break;
			case OP_PUSH_INDEXREF:
                result = cstr_cat(result, "PUSH_INDEXREF\n");
				break;
			case OP_POP:
                result = cstr_cat(result, "POP\n");
				break;
			case OP_DUP_TOP:
				result = cstr_cat(result, "DUP_TOP\n");
				break;
			case OP_UNOT:
				result = cstr_cat(result, "UNOT\n");
				break;
			case OP_UMINUS:
				result = cstr_cat(result, "UMINUS\n");
				break;
			case OP_UONECOMP:
				result = cstr_cat(result, "UONECOMP\n");
				break;
			case OP_CALL:
				result = cstr_format("%sCALL %d\n", result, NG_PARAM3(inst));
				break;
			case OP_CALL_NATIVE:
				result = cstr_format("%sCALL_NATIVE %u %u\n", result, NG_PARAM1(inst), NG_PARAM3(inst));
				break;
			case OP_FCALL_NATIVE:
				result = cstr_format("%sFCALL_NATIVE %u %u\n", result, NG_PARAM1(inst), NG_PARAM3(inst));
				break;
			case OP_CALLINDEXED:
				result = cstr_format("%sCALLINDEXED %d\n", result, NG_PARAM3(inst));
				break;
			case OP_FCALL:
				result = cstr_format("%sFCALL %d\n", result, NG_PARAM3(inst));
				break;
			case OP_MATH:
				result = cstr_format("%sMATH 0x%x (TODO)\n", result, NG_PARAM3(inst));
				break;
			case OP_LAND:
				result = cstr_format("%sLAND\n", result);
				break;
			case OP_LOR:
				result = cstr_format("%sLOR\n", result);
				break;
			case OP_PUSH_UPVAR:  {
					if (NG_PARAM2(inst) != 0) {
						result = cstr_format("%sPUSH_UPVAR ( local %d in Closure %d)\n", result, NG_PARAM3(inst), NG_PARAM2(inst));
					}
					result = cstr_format("%sPUSH_UPVAR %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				}
				break;
			case OP_PUSH_UPVARREF:  {
					if (NG_PARAM2(inst) != 0) {
						result = cstr_format("%sPUSH_UPVAR &( local %d in Closure %d)\n", result, NG_PARAM3(inst), NG_PARAM2(inst));
					}
					result = cstr_format("%sPUSH_UPVAR &%s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				}
				break;
			case OP_STORE_LOCAL:
                result = cstr_format("%sSTORE_LOCAL slot %u\n", result, NG_PARAM3(inst));
				break;
			case OP_STORE_ROOT:
                result = cstr_format("%sSTORE_ROOT slot %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_STORE_UPVAR:
                result = cstr_format("%sSTORE_UPVAR slot %s in Closure %u\n", result, _dink_const_str(func, NG_PARAM3(inst)), NG_PARAM2(inst));
				break;
			case OP_STORE_VAR:
                result = cstr_format("%sSTORE_VAR slot %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_SET_LOCAL:
                result = cstr_format("%sSET_LOCAL %u <-- %s\n", result, NG_PARAM2(inst), _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_NULL_LOCAL:
                result = cstr_format("%sSET_LOCAL %s <-- null\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_ADD_LOCAL:
                result = cstr_format("%sADD_LOCAL %s %s\n", result, _dink_const_str(func, NG_PARAM3(inst)), _dink_const_str(func, NG_PARAM2(inst)));
				break;
			case OP_TERNARY:
                result = cstr_format("%sTERNARY true -> %d, false -> %d\n", result, NG_PARAM3(inst) - 0x80, NG_PARAM2(inst) - 0x80);
				break;
			case OP_NEW_THIS_SLOT:
				result = cstr_format("%sNEW_THIS_SLOT slot %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_NEW_SLOT:
				result = cstr_format("%sNEW_SLOT slot %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_INDEX:
				if (((NG_PARAM1(inst) >> 1) & 1) == 0) {
					result = cstr_format("%sINDEX (stack)\n", result);
				} else {
					result = cstr_format("%sINDEX %u\n", result, NG_PARAM3(inst));
				}
				break;
			case OP_ITERATE:
				result = cstr_format("%sITERATE %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_ITERATEKV:
				result = cstr_format("%sITERATEKV %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_MATH_REF:
				result = cstr_format("%sMATH_REF %x\n", result, NG_PARAM3(inst));
				break;
			case OP_INC_REF:
				result = cstr_format("%sINC_REF %x\n", result, NG_PARAM3(inst));
				break;
			case OP_DEC_REF:
				result = cstr_format("%sDEC_REF %x\n", result, NG_PARAM3(inst));
				break;
			case OP_BREAKPOINT:
                result = cstr_format("%sBREAKPOINT %u\n", result, NG_PARAM3(inst));
				break;
			case OP_NEW_ARRAY:
                result = cstr_format("%sNEW_ARRAY %s\n", result, _dink_const_str(func, NG_PARAM3(inst)));
				break;
			case OP_NEW_TABLE:
                result = cstr_format("%sNEW_TABLE %u\n", result, NG_PARAM3(inst));
				break;
			case OP_STORE_INDEXED:
				result = cstr_format("%sSTORE_INDEXED %u\n", result, NG_PARAM3(inst));
				break;
			default:
				result = cstr_format("%sTODO: 0x%x\n", result, inst);
				break;
		}
	}
	return result;
}

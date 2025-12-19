#define MAX_FUNCS 8192
#define MAX_STRINGS 512
#define MAX_INST_SEGMENTS 4096
#define MAX_CONSTS 1024
#define MAX_INSTS 4096
#define MAX_PARAM_DEFAULTS 8

enum dink_opcode_t {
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
	UNKNOWN,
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

typedef struct dink_const_t {
	uint32_t type;
	union{
    	uint32_t value;
		float fvalue;
	};
} dink_const_t;

typedef struct dink_consts_t {
	dink_const_t data[MAX_CONSTS];
	uint32_t count;
} dink_consts_t;

typedef struct dink_string_t {
	uint8_t* data;
	uint32_t size;
} dink_string_t;

typedef struct dink_strings_t {
	dink_string_t data[MAX_STRINGS];
	uint32_t count;
} dink_strings_t;

typedef struct dink_inst_t {
	enum dink_opcode_t opcode;
	uint32_t param1;
	uint8_t param2;
	uint32_t param3;
} dink_inst_t;

typedef struct dink_insts_t {
	dink_inst_t data[MAX_INSTS];
	uint32_t count;
} dink_insts_t;

typedef struct dink_unknown_t {
	uint32_t unk1;
	uint32_t unk2;
	uint32_t unk3;
} dink_unknown_t;

typedef struct dink_param_defaults_t {
	uint32_t data[MAX_PARAM_DEFAULTS];
	uint32_t count;
} dink_param_defaults_t;

typedef struct dink_func_t {
	const char* uid;
	const char* name;
	const char* script_name;
	uint8_t param_count;
	uint8_t param_default_count;
	uint8_t local_count;
	uint8_t uses_upvars;
	uint32_t num_const;
	dink_strings_t strings;
	line_infos_t line_infos;
	dink_consts_t consts;
	dink_insts_t insts;
	dink_unknown_t unknown;
	dink_param_defaults_t param_defaults;
} dink_func_t;

typedef struct dink_funcs_t {
	dink_func_t data[MAX_FUNCS];
	uint32_t count;
} dink_funcs_t;

typedef struct dink_t {
	dink_funcs_t funcs;
} dink_t;

dink_t* dink_parse(arena_t* arena, ng_pack_data data);
const char* dink_func_tostr(uint32_t index, dink_t* dink);

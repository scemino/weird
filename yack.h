#define NG_MAX_STRINGS      1200
#define NG_MAX_STATEMENTS   2048

typedef struct stream_t {
    ng_pack_data data;
    int pos;
} stream_t;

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

void yack_parse(ng_pack_data data, yack_t* yack);
const char* yack_get_str(const yack_t* yack, int index);
void yack_visit(yack_t* yack, yack_visitor_t* visitor, void* data);

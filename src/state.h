#define MAX_ENTITIES (1024 * 10)
#define MAX_LAYERS (11)
#define MAX_ZOOM_MAGNETS (5)
#define MAX_OBJECTS_BY_ROOM (200)
#define MAX_FUNCS (8192)
#define MAX_STRINGS (512)
#define MAX_LINES (33554432)
#define MAX_CONSTS (100000)
#define MAX_LOCALS (256)
#define MAX_INSTS (540000)
#define MAX_PARAM_DEFAULTS (8)
#define NG_MAX_PACKS (12)
#define MAX_SPRITESHEETS (120)
#define MAX_SPRITESHEET_IMAGES (512)
#define MAX_STACK (256)
#define MAX_NAT_FUNCS (350)
#define MAX_THREADS (1000)
#define MAX_CALLSTACK (100)
#define MAX_INPUT_STATES (9)
#define MAX_ANIMS (254)
#define MAX_ANIMS_BY_OBJ (32)
#define MAX_ROOMS (200)
#define MAX_FONTS (64)
#define MAX_SAY_LINES (7)
#define MAX_ATTACHED_IMAGES (5)
#define YACK_MAX_STRINGS (1200)
#define YACK_MAX_STATEMENTS (2048)
#define MAX_BANKS (10)
#define SPINE_MAX_TRIGGERED_EVENTS (16)
#define SPINE_MAX_STRING_SIZE (61)
#define MAX_SCREEN_ENTITIES_COUNT (64)
#define MAX_TRIGGERS (64)
#define MAX_CURVE_POINTS (16)
#define MAX_PARTICLES (1000)
#define MAX_ATTACHED_EMITTERS (5)
#define MAX_WALKBOXES (20)
#define MAX_POLYGON_POINTS (256)
#define MAX_PATH_NODES (1024)
#define MAX_HOLES (16)
#define MAX_ANIMATIONS (1024)
#define MAX_ANIMATIONS_BY_SPRITE (64)
#define MAX_ANIMATION_LAYERS (16)
#define MAX_ANIMATION_FRAMES (184)
#define MAX_LIGHTS (16)

#define NG_INPUT_ON 0x0000000f           // Keyboard, Mouse, Cursor is all ON
#define NG_INPUT_OFF 0x00000002          // Mouse, Cursor is OFF, but Keyboard is ON
#define NG_INPUT_ALL_OFF 0x00000000      // Keyboard, Mouse, Cursor is OFF
#define NG_INPUT_YACK_CHOICES 0x0000000e // Keyboard, Cursor is ON. Mouse is OFF
#define NG_INPUT_CURSOR 0x00000008       // Cursor is ON
#define NG_INPUT_MOUSE 0x00000001
#define NG_INPUT_MOVEMENT 0x00000010
#define NG_INPUT_KEYS 0x00000002    // Keyboard is read
#define NG_INPUT_BUTTONS 0x00000004 // Buttons (`createButton()`) are active
#define NG_INPUT_PUSH 0x00004000    // Current input state is push before new state is set
#define NG_INPUT_POP 0x00008000     // Input stack state is popped
#define NG_INPUT_OPTIONS 0x0000000e
#define NG_INPUT_MASK ~(NG_INPUT_PUSH | NG_INPUT_POP)

struct ng_value_t;
struct ng_dictionary_t;
struct dink_func_closure_t;
struct ng_game_image_t;
struct ng_room_t;
struct ng_image_t;
struct ng_spritesheet_image_t;
struct dink_thread_t;

typedef enum ng_packfile_scale_t {
    kNGPackfileScale720p = 0x0,
    kNGPackfileScale1080p = 0x1,
    kNGPackfileScale4K = 0x2,
    kNGPackfileScaleDefault = 0x1,
    kNGPackfileScaleHD = 0x1
} ng_packfile_scale_t;

typedef enum ng_key_t {
	kNGKeyUnknown = 0x0,
	kNGKey0 = 0x30,
	kNGKey1 = 0x31,
	kNGKey2 = 0x32,
	kNGKey3 = 0x33,
	kNGKey4 = 0x34,
	kNGKey5 = 0x35,
	kNGKey6 = 0x36,
	kNGKey7 = 0x37,
	kNGKey8 = 0x38,
	kNGKey9 = 0x39,
	kNGKeyA = 0x61,
	kNGKeyB = 0x62,
	kNGKeyC = 0x63,
	kNGKeyD = 0x64,
	kNGKeyE = 0x65,
	kNGKeyF = 0x66,
	kNGKeyG = 0x67,
	kNGKeyH = 0x68,
	kNGKeyI = 0x69,
	kNGKeyJ = 0x6a,
	kNGKeyK = 0x6b,
	kNGKeyL = 0x6c,
	kNGKeyM = 0x6d,
	kNGKeyN = 0x6e,
	kNGKeyO = 0x6f,
	kNGKeyP = 0x70,
	kNGKeyQ = 0x71,
	kNGKeyR = 0x72,
	kNGKeyS = 0x73,
	kNGKeyT = 0x74,
	kNGKeyU = 0x75,
	kNGKeyV = 0x76,
	kNGKeyW = 0x77,
	kNGKeyX = 0x78,
	kNGKeyY = 0x79,
	kNGKeyZ = 0x7a,
	kNGKeyBackQuote = 0x60,
	kNGKeyMinus = 0x2d,
	kNGKeyEquals = 0x3d,
	kNGKeyLeftBracket = 0x5b,
	kNGKeyRightBracket = 0x5d,
	kNGKeyBackSlash = 0x5c,
	kNGKeySemicolon = 0x3b,
	kNGKeySingleQuote = 0x27,
	kNGKeyComma = 0x2c,
	kNGKeyPeriod = 0x2e,
	kNGKeySlash = 0x2f,
	kNGKeyReturn = 0xa,
	kNGKeyEscape = 0x1b,
	kNGKeyBackspace = 0x8,
	kNGKeyTab = 0x9,
	kNGKeySpace = 0x20,
	kNGNonPrintingKeys = 0x80,
	kNGKeyF5 = 0x81,
	kNGKeyKeyPad1 = 0x82,
	kNGKeyKeyPad2 = 0x83,
	kNGKeyKeyPad3 = 0x84,
	kNGKeyKeyPad4 = 0x85,
	kNGKeyKeyPad5 = 0x86,
	kNGKeyKeyPad6 = 0x87,
	kNGKeyKeyPad7 = 0x88,
	kNGKeyKeyPad8 = 0x89,
	kNGKeyKeyPad9 = 0x8a,
	kNGKeyHome = 0x8b,
	kNGKeyPageUp = 0x8c,
	kNGKeyDelete = 0x8d,
	kNGKeyEnd = 0x8e,
	kNGKeyPageDown = 0x8f,
	kNGKeyRightArrow = 0x90,
	kNGKeyLeftArrow = 0x91,
	kNGKeyDownArrow = 0x92,
	kNGKeyUpArrow = 0x93,
	kNGKeyLeftControl = 0x94,
	kNGKeyLeftShift = 0x95,
	kNGKeyLeftAlt = 0x96,
	kNGKeyLeftCommand = 0x97,
	kNGKeyRightControl = 0x98,
	kNGKeyRightShift = 0x99,
	kNGKeyRightAlt = 0x9a,
	kNGKeyRightCommand = 0x9b,
	kNGKeySelect = 0x9c,
	kNGKeyExclaim = 0x9d,
	kNGKeyQuote = 0x9e,
	kNGKeyHash = 0x9f,
	kNGKeyPercent = 0xa0,
	kNGKeyDollar = 0xa1,
	kNGKeyAmpersand = 0xa2,
	kNGKeyLeftParen = 0xa3,
	kNGKeyRightParen = 0xa4,
	kNGKeyAsterisk = 0xa5,
	kNGKeyPlus = 0xa6,
	kNGKeyColon = 0xa7,
	kNGKeyLess = 0xa8,
	kNGKeyGreater = 0xa9,
	kNGKeyQuestion = 0xaa,
	kNGKeyAt = 0xab,
	kNGKeyCaret = 0xac,
	kNGKeyUnderscore = 0xad,
	kNGKeyBack = 0xae,
	kNGButtonFlag = 0x4000,
	kNGButtonX = 0x4001,
	kNGButtonA = 0x4002,
	kNGButtonB = 0x4003,
	kNGButtonY = 0x4004,
	kNGButtonLeftBumper = 0x4005,
	kNGButtonRightBumper = 0x4006,
	kNGButtonRightTrigger = 0x4007,
	kNGButtonLeftTrigger = 0x4008,
	kNGButtonStart = 0x4009,
	kNGButtonBack = 0x400a,
	kNGButtonLeftStick = 0x400b,
	kNGButtonRightStick = 0x400c,
	kNGMouseLeft = 0x400d,
	kNGMouseMiddle = 0x400e,
	kNGMouseRight = 0x400f,
	kNGDirectionPadUp = 0x4010,
	kNGDirectionPadRight = 0x4011,
	kNGDirectionPadDown = 0x4012,
	kNGDirectionPadLeft = 0x4013,
	kNGLeftStickUp = 0x4014,
	kNGLeftStickRight = 0x4015,
	kNGLeftStickDown = 0x4016,
	kNGLeftStickLeft = 0x4017,
	kNGRightStickUp = 0x4018,
	kNGRightStickRight = 0x4019,
	kNGRightStickDown = 0x401a,
	kNGRightStickLeft = 0x401b
} ng_key_t;

typedef enum ng_modifier_key_t {
	kNGKeyModifierNone = 0x0,
	kNGKeyModifierShift = 0x10000,
	kNGKeyModifierControl = 0x20000,
	kNGKeyModifierAlt = 0x40000,
	kNGKeyModifierCommand = 0x80000,
	kNGKeyModifierCaplock = 0x100000,
	kNGKeyModifierNumlock = 0x200000
} ng_modifier_key_t;

typedef struct ng_modifier_keymap_t {
	uint32_t pattern;
	ng_modifier_key_t modifier_key;
} ng_modifier_keymap_t;

typedef enum ng_render_group_t {
	kNGRenderGroupDefault = 0x0,
	kNGRenderGroupLight = 0x1,
	kNGRenderGroupDistortion = 0x2,
	kNGRenderGroupOverlay = 0x3,
	kNGRenderGroupBeforeLighting = 0x4,
	kNGRenderGroupAfterLighting = 0x5,
	kNGMaxRenderGroups = 0x6,
	kNGMultipleRenderGroups = 0x10000,
	kNGRenderGroupNotInherited = 0x20000,
	kNGRenderGroupID = 0xffff,
	kNGRenderGroupFlags = 0xffff0000
} ng_render_group_t;

typedef struct ktx_texture_header_t {
	uint8_t identifier[12];
	uint32_t endianness;
	uint32_t glType;
	uint32_t glTypeSize;
	uint32_t glFormat;
	uint32_t glInternalFormat;
	uint32_t glBaseInternalFormat;
	uint32_t pixelWidth;
	uint32_t pixelHeight;
	uint32_t pixelDepth;
	uint32_t numberOfArrayElements;
	uint32_t numberOfFaces;
	uint32_t numberOfMipmapLevels;
	uint32_t bytesOfKeyValueData;
} ktx_texture_header_t;

typedef struct ng_string_t {
	uint8_t *data;
	uint32_t size;
} ng_string_t;

typedef struct ng_image_entry_value_t {
	backend_texture_t texture;
	float access_time;
	uint64_t bytes; /// GPU memory of the texture (base mip level)
	uint32_t generation; /// cache generation when the texture was last used
} ng_image_entry_value_t;

typedef struct ng_image_entry_t {
	ng_string_t key;
	ng_image_entry_value_t value;
} ng_image_entry_t;

typedef struct gfx_texture_cache_t {
	backend_texture_t texture;
	uint32_t gen;
	uint32_t frame;
} gfx_texture_cache_t;

typedef struct ng_point_t {
	float x;
	float y;
} ng_point_t;

typedef struct ng_quad_t {
	ng_point_t p1;
	ng_point_t p2;
	ng_point_t p3;
	ng_point_t p4;
} ng_quad_t;

typedef struct ng_rect_t {
	float x1;
	float y1;
	float x2;
	float y2;
} ng_rect_t;

typedef struct ng_array_t {
	struct ng_value_t *data;
	uint32_t size;
	uint32_t capacity;
} ng_array_t;

typedef union ng_value_value_t {
	float fvalue;
	int integer;
	ng_string_t *string;
	ng_array_t *array;
	struct ng_dictionary_t *dictionary;
	ng_point_t point;
	ng_rect_t *rect;
	ng_quad_t *quad;
	struct dink_func_closure_t *function;
	void *nat_ptr;
	struct ng_value_t *ref_value;
} ng_value_value_t;

typedef enum ng_value_type_t {
	NGNull,
	NGString,
	NGInteger,
	NGFloat,
	NGDictionary,
	NGArray,
	NGPoint,
	NGRect,
	NGQuad,
	NGClosure,
	NGNatFunction,
	NGNatPtr,
	NGImage,
	NGReference
} ng_value_type_t;

typedef struct ng_value_t {
	enum ng_value_type_t type;
	ng_value_value_t value;
} ng_value_t;

typedef struct ng_map_t {
	ng_string_t key;
	ng_value_t value;
	uint8_t dead;
} ng_map_t;

typedef struct ng_dictionary_t {
	ng_map_t *map;
	ng_value_t parent_table;
	ng_value_t delegate_table;
	uint32_t dead_count;
} ng_dictionary_t;

typedef struct ng_button_t {
	ng_value_t id;
	struct ng_game_image_t *img;
	struct ng_game_image_t *parent;
	ng_value_t code;
	uint8_t is_pressed;
	uint8_t deleted;
	int zsort;
	ng_rect_t hit_adjust;
} ng_button_t;

typedef enum entity_type_t {
	ENTITY_TYPE_ACTOR = 1,
	ENTITY_TYPE_OBJECT = 2,
	ENTITY_TYPE_PROP = 3,
	ENTITY_TYPE_SPOT = 4,
	ENTITY_TYPE_TRIGGER = 5,
	ENTITY_TYPE_CODE = 6,
	ENTITY_TYPE_EMITTER = 7,
} entity_type_t;

typedef enum fit_type_t {
	FIT_NONE = 0,
	FIT_X = 1,
	FIT_Y = 2,
} fit_type_t;

typedef enum ng_motor_type_t {
	NG_MOTOR_TYPE_FLOAT,
	NG_MOTOR_TYPE_POINT,
	NG_MOTOR_TYPE_WIGGLE_POINT,
	NG_MOTOR_TYPE_COLOR,
	NG_MOTOR_TYPE_CLOSURE,
} ng_motor_type_t;

typedef enum ng_motor_easing_t {
	NG_MOTOR_EASING_LINEAR = 1,
	NG_MOTOR_EASING_LINEAR2 = 2,
	NG_MOTOR_EASING_LINEAR3 = 3,
	NG_MOTOR_EASING_SHAKE = 4,
	NG_MOTOR_EASING_OUT = 5,
	NG_MOTOR_EASING_IN = 6,
	NG_MOTOR_EASING_INOUT = 7,
	NG_MOTOR_EASING_SLOWOUT = 8,
	NG_MOTOR_EASING_SLOWIN = 9,
	NG_MOTOR_EASING_ELASTIC = 10,
	NG_MOTOR_EASING_SMOOTH_STEP = 11,
	NG_MOTOR_EASING_LINEAR12 = 12,
	NG_MOTOR_EASING_LINEAR13 = 13,
	NG_MOTOR_EASING_ELASTIC_OUT = 14,
	NG_MOTOR_EASING_BOUNCE_VARIANT = 15,
	NG_MOTOR_EASING_BOUNCE = 16,
	NG_MOTOR_EASING_HALF_SIN = 17,
	NG_MOTOR_EASING_FULL_SIN = 18,
} ng_motor_easing_t;

typedef struct color_t {
	float r;
	float g;
	float b;
	float a;
} color_t;

typedef struct ng_motor_t {
	struct dink_func_closure_t* closure;
	ng_point_t from_point;
	ng_point_t to_point;
	ng_point_t point_value;
	color_t from_color;
	color_t to_color;
	color_t color_value;
	float from_float;
	float to_float;
	float float_value;
	float duration;
	float elapsed;
	ng_motor_type_t type;
	ng_motor_easing_t easing;
	uint32_t loops;
	uint8_t enabled;
	uint8_t looping;
} ng_motor_t;

typedef struct attached_image_t {
	struct ng_game_image_t *image;
	ng_point_t image_size;
	ng_point_t offset;
	uint32_t flags;
} attached_image_t;

typedef struct ng_emitter_data_t {
	ng_string_t name;
	uint32_t type;
	uint8_t autostart;
	float prime;
	float count_factor;
	float lifetime_factor;
} ng_emitter_data_t;

struct particle_system_t;

typedef struct attached_emitter_t {
	ng_string_t name;
	struct particle_system_t *emitter;
	ng_string_t attach_point;
	ng_point_t offset;
	float size;
	float angle;
	uint32_t flags;
} attached_emitter_t;

typedef struct particle_curve_t {
	uint32_t type;
	float start_value1;
	float start_value2;
	uint32_t user_value;
	uint8_t has_curve;
	float curve_min;
	float curve_max;
	uint32_t count1;
	uint32_t count2;
	ng_point_t curve1[MAX_CURVE_POINTS];
	ng_point_t curve2[MAX_CURVE_POINTS];
} particle_curve_t;

typedef struct ng_line_t {
	ng_point_t p1;
	ng_point_t p2;
} ng_line_t;

typedef enum ng_image_type_t {
	NG_IMAGE_TYPE_KTX,
	NG_IMAGE_TYPE_PNG,
} ng_image_type_t;

typedef struct emitter_template_t {
	ng_string_t name;
	ng_string_t texture_name;
	ng_image_type_t texture_type;
	ng_string_t shader_descriptor;
	uint32_t particle_type;
	uint8_t mipmapped;
	uint8_t burst;
	uint32_t emitter_type;
	uint32_t render_group;
	ng_point_t position;
	ng_point_t position_variance;
	ng_point_t offset;
	ng_point_t gravity;
	ng_point_t wind_factor;
	ng_point_t particle_lifespan;
	color_t start_color1;
	color_t start_color2;
	color_t end_color1;
	color_t end_color2;
	uint8_t has_end_color;
	uint32_t max_particles;
	float min_emission_factor;
	float max_emission_factor;
	float duration;
	uint8_t rotate_to_direction;
	int32_t texture_animation_type;
	uint32_t texture_frame_width;
	uint32_t texture_frame_height;
	int32_t texture_frame_rate;
	ng_point_t texture_frame_anchor;
	int32_t texture_frame_anchor_type;
	gfx_texture_cache_t cached_texture;
	ng_line_t line_position;
	ng_rect_t rect_position;
	uint8_t absolute_angle;
	uint8_t size_split_axis;
	particle_curve_t size_x_curve;
	particle_curve_t size_y_curve;
	particle_curve_t alpha_curve;
	particle_curve_t color_curve;
	particle_curve_t angle_curve;
	particle_curve_t speed_curve;
	particle_curve_t rotation_curve;
	particle_curve_t gravity_curve;
	particle_curve_t wind_factor_curve;
} emitter_template_t;

typedef struct particle_data_t {
	ng_point_t position;
	ng_point_t scale;
	ng_point_t gravity;
	color_t start_color;
	color_t end_color;
	color_t color;
	float start_angle;
	float angle;
	float start_speed;
	float speed;
	ng_point_t start_size;
	ng_point_t size;
	uint8_t particle_size_split_axis;
	uint8_t rotate_to_direction;
	float start_rotation;
	float rotation;
	float time_to_live;
	float total_life_time;
	float percent_alive;
	uint32_t texture_frame_start;
} particle_data_t;

typedef struct ps_quad_vertex_t {
	float x, y;
	uint32_t color;
	float u, v;
} ps_quad_vertex_t;

typedef struct ps_quad_t {
	ps_quad_vertex_t bl, br, tl, tr;
} ps_quad_t;

typedef struct particle_emitter_t {
	emitter_template_t *emitter_template;
	ng_string_t name;
	ng_string_t texture_name;
	int32_t texture_animation_type;
	uint32_t texture_frame_width;
	uint32_t texture_frame_height;
	int32_t texture_frame_rate;
	ng_point_t texture_frame_anchor;
	int32_t texture_frame_anchor_type;
	uint8_t mipmapped;
	uint8_t burst;
	uint32_t particle_type;
	uint32_t emitter_type;
	uint32_t render_group;
	uint32_t render_flags;
	ng_point_t position;
	ng_point_t position_variance;
	ng_point_t particle_lifespan;
	ng_point_t particle_lifespan_base;
	ng_point_t emission_scale;
	ng_point_t emission_offset;
	float emission_angle;
	color_t start_color1;
	color_t start_color2;
	color_t end_color1;
	color_t end_color2;
	uint8_t has_end_color;
	ng_point_t gravity;
	ng_point_t wind_factor;
	uint8_t size_split_axis;
	particle_curve_t size_x_curve;
	particle_curve_t size_y_curve;
	uint8_t rotate_to_direction;
	uint8_t absolute_angle;
	particle_curve_t angle_curve;
	particle_curve_t speed_curve;
	particle_curve_t rotation_curve;
	particle_curve_t alpha_curve;
	particle_curve_t color_curve;
	particle_curve_t gravity_curve;
	particle_curve_t wind_factor_curve;
	uint32_t max_particles;
	uint32_t max_particles_base;
	float min_emission_factor;
	float max_emission_factor;
	float duration;
	float emission_rate;
	float delta_time;
	ng_line_t line_position;
	ng_point_t wind;
	float emission_matrix[16];
	ng_point_t texture_frame_size;
	ng_point_t texture_frame_coords;
	uint32_t texture_frame_count;
	ng_point_t emission_noise_offset;
	particle_data_t *particles;
	ps_quad_t *quads;
	color_t color;
	uint8_t hidden;
	ng_point_t node_position;
	uint8_t premult_alpha;
	float xscale;
	float yscale;
	float rotation;
	uint32_t particle_count;
	float emit_counter;
	uint8_t active;
	uint8_t paused;
	float elapsed_time;
	uint8_t die;
	int32_t fast_forward;
} particle_emitter_t;

typedef struct particle_system_t {
	uint32_t render_group;
	particle_emitter_t **emitters;
} particle_system_t;

typedef struct ng_lip_sync_data_t {
	float time;
	int32_t mouth;
} ng_lip_sync_data_t;

typedef struct ng_polygon_t {
	uint32_t count;
	ng_point_t points[MAX_POLYGON_POINTS];
} ng_polygon_t;

typedef enum {
	DEFORM_NONE,
	DEFORM_FOLIAGE,
	DEFORM_WRITHING,
} deform_kind_t;

// vertex shader settings of an object ("Foliage" and "Writhing" shaders)
typedef struct deform_t {
	deform_kind_t kind;
	ng_point_t anchor;
	ng_point_t shear;
	ng_point_t speed;
	ng_point_t sway;
	ng_point_t amplitude;
	ng_point_t frequency;
	float weight[4];
	float phase;
} deform_t;

typedef struct entity_t {
	ng_value_t table;
	entity_type_t type;
	ng_value_t j_dict;
	deform_t deform;
	uint8_t deform_resolved;
	uint32_t id;
	ng_string_t key;
	ng_string_t sheet;
	uint32_t room_id;
	struct ng_room_t *room;
	int32_t layer;
	struct ng_game_image_t *sprite;
	ng_point_t pos;
	ng_point_t target_pos;
	ng_point_t use_pos;
	ng_point_t use_pos2;
	ng_point_t origin;
	ng_point_t offset;
	ng_point_t render_offset;
	ng_point_t walk_dest;
	uint8_t use_walkbox_set;
	uint8_t hidden;
	uint8_t render_group;
	uint8_t untouchable;
	uint8_t temporary; // 1: temporary object (deleted when exit room)
	uint8_t deleted;
	int32_t fps;
	uint8_t is_animated_sprite;
	uint8_t spine;
	uint8_t screen_space;
	ng_string_t spine_skin;
	ng_string_t costume_name;
	ng_string_t costume_sheet;
	int use_dir;
	int use_dir2;
	int zsort;
	int raw_zsort;
	uint8_t zsort_fixed;
	uint32_t zsort_id;
	uint32_t state;
	ng_string_t init_state;
	ng_point_t scale;
	ng_point_t room_scale;
	ng_point_t camera_offset;
	ng_motor_t pos_motor;
	ng_motor_t offset_motor;
	ng_motor_t scale_motor;
	ng_motor_t alpha_motor;
	ng_motor_t rotate_motor;
	float controller_dist;
	float turn_time;
	float timescale;
	float room_rotation;
	ng_point_t talk_dist;
	ng_point_t give_dist;
	ng_point_t walk_speed;
	ng_point_t master_scale;
	ng_point_t windfactor;
	ng_quad_t hotspot;
	uint32_t talking_flag;
	uint32_t walking_flag;
	ng_string_t *sayline_queue;
	uint8_t in_stop_talking;
	uint32_t talkie_id;
	attached_image_t attached_images[MAX_ATTACHED_IMAGES];
	uint32_t attachment_types;
	ng_value_t anim_name_remap;
	uint8_t facing_dir;
	uint8_t turn_to_dir;
	uint8_t walk_dest_dir;
	ng_point_t walk_step;
	uint8_t no_talk_anim;
	float turn_timer;
	uint8_t lock_facing_dir;
	uint8_t entity_flipped_x;
	uint8_t no_flip;
	ng_emitter_data_t emitter_data;
	attached_emitter_t attached_emitters[MAX_ATTACHED_EMITTERS];
	uint8_t has_empty_anim;
	ng_value_t blend_dict;
	float talk_counter;
	uint32_t talk_frame;
	uint8_t fast_walk;
	float fast_walk_stop_timer;
	uint32_t flags;
	ng_value_t hide_layer_name_dict;
	char mouth_prefix[256];
	uint8_t mouth_prefix_offset;
	uint8_t has_arrived;
	uint32_t talkie_sid;
	ng_lip_sync_data_t *lip_sync_data;
	float lip_sync_start_time;
	uint64_t last_triggers_mask;
	uint8_t fake_walk;
	ng_point_t room_windfactor;
	ng_value_t state_loop_dict;
	ng_string_t last_anim;
	uint8_t dirty_use; // TODO: remove this ?
	int32_t temp_sort;
	ng_polygon_t walk_path;
	ng_polygon_t full_walk_path;
	ng_point_t walk_dest_final;
	color_t color;
	uint8_t use_lighting;
	ng_point_t skew;
} entity_t;

typedef struct ng_zoom_magnet_t {
	uint8_t enabled;
	uint8_t wait_for_stand;
	ng_point_t pos;
	float outer_radius;
	float inner_radius;
	float zoom;
	ng_rect_t zone;
	ng_point_t offset;
} ng_zoom_magnet_t;

typedef struct ng_scaling_data_t {
	int32_t y;
	float scale;
} ng_scaling_data_t;

typedef struct ng_scaling_zone_t {
	ng_scaling_data_t scale_data[5];
	ng_rect_t rect;
} ng_scaling_zone_t;

typedef struct ng_trigger_t {
	uint32_t id;
	int32_t enabled;
	uint8_t executing;
	ng_quad_t quad;
	ng_value_t callback;
	entity_t *object;
} ng_trigger_t;

typedef struct actor_scale_lookup_t {
	float *data;
	uint32_t count;
} actor_scale_lookup_t;

typedef struct walkbox_t {
	uint32_t connected_to;
	ng_string_t name;
	ng_polygon_t polygon;
	uint8_t hidden;
	int32_t number;
	int32_t facing;
	uint8_t is_hole;
} walkbox_t;

typedef struct path_node_t {
	ng_point_t location;
	ng_point_t old_location;
	uint16_t link_index;
	uint8_t needs_linking;
	struct path_node_t *parent;
	float g_score;
	float f_score;
} path_node_t;

typedef enum path_link_status_t {
	PLS_UNSPECIFIED = 0x0,
	PLS_VISIBLE = 0x1,
	PLS_NOT_VISIBLE = 0x2
} path_link_status_t;

typedef struct path_link_t {
	path_node_t *node;
	path_link_status_t status;
	float score;
} path_link_t;

typedef struct joined_walk_polygon_t {
	path_node_t path_nodes[MAX_PATH_NODES];
	uint32_t path_nodes_count;
	ng_polygon_t polygon;
	ng_polygon_t holes[MAX_HOLES];
	uint32_t holes_count;
	path_link_t *path_link_table;
	uint32_t path_link_table_count;
	uint32_t path_link_table_dim;
	uint32_t path_link_table_max_dim;
	uint32_t incremental_linking;
} joined_walk_polygon_t;

typedef struct walkboxes_t {
	walkbox_t walkboxes[MAX_WALKBOXES];
	uint32_t walkboxes_count;
	joined_walk_polygon_t glued_walk_polys[MAX_WALKBOXES];
	uint32_t glued_walk_polys_count;
	uint8_t needs_glue_walkboxes;
	uint8_t needs_build_graph;
} walkboxes_t;

typedef struct ng_light_t {
    uint8_t enabled;
    ng_point_t pos;
    color_t color;
    color_t color1;
    color_t color2;
    float inner_radius;
    float outer_radius;
    float rate;
    float rate_countdown;
    float brightness;
    ng_rect_t clipping_rect;
} ng_light_t;

typedef struct ng_room_t {
	uint32_t id;
	ng_string_t key;
	ng_string_t name;
	ng_string_t sheet;
	ng_string_t background1;
	ng_string_t background2;
	ng_point_t room_source_size;
	ng_rect_t room_bounds;
	color_t ambient_light;
	ng_light_t lights[MAX_LIGHTS];
	uint8_t layer_hidden[MAX_LAYERS];
	ng_point_t layer_parallax[MAX_LAYERS];
	ng_point_t layer_offset[MAX_LAYERS];
	struct ng_image_t *layer_images[MAX_LAYERS];
	fit_type_t layer_fit[MAX_LAYERS];
	struct {
		entity_t *data[MAX_OBJECTS_BY_ROOM];
		uint32_t count;
	} entities;
	ng_value_t table;
	ng_value_t j_room;
	struct ng_image_t *render_list;
	float room_scale;
	ng_zoom_magnet_t zoom_magnets[MAX_ZOOM_MAGNETS];
	uint8_t hide_render;
	ng_rect_t camera_bounds;
	ng_rect_t camera_bounds_original;
	actor_scale_lookup_t actor_scale_lookup[5];
	ng_scaling_zone_t scaling_zones[5];
	ng_trigger_t triggers[MAX_TRIGGERS];
	float wind_angle;
	float wind_speed;
	uint8_t lazy_inited;
	walkboxes_t walkboxes;
	uint8_t walkboxes_dirty;
} ng_room_t;

typedef struct ng_id_t {
	uint32_t start;
	uint32_t end;
	uint32_t next_id;
} ng_id_t;

typedef struct ng_font_image_t {
	struct ng_image_t *image;
	ng_point_t offset;
	int advance;
} ng_font_image_t;

typedef struct ng_font_image_entry_t {
	uint32_t key;
	ng_font_image_t value;
} ng_font_image_entry_t;

typedef struct ng_font_t {
	ng_string_t name;
	int font;
	float size;
	float outline_width;
	uint32_t outline_color;
	float spacing;
	float line_spacing;
	float baseline;
	int32_t indent;
	uint8_t has_line_spacing;
	uint32_t props_gen;
	ng_font_image_entry_t *images;
} ng_font_t;

typedef struct ng_image_t {
	ng_string_t image_name;
	struct ng_spritesheet_image_t *ss_img;
	struct ng_image_t *next;
	ng_point_t offset;
	ng_image_type_t type;
	gfx_texture_cache_t cached_texture;
} ng_image_t;

typedef struct ng_game_images_t {
	struct ng_game_image_t *data[1024];
	uint32_t count;
} ng_game_images_t;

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
	UNKNOWN,
} dink_opcode_t;

// typedef struct line_info_t {
// 	uint32_t line;
// 	uint32_t from;
// 	uint32_t to;
// } line_info_t;

typedef struct ng_pack_data_t {
	uint8_t *data;
	uint32_t size;
} ng_pack_data_t;

typedef struct dink_func_t {
	// struct {
	// 	uint32_t start;
	// 	uint16_t count;
	// } line_infos;
	struct {
		uint32_t data[MAX_PARAM_DEFAULTS];
		uint32_t count;
	} param_defaults;
	ng_pack_data_t strings;
	ng_string_t uid;
	ng_string_t name;
	ng_string_t script_name;
	// struct dink_unknown_t {
	// 	uint32_t unk1;
	// 	uint32_t unk2;
	// 	uint32_t unk3;
	// } unknown;
	struct {
		uint32_t start;
		uint32_t count;
	} insts;
	struct {
		uint32_t start;
		uint32_t count;
	} consts;
	uint8_t param_count;
	uint8_t local_count;
	uint8_t uses_upvars;
} dink_func_t;

typedef struct dink_locals_t {
	ng_value_t data[MAX_LOCALS];
	uint32_t count;
} dink_locals_t;

typedef struct dink_func_closure_t {
	dink_locals_t locals;
	uint32_t expect_return;
	dink_func_t *func;
	struct dink_func_closure_t *parent_closure;
	uint32_t pc;
	struct ng_value_t table; /// the environment object
	struct ng_value_t enclosing_table;
	uint8_t is_clone;
	uint8_t captured; /// a closure created in this frame keeps a reference to it
} dink_func_closure_t;

typedef struct {
	struct {
		dink_func_t data[MAX_FUNCS];
		uint32_t count;
	} funcs;
	ng_value_t consts[MAX_CONSTS];
	// line_info_t line_infos[MAX_LINES];
	uint32_t insts[MAX_INSTS];
	uint32_t inst_count;
	uint32_t const_count;
	uint32_t line_count;
} dink_t;

typedef enum ng_game_image_type_t {
	IMG_IMAGE,
	IMG_TEXT,
	IMG_SHAPE,
	IMG_LINE,
	IMG_SPINE,
	IMG_ANIM_SPRITE
} ng_game_image_type_t;

typedef struct ng_text_icon_t {
	ng_point_t pos;
	ng_image_t *image;
	uint32_t color;
	uint8_t force;
} ng_text_icon_t;

typedef struct ng_text_t {
	arena_t *arena;
	ng_font_t *font;
	ng_string_t text;
	float *verts;
	float *tcoords;
	ng_text_icon_t *icons;
	uint32_t icon_count;
	uint32_t *colors;
	uint32_t char_count;
	float bounds_w;
	float bounds_h;
	float ascender;
	float outline_dist;
	uint32_t outline_color;
	float outline_scale;
	uint32_t font_props_gen;
	uint32_t flags;
	uint16_t atlas_gen;
} ng_text_t;

typedef struct ng_spine_string_t {
	bool truncated;
	uint8_t len;
	char cstr[SPINE_MAX_STRING_SIZE];
} ng_spine_string_t;

typedef struct ng_spine_triggered_event_info_t {
	ng_spine_string_t name;
} ng_spine_triggered_event_info_t;

typedef struct ng_spine_t {
	entity_t *actor;
	spAtlas *sp_atlas;
	spSkeletonData *sp_skel_data;
	spAnimationStateData *sp_anim_data;
	spSkeleton *sp_skel;
	spAnimationState *sp_anim_state;
	spSkeletonClipping *sp_clip;
	spFloatArray *vertices;
	int cur_triggered_event_index;
	ng_spine_triggered_event_info_t triggered_events[SPINE_MAX_TRIGGERED_EVENTS];
	ng_value_t random_loops;
	ng_string_t name;
	ng_string_t skin_name;
	uint16_t half_update_interval;
	uint16_t update_interval;
	uint8_t world_dirty;
} ng_spine_t;

typedef struct ng_animation_frame_t {
	ng_image_t *image;
	ng_point_t offset_old;
	ng_point_t offset;
	ng_string_t name;
	ng_string_t trigger;
} ng_animation_frame_t;

typedef struct ng_animation_layer_t {
	float fps;
	int32_t flags;
	ng_animation_frame_t frames[MAX_ANIMATION_FRAMES];
	uint8_t frame_count;
	uint8_t force_looping;
	uint8_t looping;
	ng_string_t name;
	fit_type_t fit;
	uint8_t hidden;
	float current_time;
	float total_time;
	int32_t last_frame;
	uint8_t paused;
	int32_t force_frame;
} ng_animation_layer_t;

typedef struct ng_animation_t {
	ng_string_t name;
	float fps;
	ng_point_t offset;
	int32_t flags;
	uint8_t force_looping;
	ng_animation_layer_t layers[MAX_ANIMATION_LAYERS];
	uint8_t layer_count;
} ng_animation_t;

typedef struct ng_anim_pair_t {
	ng_string_t key;
	uint32_t value;
} ng_anim_pair_t;

typedef void (*ng_anim_trigger_cb_t)(void *user, ng_string_t trigger);

typedef struct ng_anim_sprite_t {
	ng_string_t sheet;
	ng_string_t trigger;
	ng_anim_trigger_cb_t trigger_cb;
	void *user_object;
	float fps;
	uint32_t animations[MAX_ANIMATIONS_BY_SPRITE];
	uint8_t animation_count;
	ng_anim_pair_t *anim_dict;
	ng_animation_t *current_animation;
	uint8_t paused;
	ng_value_t hide_layer_name_dict;
} ng_anim_sprite_t;

typedef struct ng_game_image_t {
	ng_game_image_type_t type;
	union {
		ng_text_t *text;
		struct {
			ng_rect_t rect;
			float radius;
		} shape;
		struct {
			ng_point_t p1;
			ng_point_t p2;
			float width;
		} line;
		ng_spine_t spine;
		ng_image_t *image;
		ng_anim_sprite_t anim_sprite;
	};

	color_t color;
	int sort;
	ng_point_t pos;
	ng_point_t offset;
	ng_point_t origin;
	float rotation;
	struct ng_game_image_t *parent;
	struct ng_game_image_t *first_child;
	struct ng_game_image_t *next_sibling;
	struct ng_game_image_t *prev_sibling;
	struct ng_game_image_t *free_next;
	uint32_t child_order;
	ng_motor_t alpha_motor;
	ng_motor_t pos_motor;
	ng_motor_t offset_motor;
	ng_motor_t scale_motor;
	uint32_t frozen;
	ng_point_t scale;
	uint8_t deleted;
	uint8_t pooled; // allocated by scene_image_new: recycled once deleted
	uint8_t hidden;
	uint8_t untouchable;
	uint8_t clamp_to_screen;
	uint8_t detached;
	uint8_t align_h;
	uint8_t align_v;
	float noise_value;
	float noise_speed;
	float noise_offset;
	float noise_time;
	ng_string_t name;
} ng_game_image_t;

typedef struct ng_dict_iter_t {
	ng_dictionary_t *dictionary;
	size_t index;
} ng_dict_iter_t;

typedef struct ng_pack_file_info_t {
	uint32_t offset;
	uint32_t len;
} ng_pack_file_info_t;

typedef struct map_ng_pack_file_info_t {
	ng_string_t key;
	ng_pack_file_info_t value;
} map_ng_pack_file_info_t;

typedef struct ng_pack_t {
	arena_t *arena;
	FILE *file;
	map_ng_pack_file_info_t *files;
} ng_pack_t;

static struct ng_packs {
	ng_pack_t packs[NG_MAX_PACKS];
	int num_packs;
	arena_t *arena;
} ng_packs;

typedef struct ng_game_buttons_t {
	ng_button_t *data[1024];
	uint32_t count;
} ng_game_buttons_t;

typedef struct ng_spritesheet_image_t {
	ng_string_t name;
	struct ng_rect_t frame;
	struct ng_rect_t spriteSourceSize;
	struct ng_point_t sourceSize;
	float scale;
} ng_spritesheet_image_t;

typedef struct ng_spritesheet_images_t {
	ng_spritesheet_image_t data[MAX_SPRITESHEET_IMAGES];
	uint16_t count;
} ng_spritesheet_images_t;

typedef struct ng_spritesheet_t {
	ng_spritesheet_images_t images;
	const char *name;
	ng_string_t image_name;
} ng_spritesheet_t;

static struct ng_spritesheets {
	ng_spritesheet_t data[MAX_SPRITESHEETS];
	uint8_t count;
} ng_spritesheets;

typedef int32_t (*cmd_native_func)(struct dink_thread_t *thread, uint32_t num_params);

typedef struct dink_nat_func_t {
	cmd_native_func func;
	ng_string_t name;
	int32_t min_params;
	int32_t max_params;
} dink_nat_func_t;

typedef enum dink_thread_state_t {
	THREAD_DEAD = 0xc9,
	THREAD_RUNNING = 0xcb,
	THREAD_ERROR = 0xce,
	THREAD_EXIT = 0xcc,
	THREAD_READY = 0xcd,
	THREAD_PAUSED = 0xca,
} dink_thread_state_t;

typedef enum break_kind_t {
	BK_NONE,
	BK_TIME,        // 0x2
	BK_FRAMES,      // 0x1
	BK_RUNNING,     // 0x3
	BK_ANIMATING,   // 0x69
	BK_YACKING,     // 0x68
	BK_TALKING,     // 0x66
	BK_CUTSCENE,    // 0x6b
	BK_WALKING,     // 0x67
	BK_UNTIL_EVENT, // 0x4
	BK_INPUT_OFF,   // 0x65
	BK_CAMERA,      // 0x6a
	BK_SOUND,       // 0x64
} break_kind_t;

typedef struct translate_t {
	uint32_t id;
	ng_string_t text;
} translate_t;

typedef struct dink_thread_t {
	struct {
		struct ng_value_t data[MAX_STACK];
		uint32_t count;
	} stack;
	struct {
		struct dink_func_closure_t *data[MAX_CALLSTACK];
		uint32_t count;
	} callstack;

	struct dink_func_closure_t *closure;
	ng_value_t break_object;
	ng_value_t break_object2;
	float break_time;
	int break_frames;
	int break_id;
	uint32_t id;
	uint32_t paused;
	break_kind_t break_kind;
	dink_thread_state_t state;
	uint8_t dying;
	uint8_t global;
	uint8_t pauseable;
} dink_thread_t;

typedef struct stream_t {
	ng_pack_data_t data;
	uint32_t pos;
} stream_t;

enum yack_opcode_t {
	YACK_NONE = 0,
	YACK_ACTOR_SAY = 1,
	YACK_SAYLINE_EXPANSION = 2,
	YACK_WAITFOR_TALKING = 3,
	YACK_NO_OP = 4,
	YACK_PAUSE = 5,
	YACK_REDIRECT = 6,
	YACK_WAIT_FOR = 7,
	YACK_EMIT_CODE = 8,
	YACK_LABEL = 9,
	YACK_GOTO = 10,
	YACK_END_CHOICES = 11,
	YACK_START_CHOICES = 12,
	YACK_SHUTUP = 14,
	YACK_PARROT = 15,
	YACK_LIMIT = 16,
	YACK_OVERRIDE = 17,
	YACK_IF_GOTO = 19,
	YACK_DIALOG_CHOICE_FIRST = 100,
	YACK_CHOICE_OVERRIDE = 108,
	YACK_DIALOG_CHOICE_LAST = 150,
};

typedef struct yack_statement_t {
	enum yack_opcode_t opcode;
	uint32_t line;
	uint32_t flags;
	uint32_t num_conditions;
	ng_string_t conditions[16];
	ng_string_t param1;
	ng_string_t param2;
} yack_statement_t;

typedef struct yack_t {
	stream_t stream;
	const char *strings[YACK_MAX_STRINGS];
	size_t num_strings;
	yack_statement_t statements[YACK_MAX_STATEMENTS];
	size_t num_statements;
} yack_t;

typedef struct sort_entity_t {
	entity_t *e;
	uint32_t index;
	float zsort_id;
} sort_entity_t;

typedef struct translation_entry_t {
	int key;
	ng_string_t value;
} translation_entry_t;

typedef struct func_params_t {
	ng_value_t data[10];
	uint8_t count;
} func_params_t;

typedef struct dict_reader_t {
	ng_pack_data_t data;
	uint32_t pos;
} dict_reader_t;

typedef struct dict_writer_t {
	arena_t *arena;
	ng_value_t dict;
	uint32_t level;
	uint8_t new_line;
	FILE *file;
} dict_writer_t;

typedef enum rwd_token_type_t {
	RWD_TOKEN_STRING,
	RWD_TOKEN_SPACE,
	RWD_TOKEN_NUMBER,
	RWD_TOKEN_COLON,
	RWD_TOKEN_COMMA,
	RWD_TOKEN_LBRACE,
	RWD_TOKEN_RBRACE,
	RWD_TOKEN_LBRACKET,
	RWD_TOKEN_RBRACKET,
	RWD_TOKEN_EOF
} rwd_token_type_t;

typedef struct rwd_token_t {
	rwd_token_type_t type;
	uint32_t start;
	uint32_t len;
} rwd_token_t;

typedef struct sayline_t {
	ng_string_t text;
	ng_string_t anim;
	uint32_t flags;
	uint32_t id;
} sayline_t;

typedef enum dispatch_result_t {
	DISPATCH_RESULT_OK,
	DISPATCH_RESULT_QUEUED,
	DISPATCH_RESULT_FAILED,
	DISPATCH_RESULT_DONE = 4
} dispatch_result_t;

typedef struct sayline_slot_t {
	entity_t *actor;
	uint32_t flags;
	uint32_t sid;
	float time_left;
	uint8_t is_talking;
} sayline_slot_t;

typedef struct dialog_t {
	yack_t yack;
	entity_t *e1;
	entity_t *e2;
	uint32_t pc;
	uint8_t trace;
	uint8_t showing_choices;
	uint8_t wait_for_talking;
	uint8_t deleted;
	uint8_t doing_init;
	uint8_t parrot_choices;
	float wait_until_gametime;
	uint32_t wait_for_tid;
	int32_t choice_limit;
	int32_t choice_count;
	uint32_t line_number;
	yack_statement_t *choices[50];
	uint32_t choice_redirect[50];
	uint8_t is_done;
	uint8_t yack_started;
	uint8_t pause_yack;
	ng_string_t actor1;
	ng_string_t name;
	ng_string_t override_label;
} dialog_t;

typedef struct exec_code_cache_t {
	size_t key;
	ng_string_t value;
} exec_code_cache_t;

typedef struct event_id_map_item_t {
	uint32_t key;
	ng_string_t value;
} event_id_map_item_t;

typedef struct active_event_id_map_item_t {
	uint32_t key;
	FMOD_STUDIO_EVENTINSTANCE *value;
} active_event_id_map_item_t;

typedef struct event_cached_event_map_item_t {
	uint32_t key;
	FMOD_STUDIO_EVENTDESCRIPTION *value;
} event_cached_event_map_item_t;

typedef struct programmer_sound_map_item_t {
	uint32_t key;
	ng_string_t value;
} programmer_sound_map_item_t;

typedef struct ng_settings_t {
	ng_point_t SAFE_SAYLINE_MARGIN;
	int32_t INPUT_ON_DELAY;
	int32_t CACHE_KEEP_GENERATIONS;
	int32_t CACHE_SPRITE_TRANSITIONS;
	int32_t CACHE_VERBOSE;
	int32_t SAYLINE_MODE;
	ng_point_t SAFE_AREA_OFFSET;
	ng_point_t CONTROLLER_SPEED;
	float TIME_SCALE;
	float CAMERA_SHAKE;
	float CAMERA_SHAKE_DECAY;
	float CACHE_KEEP_TIME;
	float ADHOCALYTICS;
	float SAYLINE_SKIP_DELAY;
	float SAFE_AREA_SIZE;
	float LONG_HOLD_TIME;
	float TOUCH_SCALE_UP;
	float TOUCH_SCALE_DOWN;
	float TOUCH_HIT_EPSILON;
	float GARBAGE_COLLECT_TIME;
	float GARBAGE_COLLECT_LEVEL;
	float WALK_SPEED;
	float FAST_WALK_SPEED;
	float WHEEL_SPEED;
	float INPUT_MODE_CHANGE_DELAY;
	float CAMERA_SPEED;
	float SAYLINE_SPEED;
	float DOUBLE_CLICK_TIME;
	float SWIPE_TIME;
	int32_t PAUSE_WHEN_IDLE;
	int32_t SHOW_FPS;
	int32_t SHOW_TEXTURES;
	int32_t SHOW_SOUNDS;
	int32_t DEBUGGER;
	int32_t DEBUG_HIDE_UI;
	int32_t DEBUG_HIDE_ACTORS;
	int32_t DEBUG_HIDE_SPINE;
	int32_t DEBUG_SHOW_OBJECTS;
	int32_t DEBUG_SHOW_TRIGGERS;
	int32_t DEBUG_SHOW_WALKBOXES;
	int32_t DEBUG_SHOW_ACTOR_POSITIONS;
	int32_t DEBUG_SHOW_LOADS;
	uint32_t DEBUG_TRANSLATION_TEXT;
	ng_string_t DEBUG_FLAGS;
	int32_t TOUCH_MOVED_SLOP;
	int32_t TOUCH_SWIPE_DISTANCE;
	int32_t TOUCH_SWIPE_LATERAL_LIMIT;
	uint8_t TESTER_PICKUP;
	uint8_t TESTER_JUMP;
	uint8_t TESTER_GLOBALS;
	uint8_t RUN_NO_FOCUS;
	uint8_t RIGHT_CLICK_SKIPS_DIALOG;
	uint8_t DISPLAY_WARNINGS;
	uint8_t NO_ACHIEVEMENTS;
	uint8_t PRELOADING;
	uint8_t TESTER;
	uint8_t CURSOR_IN_SCREENSHOT;
	uint8_t LOCAL_ACHIEVEMENTS;
	uint8_t SHOW_ACHIEVEMENTS;
	uint8_t DISABLE_CONTROLLER;
	uint8_t FORCE_TOUCH;
	uint8_t FORCE_CONTROLLER;
	uint8_t INIT_STEAM;
	uint8_t WATERMARK_DOTS;
	uint8_t ENFORCE_VERSION;
} ng_settings_t;

typedef struct saveload_cache_entry_t {
	ng_value_t dict;
	ng_pack_data_t image;
	uint8_t valid;
} saveload_cache_entry_t;

typedef enum ng_layout_units_t {
	LAYOUT_POINTS = 0x0,
	LAYOUT_PIXELS = 0x1
} ng_layout_units_t;

typedef struct ng_key_bindings_t {
	int32_t SKIP_DIALOG;
	int32_t SKIP_DIALOG2;
	int32_t SKIP_DIALOG3;
	int32_t PAUSE_GAME;
	int32_t OPTIONS;
	int32_t DEBUG_OPTIONS;
	int32_t DEBUG_SAVE;
	int32_t DEBUG_LOAD;
	int32_t DEBUG_LOAD_AUTOSAVE;
	int32_t DEBUG_HIDE_LAYER_F;
	int32_t DEBUG_HIDE_LAYER_B;
	int32_t DEBUG_ANIM_CONTROLLER;
	int32_t DEBUG_RESTART_GAME;
	int32_t DEBUG_GOTO_ERROR;
	int32_t DEBUG_SHOW_LOADS;
	int32_t DEBUG_CLIP_INFO;
	int32_t DEBUG_SCREEN_SHOT;
	int32_t DEBUG_NOUI;
	int32_t DEBUG_FULLSCREEN;
	int32_t FAST_QUIT;
	int32_t QUIT;
	int32_t EFFECTS_VOLUME_UP;
	int32_t EFFECTS_VOLUME_DOWN;
	int32_t MUSIC_VOLUME_UP;
	int32_t MUSIC_VOLUME_DOWN;
	int32_t MASTER_VOLUME_UP;
	int32_t MASTER_VOLUME_DOWN;
	int32_t AUDIO_MUTE;
	int32_t OVERRIDE_CUTSCENE;
	int32_t TAKE_SCREENSHOT;
	int32_t TAKE_SCREENSHOTUI;
	int32_t SHOW_DEBUGGER;
	int32_t BREAK_DEBUGGER;
	int32_t BREAK_TESTER;
	int32_t STEP_FRAME;
	int32_t CONTROLLER_LCLICK;
	int32_t CONTROLLER_RCLICK;
	int32_t CLEAR_PREFS;
	int32_t ESC;
	int32_t LEFT;
	int32_t RIGHT;
	int32_t UP;
	int32_t DOWN;
} ng_key_bindings_t;

typedef struct ng_achievement_t {
	ng_string_t name;
	ng_string_t collect;
} ng_achievement_t;

typedef struct ng_user_prefs_t {
	ng_string_t name;
	ng_value_t dict;
	uint8_t dirty;
} ng_user_prefs_t;

typedef struct app_state_t {
	uint64_t last_time;
	arena_t *arena;
	arena_t *temp_arena;
	arena_t *compiler_arena; // scratch space for compiling scripts at runtime
	arena_t *dialog_arenas[2];
	uint8_t dialog_arena_index;
	dink_thread_t *thread;
	ng_string_t pack_path;
	uint8_t pan_enabled;
	uint8_t pan_button_enabled;
	ng_point_t pan_pos;
	entity_t *hover_entity;
	ng_button_t *hover_button;
	ng_game_image_t *hover_image;
	uint32_t rand_seed;
	struct {
		ng_room_t data[MAX_ROOMS];
		uint32_t count;
	} rooms;
	float ignore_next_click_time;
	ng_button_t *down_button;
	uint8_t touchmoved;
	ng_point_t touchbegan_pos;
	uint32_t frame_count;
	uint32_t max_update_intervals;
	int32_t cached_render_quality;
	ng_packfile_scale_t packfile_scale;

	float wb_long_edge_length;
	float wb_edge_sliding_limit;
	float wb_edge_sliding_margin;
	float wb_edge_sliding_deadzone;

	ng_id_t next_room_id;
	ng_id_t object_id;
	ng_id_t actor_id;
	ng_id_t thread_id;
	ng_id_t sound_id;
	ng_id_t audio_instance_id;

	struct {
		ng_font_t data[MAX_FONTS];
		uint8_t count;
	} fonts;

	struct {
		ng_dictionary_t spritesheets;
		ng_image_entry_t *images;
		uint32_t texture_gen; /// bumped when a cached texture is evicted or replaced
		uint32_t generation; /// bumped on room transitions for texture cache generations
		uint32_t touch_frame; /// monotonic frame counter, refreshed every app_frame
	} cache;

	struct {
		ng_image_t *image;
		ng_point_t pos;
	} cursor;

	struct {
		ng_game_images_t images;
		struct ng_game_image_t *free_images; /// recycled images (linked by free_next)
		uint8_t images_dirty;
	} gfx;

	ng_user_prefs_t default_prefs;
	ng_user_prefs_t private_prefs;

	struct {
		FONScontext *fons;
		float dpi_scale;
		uint16_t atlas_gen;
		uint8_t atlas_full;
	} font;

	struct {
		ng_room_t *room;
		ng_game_buttons_t buttons;
		entity_t *actor;
		float device_scale;
		float effective_max_aspect;
		ng_point_t virtual_screen_size;
		ng_point_t reference_screen_size;
		ng_point_t emulated_screen_size;
		ng_point_t device_aspect_ratio;
		ng_point_t window_size;
		ng_rect_t window_margins;
		ng_rect_t screen_frame;
		ng_point_t safe_area_offset;
		float emulated_aspect_ratio;
		float safe_area_size;
		float min_aspect_ratio;
		float max_aspect_ratio;

		uint8_t camera_detached;
		uint8_t camera_paused;
		uint8_t snap_camera;
		uint8_t autofade;
		ng_point_t camera_position;
		ng_point_t camera_offset;
		ng_point_t camera_offset_value;
		ng_point_t camera_follow_offset;
		ng_point_t camera_pos_dest;
		ng_point_t camera_rotate_offset_value;
		ng_point_t camera_shake_offset;
		float camera_zoom_speed;
		float camera_default_zoom_speed;
		float camera_base_zoom;
		float camera_base_zoom_dest;
		float camera_trama;
		float camera_shake_angle;
		float camera_trama_decay;
		float camera_rotate_angle_value;
		ng_motor_t camera_zoom_motor;
		ng_motor_t camera_move_motor;
		ng_motor_t camera_rotate_motor;
		ng_motor_t camera_offset_motor;
		ng_motor_t room_overlay_color_motor;
		uint8_t ship_motion;
		color_t room_overlay_color;
		entity_t *camera_following_actor;
		int32_t set_camera;
		entity_t *screen_entities[MAX_SCREEN_ENTITIES_COUNT];
		uint32_t screen_entities_count;

		struct {
			uint8_t enabled;
			float amount;
			ng_point_t frequency;
			ng_point_t amplitude;
			ng_point_t speed;
			ng_point_t time;
			uint8_t configured;
		} distortion;
		double deform_time;
		float deform_foliage_time[4];
		float deform_writhing_time[3];
		struct {
			uint8_t enabled;
			ng_point_t iris_origin;
			float iris_radius;
			color_t iris_color;
			color_t overlay_color;
			float distortion;
		} spyglass;
		struct {
			uint8_t enabled;
			float ambient_factor[4];
			float dynamic_factor[4];
			float shadow_color[4];
			float midtone_color[4];
			float highlight_color[4];
			float highlight_intensity;
			float highlight_power;
		} lighting;
		/* Lightning flash driven by overlayLightning(color,intensity,flicker,time). */
		struct {
			uint8_t enabled;
			color_t color;
			float intensity;
			float flicker;
		} lightning;
		uint8_t skip_render;
		uint8_t entered_room;
		ng_motor_t master_fade_color_motor;
		int32_t input_on_delay;
		uint32_t room_running_enter_code;
		uint32_t room_running_exit_code;
		uint8_t game_on_start_screen;
		uint32_t input_mode;
		uint8_t doing_refresh;
		float last_click_time;
		float touchbegan_time;
		uint32_t active_touch_id;
		uint32_t finger_1_touch_id;
		uint32_t multigesture_fingers;
		uint8_t touch_scanning;
		float hd_scale;
		ng_point_t half_source;
		ng_point_t screen_size;
		ng_button_t *drag_button_id;
		uint8_t ignore_key_up;
		float turbo;
		float turbo_silent;
		int32_t trace_yack;
		uint32_t sound_listener;
		ng_motor_t overlay_flash_color_motor;
		ng_motor_t overlay_lightning_motor;
		ng_motor_t debug_quick_message_m1;
		ng_motor_t debug_quick_message_m2;
		ng_font_t *debug_quick_font;
		ng_game_image_t *debug_quick_message;
		float debug_quick_message_time;
		uint8_t debug_quick_message_fading;
		ng_image_t *stan_overlay_image;
		ng_point_t stan_overlay_scale;
		ng_motor_t motor;
	} scene;

	struct {
		ng_value_t root_table;
		dink_t *dink;
		struct {
			dink_nat_func_t data[MAX_NAT_FUNCS];
			uint32_t count;
		} nat_funcs;
		struct {
			uint32_t thread_hint;
			dink_thread_t data[MAX_THREADS];
			uint32_t count;
		} threads;
		struct dink_func_closure_t *free_frames;
		FILE *log_file;
		exec_code_cache_t *exec_code;
		uint8_t booted;
	} vm;

	struct {
		entity_t data[MAX_ENTITIES];
		uint32_t count;
		uint32_t free_count; /// recycled slots of deleted entities
		uint32_t free_indices[MAX_ENTITIES];
	} entities;

	sayline_slot_t say_lines[MAX_SAY_LINES];
	float sayline_time;

	struct {
		float game_time;
		float frame_time;
		float game_speed;
		int cutscene_id;
		ng_value_t cutscene_override_code;
		uint8_t doing_override;
		uint32_t zsort_id;
		uint32_t input_state;
		struct {
			uint32_t data[MAX_INPUT_STATES];
			uint32_t count;
		} input_states;
		ng_string_t language;
		ng_string_t language_vo;
		uint32_t game_running_state;
	} game;

	struct {
		arena_t *arena;
		FMOD_SYSTEM *system;
		FMOD_STUDIO_SYSTEM *studio_system;
		FMOD_STUDIO_BANK *banks[MAX_BANKS];
		uint8_t bank_count;
		FMOD_STUDIO_EVENTINSTANCE *instance;
		event_id_map_item_t *event_id_map;
		active_event_id_map_item_t *active_event_instance_map;
		event_cached_event_map_item_t *event_cached_event_map;
		programmer_sound_map_item_t *programmer_sound_map;
		uint32_t *local_sounds;
		uint8_t volume_mute;
		uint8_t lang_bank;
		os_mutex_t callback_mutex;
	} audio;

	dialog_t dialog;
	ng_value_t temp_first_dict;
	ng_value_t first_dict;
	ng_motor_t room_fade_color_motor;

	ng_settings_t settings;
	saveload_cache_entry_t save_load_cache[10];

	struct {
		uint8_t show_debug;
		uint8_t show_hotspot;
		uint8_t show_path;
		uint8_t ignore_walkbox_set;
	} debug;

	struct {
		uint32_t keys[356];
		uint32_t inv_keys[356];
		ng_modifier_keymap_t modifier_keys[0xc];
		ng_key_bindings_t key_bindings;
		uint8_t keys_down[356];
		void *gamepad;
		uint32_t gamepad_id;
		uint8_t controller_left_nonzero;
		uint8_t controller_right_nonzero;
	} input;

	ng_animation_t animations[MAX_ANIMATIONS];
	uint32_t animation_count;
	uint32_t anim_free[MAX_ANIMATIONS];
	uint32_t anim_free_count;
	uint32_t spine_next_update_interval_counter;

	pool_t audio_pool;

	uint8_t regex_initialized;
	int argc;
	char **argv;

	struct {
		ng_value_t save_dict;
		ng_pack_data_t screenshot_data;
		int32_t slot;
		uint8_t pending;
	} save;

	struct {
		ng_value_t defines;
		ng_achievement_t *cache;
	} achievements;

} app_state_t;

app_state_t *state = 0;

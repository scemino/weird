typedef struct ng_button ng_button;

static struct {
    sg_pass_action pass_action;
    sgl_pipeline pip;
    uint64_t last_time;
    arena_t* arena;
    dink_thread_t* thread;
    const char* pack_path;
    struct {
        ng_image * image;
        ng_point_t pos;
    } cursor;
    bool start;
    uint8_t pan_enabled;
    uint8_t pan_button_enabled;
    ng_point_t pan_pos;
    entity_t* hover_entity;
    ng_button* hover_button;
    ng_game_image* hover_image;
    struct {
        ng_value_t data;
    } default_prefs;
    struct {
        ng_value_t data;
    } private_prefs;
} state = {0};
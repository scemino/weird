static struct {
    sg_pass_action pass_action;
    sgl_pipeline pip;
    uint64_t last_time;
    arena_t* arena;
    dink_thread_t* thread;
    dink_func_t *system_helpers_main;
    dink_func_t *start_game;
    dink_func_t *_hoverObject;
    const char* pack_path;
    struct {
        ng_image * image;
        ng_point_t pos;
    } cursor;
    bool start;
    uint8_t pan_enabled;
    uint8_t pan_button_enabled;
    ng_point_t pan_pos;
} state = {0};
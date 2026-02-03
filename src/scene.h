typedef struct ng_button ng_button;

typedef struct ng_game_images {
    ng_game_image* data[1024];
    uint32_t count;
} ng_game_images;

typedef struct ng_game_buttons {
    ng_button* data[1024];
    uint32_t count;
} ng_game_buttons;

typedef struct ng_pos_stack {
    ng_point_t data[10];
    uint32_t count;
} ng_pos_stack;

static struct {
    ng_room* room;
    ng_game_images images;
    ng_game_buttons buttons;
    ng_point_t camera_pos;
    ng_pos_stack pos_stack;
} scene_state = {0};

void scene_set_room(ng_room* room) {
    scene_state.room = room;
    // scene_state.camera_pos = (ng_point_t){room->room_size.x/2.0f, 0};
}

ng_room* scene_get_room(void) {
    return scene_state.room;
}

void scene_add(ng_game_image* image) {
    NG_ASSERT(scene_state.images.count < 1024);
    scene_state.images.data[scene_state.images.count++] = image;
}

uint8_t scene_is_image_valid(ng_game_image* image) {
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        if(scene_state.images.data[i] == image && scene_state.images.data[i]->deleted == 0) {
            return 1;
        }
    }
    return 0;
}

void scene_delete_image(ng_game_image* image) {
    for(uint32_t i = 0; i < scene_state.buttons.count; i++) {
        if(scene_state.buttons.data[i]->img == image) {
            scene_state.buttons.data[i]->deleted = 1;
        }
    }
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        if(scene_state.images.data[i] == image) {
            scene_state.images.data[i]->deleted = 1;
        }
    }
}

void scene_add_button(ng_button* button) {
    NG_ASSERT(scene_state.buttons.count < 1024);
    scene_state.buttons.data[scene_state.buttons.count++] = button;
}

static void _draw_rect(float x, float y, float w, float h){
    sgl_v2f(x, y);
    sgl_v2f(x, y);
    sgl_v2f(x+w, y);
    sgl_v2f(x, y+h);
    sgl_v2f(x+w, y+h);
    sgl_v2f(x+w, y+h);
}

static void _draw_corner(float x, float y, float rx, float ry){
    static float _SIN[16] = {
        0.000000f, 0.104528f, 0.207912f, 0.309017f,
        0.406737f, 0.500000f, 0.587785f, 0.669131f,
        0.743145f, 0.809017f, 0.866025f, 0.913545f,
        0.951057f, 0.978148f, 0.994522f, 1.000000f,
    };

    x -= rx;
    y -= ry;
    sgl_v2f(x, y);
    for(int i = 0; i < 16; ++i){
        sgl_v2f(x, y);
        sgl_v2f(x+(rx*_SIN[15-i]), y+(ry*_SIN[i]));
    }
    sgl_v2f(x+(rx*_SIN[0]), y+(ry*_SIN[15]));
}

static void _draw_rect_radius(float x, float y, float w, float h, float r){
    if(r <= 0.0f){
        _draw_rect(x, y, w, h);
        return;
    }
    
    const float two_r = r + r;
    _draw_corner(x, y, -r, -r);
    _draw_corner(x + w, y, r, -r);
    _draw_rect(x + r, y, w - two_r, r);

    _draw_corner(x, y + h, -r, r);
    _draw_corner(x + w, y + h, r, r);
    _draw_rect(x + r, y + h - r, w - two_r, r);
    
    _draw_rect(x, y + r, r, h - two_r);
    _draw_rect(x + r, y + r, 0, h - two_r);
    
    _draw_rect(x, y + r, r, h - two_r);
    _draw_rect(x + r, y + r, 0, h - two_r);
    _draw_rect(x + w - r, y + r, -two_r, h - two_r);
    _draw_rect(x + w, y, 0, h - two_r);

    _draw_rect(x + w - two_r, y, -two_r, h - two_r);
    _draw_rect(x + w - two_r, y, 0, h - two_r);
    _draw_rect(x + r, y + r, w - two_r, h - two_r);
    _draw_rect(x + w - r, y + r, r, h - two_r);
}

void _scene_render_image(ng_game_image* img, ng_point_t parent_pos) {
    if(img->deleted || img->hidden)
        return;
    if(img->type == IMG_TEXT) {
        float scalex = img->scale.x;
        if(img->scale.x == 0) scalex = 1.0f;
        font_render(img->font, parent_pos.x + img->pos.x - scene_state.camera_pos.x, SCREEN_HEIGHT - (parent_pos.y + img->pos.y - scene_state.camera_pos.y), scalex, img->text, img->color, img->flags);
    } else if(img->type == IMG_SHAPE) {
        sgl_c4f(img->color.r, img->color.g, img->color.b, img->color.a);
        sgl_disable_texture();
        sgl_begin_triangle_strip();
        _draw_rect_radius(parent_pos.x + img->pos.x + img->rect.pos.x, (parent_pos.y + img->pos.y + img->rect.pos.y), img->rect.size.x, img->rect.size.y, img->radius);
        sgl_end();
        sgl_enable_texture();
    } else if(img->image && img->image->ss_img) {
        float x = parent_pos.x + img->pos.x - scene_state.camera_pos.x;
        float y = SCREEN_HEIGHT - (parent_pos.y + img->pos.y - scene_state.camera_pos.y);
        gfx_draw_sprite(img->image, (ng_point_t){x, y}, img->color.a);
    }
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        ng_game_image* child = scene_state.images.data[i];
        if(child->parent == img && !child->deleted) {
            _scene_render_image(child, ng_add(img->pos, parent_pos));
        }
    }
}

void scene_render(void) {
    sgl_matrix_mode_projection();
    sgl_load_identity();
    sgl_ortho(0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0.0f, -1.0f, +1.0f);

    // render images
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        ng_game_image* img = scene_state.images.data[i];
        if(!img->parent && !img->deleted && !img->hidden) {
            _scene_render_image(img, (ng_point_t){0, 0});
        }
    }
}

void scene_img_push_pop_frozen(int32_t delta) {
  for(uint32_t i = 0; i < scene_state.images.count; i++) {
      ng_game_image* child = scene_state.images.data[i];
      child->frozen += delta;
  }
}

void scene_update(float elapsed_s) {
    for(uint32_t i = 0; i < scene_state.images.count; i++) {
        if(!scene_state.images.data[i]->deleted) {
            ng_game_image* img = scene_state.images.data[i];
            if(img->alpha_motor.enabled) {
                ng_motor_update(&img->alpha_motor, elapsed_s);
                img->color.a = img->alpha_motor.alpha;
            }
            if(img->pos_motor.enabled) {
                ng_motor_update(&img->pos_motor, elapsed_s);
                img->pos = img->pos_motor.pos;
            }
        }
    }
}
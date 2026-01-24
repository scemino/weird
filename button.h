typedef struct ng_button {
  ng_value_t* id;
  ng_game_image* img;
  ng_value_t* parent;
  ng_value_t* code;
  uint8_t is_hover;
  uint8_t is_pressed;
  uint8_t deleted;
} ng_button;

static ng_point_t btn_pos(ng_button* button) {
    ng_point_t pos = (ng_point_t){0, 0};
    ng_game_image* img=button->img;
    while(img) {
        pos = ng_add(pos, img->pos);
        img = img->parent;
    }
    return pos;
}

static void img_bounds(ng_game_image* img, float bounds[4]) {
    if(img && img->type == IMG_TEXT) {
        ng_font* font = img->font;
        ng_string_t text = img->text;
        font_text_size(font, text, img->flags, bounds);
    } else {
        if(!img || !img->image) return;
        ng_ivec2 size = img->image->ss_img->frame.size;
        bounds[0] = 0.0f;
        bounds[1] = 0.0f;
        bounds[2] = (float)size.x;
        bounds[3] = (float)size.y;
    }
}

static void btn_bounds(ng_button* button, float* bounds) {
    img_bounds(button->img, bounds);
}

static uint8_t is_in_button(ng_button* button, ng_point_t cursor_pos) {
    cursor_pos.y = 960.0f - cursor_pos.y;
    if(!button->img) return 0;
    ng_point_t pos = btn_pos(button);
    float bounds[4] = {0.f};
    btn_bounds(button, bounds);
    if(cursor_pos.x >= pos.x + bounds[0] && cursor_pos.x <= pos.x + bounds[2] &&
       cursor_pos.y >= pos.y + bounds[1] && cursor_pos.y <= pos.y + bounds[3]) {
        return 1;
    }
    return 0;
}
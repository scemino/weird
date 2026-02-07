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
    if(!img || img->type == IMG_SPINE) {
        bounds[0] = 0.0f;
        bounds[1] = 0.0f;
        bounds[2] = 0.0f;
        bounds[3] = 0.0f;
    } else if(img->type == IMG_TEXT) {
        ng_font* font = img->text.font;
        ng_string_t text = img->text.text;
        font_text_size(font, text, img->text.flags, bounds);
    } else if(img->type == IMG_SHAPE) {
        bounds[0] = img->shape.rect.pos.x;
        bounds[1] = img->shape.rect.pos.y;
        bounds[2] = (float)img->shape.rect.pos.x+img->shape.rect.size.x;
        bounds[3] = (float)img->shape.rect.pos.y+img->shape.rect.size.y;
    } else if(img->type == IMG_IMAGE) {
        if(img->image && img->image->ss_img) {
            ng_ivec2 pos = img->image->ss_img->frame.pos;
            ng_ivec2 size = img->image->ss_img->frame.size;
            bounds[0] = (float)pos.x;
            bounds[1] = (float)pos.y;
            bounds[2] = (float)pos.x+size.x;
            bounds[3] = (float)pos.y+size.y;
        } else {
            bounds[0] = 0.0f;
            bounds[1] = 0.0f;
            bounds[2] = 0.0f;
            bounds[3] = 0.0f;
        }
    } else {
        NG_ASSERT(0 && "Invalid image type");
    }
}

static void btn_bounds(ng_button* button, float* bounds) {
    img_bounds(button->img, bounds);
}

static uint8_t is_in_button(ng_button* button, ng_point_t cursor_pos) {
    cursor_pos.y = SCREEN_HEIGHT - cursor_pos.y;
    if(!button->img) return 0;
    ng_point_t pos = btn_pos(button);
    float bounds[4] = {0.f};
    btn_bounds(button, bounds);
    if(cursor_pos.x >= pos.x && cursor_pos.x <= pos.x + bounds[2] - bounds[0] &&
       cursor_pos.y >= pos.y && cursor_pos.y <= pos.y + bounds[3] - bounds[1]) {
        return 1;
    }
    return 0;
}

static uint8_t is_hover_image(ng_game_image* image, ng_point_t cursor_pos) {
    if(!image || !image->image) return 0;
    ng_point_t pos = image->pos;
    float bounds[4] = {0.f};
    img_bounds(image, bounds);
    if(cursor_pos.x >= pos.x && cursor_pos.x <= pos.x + bounds[2] - bounds[0] &&
       cursor_pos.y >= pos.y && cursor_pos.y <= pos.y + bounds[3] - bounds[1]) {
        return 1;
    }
    return 0;
}
#define SCREEN_WIDTH (1280.f)
#define SCREEN_HEIGHT (960.f)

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
    if(!img) {
        bounds[0] = 0.0f;
        bounds[1] = 0.0f;
        bounds[2] = 0.0f;
        bounds[3] = 0.0f;
    } else if(img->type == IMG_TEXT) {
        ng_font* font = img->font;
        ng_string_t text = img->text;
        font_text_size(font, text, img->flags, bounds);
    } else if(img->type == IMG_SHAPE) {
        bounds[0] = img->rect.pos.x;
        bounds[1] = img->rect.pos.y;
        bounds[2] = (float)img->rect.pos.x+img->rect.size.x;
        bounds[3] = (float)img->rect.pos.y+img->rect.size.y;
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
    if(cursor_pos.x >= pos.x + bounds[0] && cursor_pos.x <= pos.x + bounds[2] &&
       cursor_pos.y >= pos.y + bounds[1] && cursor_pos.y <= pos.y + bounds[3]) {
        return 1;
    }
    return 0;
}
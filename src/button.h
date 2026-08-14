static ng_point_t img_pos(ng_game_image* img) {
    ng_point_t pos = (ng_point_t){0, 0};
    while(img) {
        if(!img->parent && img->is_scene_root) {
            pos = ng_add(pos, (ng_point_t){img->pos.x, state->scene.screen_height - img->pos.y});
        } else if(img->parent) {
            pos = ng_add(pos, (ng_point_t){img->pos.x, -img->pos.y});
        } else {
            pos = ng_add(pos, img->pos);
        }
        img = img->parent;
    }
    return pos;
}

static void img_bounds(ng_game_image* img, float bounds[4]) {
    if(!img || img->type == IMG_SPINE) {
        // TODO: implement bounds for spine images
        bounds[0] = 0.0f;
        bounds[1] = 0.0f;
        bounds[2] = 0.0f;
        bounds[3] = 0.0f;
    } else if(img->type == IMG_TEXT) {
        bounds[0] = -img->text->bounds_w * 0.5f;
        bounds[1] = -img->text->bounds_h * 0.5f;
        bounds[2] = img->text->bounds_w * 0.5f;
        bounds[3] = img->text->bounds_h * 0.5f;
    } else if(img->type == IMG_LINE) {
        bounds[0] = img->line.p1.x;
        bounds[1] = img->line.p1.y;
        bounds[2] = img->line.p2.x;
        bounds[3] = img->line.p2.y;
    }else if(img->type == IMG_SHAPE) {
        bounds[0] = -rect_width(img->shape.rect) * 0.5f;
        bounds[1] = -rect_height(img->shape.rect) * 0.5f;
        bounds[2] = rect_width(img->shape.rect) * 0.5f;
        bounds[3] = rect_height(img->shape.rect) * 0.5f;
    } else if(img->type == IMG_IMAGE) {
        if(img->image.image && img->image.image->ss_img) {
            ng_spritesheet_image* ss_img = img->image.image->ss_img;
            bounds[0] = ss_img->spriteSourceSize.x1 - ss_img->sourceSize.x * 0.5f;
            bounds[1] = ss_img->spriteSourceSize.y1 - ss_img->sourceSize.y * 0.5f;
            bounds[2] = bounds[0] + rect_width(ss_img->spriteSourceSize);
            bounds[3] = bounds[1] + rect_height(ss_img->spriteSourceSize);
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

static void _img_bounds(ng_game_image* img, float* bounds) {
    if(!img) {
        bounds[0] = 0.0f;
        bounds[1] = 0.0f;
        bounds[2] = 0.0f;
        bounds[3] = 0.0f;
        return;
    }
    img_bounds(img, bounds);
    ng_point_t pos = img_pos(img);
    bounds[0] += pos.x;
    bounds[1] += pos.y;
    bounds[2] += pos.x;
    bounds[3] += pos.y;
}

static ng_point_t img_size(ng_game_image* img) {
  float bounds[4];
  img_bounds(img, bounds);
  return (ng_point_t){fabs(bounds[2]-bounds[0]), fabs(bounds[3]-bounds[1])};
}

static void btn_bounds(ng_button* button, float* bounds) {
    // for each image where button->img is the parent, get the bounds and union them
    _img_bounds(button->img, bounds);
    for (uint32_t i = 0; i < state->gfx.images.count; i++) {
        if(state->gfx.images.data[i]->parent == button->img && !state->gfx.images.data[i]->deleted) {
            float img_bnds[4] = {0.f};
            _img_bounds(state->gfx.images.data[i], img_bnds);
            if(img_bnds[0] < bounds[0]) bounds[0] = img_bnds[0];
            if(img_bnds[1] < bounds[1]) bounds[1] = img_bnds[1];
            if(img_bnds[2] > bounds[2]) bounds[2] = img_bnds[2];
            if(img_bnds[3] > bounds[3]) bounds[3] = img_bnds[3];
        }
    }
}

static uint8_t img_is_ui_root_chain(ng_game_image* img) {
    while(img->parent) img = img->parent;
    return img->is_scene_root;
}

static uint8_t is_in_button(ng_button* button, ng_point_t cursor_pos) {
    if(!button->img) return 0;
    if(!img_is_ui_root_chain(button->img)) {
        cursor_pos.y = SCREEN_HEIGHT - cursor_pos.y;
    }
    float bounds[4] = {0.f};
    btn_bounds(button, bounds);
    if(cursor_pos.x >= (bounds[0]) && cursor_pos.x <= (bounds[2]) &&
       cursor_pos.y >= (bounds[1]) && cursor_pos.y <= (bounds[3])) {
        return 1;
    }
    return 0;
}

static uint8_t is_hover_image(ng_game_image* image, ng_point_t cursor_pos) {
    if(!image || !image->image.image || (image->type != IMG_IMAGE && image->type != IMG_TEXT)) return 0;
    if(!img_is_ui_root_chain(image)) {
        cursor_pos.y = SCREEN_HEIGHT - cursor_pos.y;
    }
    float bounds[4] = {0.f};
    _img_bounds(image, bounds);
    if(cursor_pos.x >= (bounds[0]) && cursor_pos.x <= (bounds[2]) &&
       cursor_pos.y >= (bounds[1]) && cursor_pos.y <= (bounds[3])) {
        return 1;
    }
    return 0;
}
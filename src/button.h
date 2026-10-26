static ng_point_t img_pos(ng_game_image* img) {
    ng_point_t pos = (ng_point_t){0, 0};
    while(img) {
        pos = ng_add(pos, img->pos);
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
        ng_text_t* t = img->text;
        float w = t->bounds_w, h = t->bounds_h;
        float x0;
        switch(t->flags & 0x70000000) {
            case ALIGN_LEFT: x0 = 0.0f; break;
            case ALIGN_RIGHT: x0 = -w; break;
            default: x0 = -w * 0.5f; break;
        }
        bounds[0] = x0;
        bounds[2] = x0 + w;
        bounds[1] = -h * 0.5f;
        bounds[3] =  h * 0.5f;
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
    } else if (img->type == IMG_ANIM_SPRITE) {
        bounds[0] = bounds[1] = bounds[2] = bounds[3] = 0.0f;
        ng_animation_t* anim = img->anim_sprite.current_animation;
        if(anim) {
            int has_bounds = 0;
            for(int i = 0; i < anim->layer_count; i++) {
                ng_animation_layer_t* layer = &anim->layers[i];
                if(layer->hidden || layer->frame_count == 0) continue;
                int32_t fi = layer->force_frame;
                if(fi == -1) {
                    fi = layer->total_time > 0.f
                        ? (int32_t)(layer->current_time / layer->total_time * layer->frame_count) : 0;
                    if(fi < 0) fi = 0;
                    else if(fi > (int32_t)layer->frame_count - 1) fi = (int32_t)layer->frame_count - 1;
                }
                ng_animation_frame_t* frame = &layer->frames[fi];
                if(!frame->image || !frame->image->ss_img) continue;
                ng_spritesheet_image* ss_img = frame->image->ss_img;
                float x1 = ss_img->spriteSourceSize.x1 - ss_img->sourceSize.x * 0.5f + frame->offset.x + anim->offset.x;
                float y1 = ss_img->spriteSourceSize.y1 - ss_img->sourceSize.y * 0.5f + frame->offset.y + anim->offset.y;
                float x2 = x1 + rect_width(ss_img->spriteSourceSize);
                float y2 = y1 + rect_height(ss_img->spriteSourceSize);
                if(!has_bounds) {
                    bounds[0] = x1; bounds[1] = y1; bounds[2] = x2; bounds[3] = y2;
                    has_bounds = 1;
                } else {
                    if(x1 < bounds[0]) bounds[0] = x1;
                    if(y1 < bounds[1]) bounds[1] = y1;
                    if(x2 > bounds[2]) bounds[2] = x2;
                    if(y2 > bounds[3]) bounds[3] = y2;
                }
            }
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
    float parent_x = 0.f, parent_y = 0.f, outer_scale = 1.0f;
    ng_game_image* p = button->parent;
    while (p) {
        parent_x += p->pos.x;
        parent_y += p->pos.y;
        outer_scale = p->scale.x ? p->scale.x : 1.0f;
        p = p->parent;
    }

    if (!button->img) { bounds[0]=bounds[1]=bounds[2]=bounds[3]=0.f; return; }

    float local[4];
    img_bounds(button->img, local);

    bounds[0] = parent_x + (button->img->pos.x + local[0]) * outer_scale;
    bounds[2] = parent_x + (button->img->pos.x + local[2]) * outer_scale;
    bounds[1] = parent_y + (button->img->pos.y + local[1]) * outer_scale;
    bounds[3] = parent_y + (button->img->pos.y + local[3]) * outer_scale;
}

static uint8_t is_in_button(ng_button* button, ng_point_t cursor_pos) {
    if(!button->img) return 0;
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
    float bounds[4] = {0.f};
    _img_bounds(image, bounds);
    if(cursor_pos.x >= (bounds[0]) && cursor_pos.x <= (bounds[2]) &&
       cursor_pos.y >= (bounds[1]) && cursor_pos.y <= (bounds[3])) {
        return 1;
    }
    return 0;
}
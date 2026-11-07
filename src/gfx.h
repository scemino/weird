#define SCREEN_WIDTH (1280.f)
#define SCREEN_HEIGHT (960.f)

static void _img_bounds(ng_game_image* img, float* bounds);
static sg_view ng_load_image(ng_image* sprite);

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
    _draw_rect(x + r, y + r, w - two_r, h - two_r);
    _draw_rect(x + w - r, y + r, r, h - two_r);
}

static void gfx_init(void) {
    state->gfx.smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_NEAREST,
    });
}

static void gfx_draw_sprite(ng_image* sprite, color_t color) {
  if(!sprite->image_name.size)
    return;
  sgl_enable_texture();
  sg_view view = ng_load_image(sprite);
  sgl_texture(view, state->gfx.smp);

  sg_image img = sg_query_view_image(view);
  sg_image_desc desc = sg_query_image_desc(img);
  ng_spritesheet_image* ss_img = sprite->ss_img;

    float tx0, ty0, tx1, ty1;
    float px0, py0, px1, py1;

    if(ss_img) {
        tx0 = (float)(ss_img->frame.x1) / desc.width;
        ty0 = (float)(ss_img->frame.y1) / desc.height;
        tx1 = (float)(ss_img->frame.x2) / desc.width;
        ty1 = (float)(ss_img->frame.y2) / desc.height;

        px0 = ss_img->spriteSourceSize.x1 - ss_img->sourceSize.x * 0.5f + sprite->offset.x;
        py0 = (ss_img->sourceSize.y - ss_img->spriteSourceSize.y2) - ss_img->sourceSize.y * 0.5f + sprite->offset.y;
        px1 = px0 + rect_width(ss_img->spriteSourceSize);
        py1 = py0 + rect_height(ss_img->spriteSourceSize);
    } else {
        tx0 = 0.0f;
        ty0 = 0.0f;
        tx1 = 1.0f;
        ty1 = 1.0f;
        float w = sg_query_image_width(img);
        float h = sg_query_image_height(img);
        px0 = -w * 0.5f;
        py0 = -h * 0.5f;
        px1 = w * 0.5f;
        py1 = h * 0.5f;
    }
  
  sgl_begin_quads();
  sgl_c4f(color.r, color.g, color.b, color.a);
  sgl_v2f_t2f(px0, py0, tx0, ty1);
  sgl_v2f_t2f(px1, py0, tx1, ty1);
  sgl_v2f_t2f(px1, py1, tx1, ty0);
  sgl_v2f_t2f(px0, py1, tx0, ty0);
  sgl_end();
}

static void gfx_draw_fill_rect(float x, float y, float w, float h, color_t color) {
    sgl_disable_texture();
    sgl_c4f(color.r, color.g, color.b, color.a);
    sgl_begin_triangle_strip();
    _draw_rect(x, y, w, h);
    sgl_end();
    sgl_enable_texture();
}

static void gfx_draw_anim_layer(ng_anim_sprite* sprite, ng_animation_layer_t* layer, color_t color) {
    if (layer->hidden)
        return;

    int32_t frame_index = layer->force_frame;
    if (frame_index == -1) {
        frame_index = layer->total_time > 0.f
            ? (int32_t)(layer->current_time / layer->total_time * layer->frame_count) : 0;
        if (frame_index < 0)
            frame_index = 0;
        else if (frame_index > (int32_t)layer->frame_count - 1)
            frame_index = (int32_t)layer->frame_count - 1;
    }

    if (frame_index >= 0 && frame_index < (int32_t)layer->frame_count) {
        ng_animation_frame_t* frame = &layer->frames[frame_index];
        if (frame->image) {
            sgl_push_matrix();
            sgl_translate(frame->offset.x, frame->offset.y, 0.f);
            gfx_draw_sprite(frame->image, color);
            sgl_pop_matrix();
        }

        if (frame_index != layer->last_frame && frame->trigger.size && layer->force_frame == -1)
            sprite->trigger = frame->trigger;
    }

    layer->last_frame = frame_index;
}

static void gfx_draw_anim_sprite(ng_anim_sprite* sprite, color_t color) {
    ng_animation_t* cur = sprite->current_animation;
    if (!cur)
        return;

    sgl_translate(cur->offset.x, cur->offset.y, 0.f);
    for (uint32_t i = 0; i < cur->layer_count; i++)
        gfx_draw_anim_layer(sprite, &cur->layers[i], color);
}

static void gfx_draw_image(ng_game_image* img, ng_point_t ro, uint8_t flip_x) {
    if(img->hidden || img->deleted) return;

    ng_point_t t = {
        img->offset.x + img->pos.x + /*img->motor_offset.x*/ + ro.x,
        img->pos.y + img->offset.y + /*img->motor_offset.y*/ + ro.y,
    };
    // float sx = /*img->motor_scale **/ img->scale.x;
    // float sy = /*img->motor_scale **/ img->scale.y;
    float sx = img->scale.x ? img->scale.x : 1.f;
    float sy = img->scale.y ? img->scale.y : 1.f;

    // if(img->scissor) {
    //     gfx_scissor((int)img->scissor_rect.p1.x, (int)img->scissor_rect.p1.y,
    //                 (int)img->scissor_rect.p2.x, (int)img->scissor_rect.p2.y);
    //     sgl_push_matrix();
    //     sgl_translate(t.x, t.y, 0);
    //     sgl_scale(sx, sy, 1.f);
    //     if(img->rotation != 0.f) sgl_rotate(sgl_rad(-img->rotation), 0, 0, 1);
    // } else 
    {
        sgl_push_matrix();
        sgl_translate(t.x, t.y, 0);
        if(img->rotation != 0.f) sgl_rotate(sgl_rad(-img->rotation), 0, 0, 1);
        sgl_scale(sx, sy, 1.f);
    }

    color_t color = img->color;
    if(img->type == IMG_TEXT) {
        font_render_text(img->text, color);
    } else if(img->type == IMG_SHAPE) {
        sgl_c4f(color.r, color.g, color.b, color.a);
        sgl_disable_texture();
        sgl_begin_triangle_strip();
        _draw_rect_radius(img->shape.rect.x1, img->shape.rect.y1, rect_width(img->shape.rect), rect_height(img->shape.rect), img->shape.radius);
        sgl_end();
        sgl_enable_texture();
    } else if(img->type == IMG_LINE) {
        const float line_width = NG_MAX(img->line.width, 1.f);
        ng_point_t p1 = img->line.p1;
        ng_point_t p2 = img->line.p2;
        ng_point_t d = (ng_point_t){p2.x - p1.x, p2.y - p1.y}; // distance
        float len = sqrt(d.x * d.x + d.y * d.y);
        ng_point_t n = (ng_point_t){-d.y / len * (line_width * 0.5f), d.x / len * (line_width * 0.5f)}; // normal vector
        sgl_c4f(color.r, color.g, color.b, color.a);
        sgl_disable_texture();
        sgl_begin_quads();
        sgl_v2f(p1.x + n.x, p1.y + n.y);
        sgl_v2f(p2.x + n.x, p2.y + n.y);
        sgl_v2f(p2.x - n.x, p2.y - n.y);
        sgl_v2f(p1.x - n.x, p1.y - n.y);
        sgl_end();
    } else if(img->type == IMG_IMAGE) {
        if(img->image) {
            gfx_draw_sprite(img->image, color);
        }
    } else if(img->type == IMG_ANIM_SPRITE) {
        gfx_draw_anim_sprite(&img->anim_sprite, color);
    } else if(img->type == IMG_SPINE) {
        ng_spine_t* skeleton = &img->spine;
        spSkeleton *sp_skeleton = skeleton->sp_skel;
        sp_skeleton->color.r = color.r;
        sp_skeleton->color.g = color.g;
        sp_skeleton->color.b = color.b;
        sp_skeleton->color.a = color.a;
        // Scale down the spine skeleton to match the 1.5x reduction applied to spritesheet images
        sgl_scale(1.f/1.5f, 1.f/1.5f, 1.f);
        if (img->spine.world_dirty) {
            spSkeleton_updateWorldTransform(img->spine.sp_skel);
            img->spine.world_dirty = 0;
        }
        spine_draw_layer(&img->spine);
    } else {
        NG_ASSERT(0 && "Invalid image type");
    }

    uint32_t child_order = 0;
    for(uint32_t child_index = 0; child_index < state->gfx.images.count; child_index++) {
        ng_game_image* next_child = 0;
        for(uint32_t i = 0; i < state->gfx.images.count; i++) {
            ng_game_image* img_child = state->gfx.images.data[i];
            if(img_child->parent == img && img_child->child_order > child_order &&
               (!next_child || img_child->child_order < next_child->child_order)) {
                next_child = img_child;
            }
        }
        if(!next_child) break;
        child_order = next_child->child_order;
        gfx_draw_image(next_child, (ng_point_t){0, 0}, flip_x);
    }

    sgl_pop_matrix();

    // if(img->scissor) {
    //     ng_point_t scr = screen_size(LAYOUT_POINTS);
    //     gfx_scissor(0, 0, (int)scr.x, (int)scr.y);
    // }
}

#define SCREEN_WIDTH (1280.f)
#define SCREEN_HEIGHT (960.f)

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
  sgl_enable_texture();
  sgl_texture(sprite->view, state->gfx.smp);

  sg_image img = sg_query_view_image(sprite->view);
  sg_image_desc desc = sg_query_image_desc(img);
  ng_spritesheet_image* ss_img = sprite->ss_img;
  float tx0 = (float)(ss_img->frame.x) / desc.width;
  float ty0 = (float)(ss_img->frame.y) / desc.height;
  float tx1 = (float)(ss_img->frame.x + ss_img->frame.w) / desc.width;
  float ty1 = (float)(ss_img->frame.y + ss_img->frame.h) / desc.height;

  float px0 = ss_img->spriteSourceSize.x - ss_img->sourceSize.x * 0.5f;
  float py0 = ss_img->spriteSourceSize.y - ss_img->sourceSize.y * 0.5f;
  float px1 = px0 + ss_img->spriteSourceSize.w;
  float py1 = py0 + ss_img->spriteSourceSize.h;
  
  sgl_begin_quads();
  sgl_c4f(color.r, color.g, color.b, color.a);
  sgl_v2f_t2f(px0, py0, tx0, ty0);
  sgl_v2f_t2f(px1, py0, tx1, ty0);
  sgl_v2f_t2f(px1, py1, tx1, ty1);
  sgl_v2f_t2f(px0, py1, tx0, ty1);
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

static void gfx_draw_image(ng_game_image* img, int layer, uint8_t is_root, float root_h) {
    if(img->deleted || img->hidden)
        return;

    sgl_push_matrix();

    float x = img->pos.x + img->offset.x;
    float y = is_root ? root_h - img->pos.y - img->offset.y : -img->pos.y - img->offset.y;
    sgl_translate(x, y, 0);
    sgl_translate(img->origin.x, img->origin.y, 0);
    sgl_rotate(sgl_rad(img->rotation), 0, 0, 1);
    sgl_translate(-img->origin.x, -img->origin.y, 0);
    float sx = img->scale.x ? img->scale.x : 1.f;
    float sy = img->scale.y ? img->scale.y : 1.f;
    sgl_scale(sx, sy, 1.f);
    color_t color = img->color;

    if(img->type == IMG_TEXT) {
        font_render_text(img->text, color);
    } else if(img->type == IMG_SHAPE) {
        sgl_c4f(color.r, color.g, color.b, color.a);
        sgl_disable_texture();
        sgl_begin_triangle_strip();
        _draw_rect_radius(img->shape.rect.x, img->shape.rect.y, img->shape.rect.w, img->shape.rect.h, img->shape.radius);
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
        if(img->image.image && img->image.image->ss_img) {
            gfx_draw_sprite(img->image.image, color);
        }
    } else  if(img->type == IMG_SPINE) {
        // if(sspine_instance_valid(img->spine.instance)) {
        //   sspine_set_color(img->spine.instance, (sg_color){color.r, color.g, color.b, color.a});
        //   sspine_set_position(img->spine.instance, (sspine_vec2){x, y});
        //   sspine_draw_instance_in_layer(img->spine.instance, layer);
        // }
    } else {
        NG_ASSERT(0 && "Invalid image type");
    }

    for(uint32_t i = 0; i < state->gfx.images.count; i++) {
        ng_game_image* child = state->gfx.images.data[i];
        if(child->parent == img && !child->deleted) {
            gfx_draw_image(child, layer, 0, root_h);
        }
    }

    sgl_pop_matrix();
}

static void ntt_create_images(arena_t* arena, entity_t* entity) {
    // type: 3: prop, 4: spot, trigger: 5, emitter: 7
    ng_point_t pos = str_parse_point(ng_dict_str(ng_dict(entity->j_dict), NG_STRING("pos")));
    entity->pos = pos;
    int is_spine = ng_dict_int(ng_dict(entity->j_dict), NG_STRING("spine"));
    int is_emitter = ng_dict_int(ng_dict(entity->j_dict), NG_STRING("emitter"));
    if (is_spine) {
        ng_string_t spine_file = ng_dict_str(ng_dict(entity->j_dict), NG_STRING("spinefile"));
        ntt_load_spine(arena, spine_file, entity);
    } else if(!is_emitter) {
        ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), NG_STRING("animations"));
        if(!ng_arr_count(j_animations)) {
            ng_log("Create images: no animations for entity %.*s\n", (int)entity->key.size, entity->key.data);
            dump(entity->j_dict, 1);
            ng_log("\n");
            return;
        }
        ng_dictionary_t *j_animation = ng_arr_dict(j_animations, 0);
        ng_array_t *j_frames = ng_dict_arr(j_animation, NG_STRING("frames"));
        // TODO: WIP, improve this
        if(ng_arr_count(j_frames)) {
            ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
            ng_game_image* game_image = ARENA_ALLOC(arena, ng_game_image);
            game_image->type = IMG_IMAGE;
            game_image->image.image = room_get_image(arena, entity->sheet, j_frame);
            game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
            entity->sprite = game_image;
        }
    }
}

static ng_point_t rect_center(ng_rect rect) {
    return (ng_point_t){
        rect.x + rect.w * 0.5f,
        rect.y + rect.h * 0.5f
    };
}

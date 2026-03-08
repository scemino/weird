#define SCREEN_WIDTH (1280.f)
#define SCREEN_HEIGHT (960.f)

typedef struct ng_image {
    sg_view view;
    ng_spritesheet_image* ss_img;
    struct ng_image* next;
} ng_image;

typedef struct ng_game_images {
    ng_game_image* data[1024];
    uint32_t count;
} ng_game_images;

static struct {
  sg_sampler smp;
  ng_game_images images;
  ng_point_t camera_pos;
  float width;
  float height;
  ng_motor zoom_motor;
} gfx_state;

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

void gfx_init(void) {
    gfx_state.smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_NEAREST,
    });
}

void gfx_draw_sprite(ng_image* sprite, ng_point_t pos, color_t color) {
  sgl_enable_texture();
  sgl_texture(sprite->view, gfx_state.smp);

  sg_image img = sg_query_view_image(sprite->view);
  sg_image_desc desc = sg_query_image_desc(img);
  ng_spritesheet_image* ss_img = sprite->ss_img;
  float tx0 = (float)(ss_img->frame.pos.x) / desc.width;
  float ty0 = (float)(ss_img->frame.pos.y) / desc.height;
  float tx1 = (float)(ss_img->frame.pos.x + ss_img->frame.size.x) / desc.width;
  float ty1 = (float)(ss_img->frame.pos.y + ss_img->frame.size.y) / desc.height;

  float px0 = pos.x + ss_img->spriteSourceSize.pos.x;
  float py0 = pos.y + ss_img->spriteSourceSize.pos.y;
  float px1 = px0 + ss_img->spriteSourceSize.size.x;
  float py1 = py0 + ss_img->spriteSourceSize.size.y;
  
  sgl_begin_quads();
  sgl_v2f_t2f_c4f(px0, py0, tx0, ty0, color.r, color.g, color.b, color.a);
  sgl_v2f_t2f_c4f(px1, py0, tx1, ty0, color.r, color.g, color.b, color.a);
  sgl_v2f_t2f_c4f(px1, py1, tx1, ty1, color.r, color.g, color.b, color.a);
  sgl_v2f_t2f_c4f(px0, py1, tx0, ty1, color.r, color.g, color.b, color.a);
  sgl_end();
}

void color_mix(color_t* out, color_t a, color_t b, float t) {
    out->r = a.r + (b.r - a.r) * t;
    out->g = a.g + (b.g - a.g) * t;
    out->b = a.b + (b.b - a.b) * t;
    out->a = a.a + (b.a - a.a) * t;
}

color_t color_blend(color_t a, color_t b) {
    // color_t out;
    // out.r = (a.r * b.r);
    // out.g = (a.g * b.g);
    // out.b = (a.b * b.b);
    // out.a = (a.a * b.a);
    return a;
}

void gfx_draw_image(ng_game_image* img, ng_point_t parent_pos, color_t color) {
    if(img->deleted || img->hidden)
        return;

    float x = parent_pos.x + img->pos.x;
    float y = parent_pos.y + img->pos.y;
    color = color_blend(img->color, color);

    if(img->type == IMG_TEXT) {
        float scalex = img->scale.x;
        if(img->scale.x == 0) scalex = 1.0f;
        font_render(img->text.font, x, gfx_state.height - y, scalex, img->text.text, color, img->text.flags);
    } else if(img->type == IMG_SHAPE) {
        float local_x = x - img->origin.x;
        float local_y = (img->flip == FLIP_Y) ? gfx_state.height - y + img->origin.y : y - img->origin.y;
        sgl_c4f(color.r, color.g, color.b, color.a);
        sgl_disable_texture();
        sgl_begin_triangle_strip();
        _draw_rect_radius(local_x + img->shape.rect.pos.x, local_y + img->shape.rect.pos.y, img->shape.rect.size.x, img->shape.rect.size.y, img->shape.radius);
        sgl_end();
        sgl_enable_texture();
    } else if(img->type == IMG_LINE) {
        // TODO:
        float local_x = x - img->origin.x;
        float local_y = (img->flip == FLIP_Y) ? gfx_state.height - y + img->origin.y : y - img->origin.y;
        sgl_c4f(color.r, color.g, color.b, color.a);
        sgl_point_size(img->line.width);
        sgl_disable_texture();
        sgl_begin_lines();
        sgl_v2f(local_x + img->line.p1.x, local_y + img->line.p1.y);
        sgl_v2f(local_x + img->line.p2.x, local_y + img->line.p2.y);
        sgl_end();
        sgl_enable_texture();
    } else if(img->type == IMG_IMAGE) {
        if(img->image.image && img->image.image->ss_img) {
            float local_x = x - img->origin.x;
            float local_y = (img->flip == FLIP_Y) ? gfx_state.height - y + img->origin.y : y - img->origin.y;
            gfx_draw_sprite(img->image.image, (ng_point_t){local_x, local_y}, color);
        }
    } else if(img->type == IMG_SPINE) {
        if(sspine_instance_valid(img->spine.instance)) {
          sspine_set_color(img->spine.instance, (sg_color){color.r, color.g, color.b, color.a});
          float local_x = x - img->origin.x;
          float local_y = (img->flip == FLIP_Y) ? gfx_state.height - y + img->origin.y : y - img->origin.y;
          sspine_set_position(img->spine.instance, (sspine_vec2){ .x = local_x, .y = local_y });
          sspine_draw_instance_in_layer(img->spine.instance, 0);
        }
    } else {
        NG_ASSERT(0 && "Invalid image type");
    }
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        ng_game_image* child = gfx_state.images.data[i];
        if(child->parent == img && !child->deleted) {
            gfx_draw_image(child, (ng_point_t){ .x = x, .y = y }, color);
        }
    }
}

void gfx_screensize(float width, float height) {
    gfx_state.width = width;
    gfx_state.height = height;
    float zoom = gfx_state.zoom_motor.float_value <= 0 ? 1.0f : gfx_state.zoom_motor.float_value;
    sgl_ortho(0.0f, width, height, 0.0f, -1.0f, +1.0f);
    sgl_matrix_mode_modelview();
    sgl_load_identity();
    sgl_translate(width*0.5f, height*0.5f, 0.0f);
    sgl_scale(zoom, zoom, 1.0f);
    sgl_translate(-width*0.5f, -height*0.5f, 0.0f);
}

void ntt_create_images(arena_t* arena, entity_t* entity) {
    // type: 3: prop, 4: spot, trigger: 5, emitter: 7
    int is_prop = ng_dict_int(ng_dict(entity->j_dict), "prop");
    ng_point_t pos = str_parse_point(ng_dict_str(ng_dict(entity->j_dict), "pos"));
    entity->pos = pos;
    if(is_prop) {
        entity->origin = pos;
    }
    int is_spine = ng_dict_int(ng_dict(entity->j_dict), "spine");
    int is_emitter = ng_dict_int(ng_dict(entity->j_dict), "emitter");
    if (is_spine) {
        ng_string_t spine_file = ng_dict_str(ng_dict(entity->j_dict), "spinefile");
        load_spine(arena, spine_file, entity);
    } else if(!is_emitter) {
        ng_array_t *j_animations = ng_dict_arr(ng_dict(entity->j_dict), "animations");
        if(!ng_arr_count(j_animations)) {
            ng_log("Create images: no animations for entity %.*s\n", (int)entity->key.size, entity->key.data);
            dump(entity->j_dict, 1);
            ng_log("\n");
            return;
        }
        ng_dictionary_t *j_animation = ng_arr_dict(j_animations, 0);
        ng_array_t *j_frames = ng_dict_arr(j_animation, "frames");
        // TODO: WIP, improve this
        if(ng_arr_count(j_frames)) {
            ng_string_t j_frame = ng_str(ng_arr_v(j_frames, 0));
            ng_game_image* game_image = ARENA_ALLOC(arena, ng_game_image);
            game_image->type = IMG_IMAGE;
            game_image->image.image = room_get_image(arena, entity->sheet, j_frame);
            if(!is_prop) {
                game_image->flip = FLIP_Y;
            }
            // game_image->origin = (ng_point_t){game_image->image.image->ss_img->spriteSourceSize.size.x*0.5f, game_image->image.image->ss_img->spriteSourceSize.size.y*0.5f};
            game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
            entity->sprite = game_image;
        }
    }
}
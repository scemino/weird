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
  float tx1 = tx0 + (float)(ss_img->frame.size.x) / desc.width;
  float ty1 = ty0 + (float)(ss_img->frame.size.y) / desc.height;

  float px0 = ss_img->spriteSourceSize.pos.x + pos.x - ss_img->spriteSourceSize.size.x * 0.5f;
  float py0 = ss_img->spriteSourceSize.pos.y + pos.y - ss_img->spriteSourceSize.size.y * 0.5f;
  float px1 = px0 + ss_img->frame.size.x;
  float py1 = py0 + ss_img->frame.size.y;
  
  sgl_begin_quads();
  sgl_v2f_t2f_c4f(px0, py0, tx0, ty0, color.r, color.g, color.b, color.a);
  sgl_v2f_t2f_c4f(px1, py0, tx1, ty0, color.r, color.g, color.b, color.a);
  sgl_v2f_t2f_c4f(px1, py1, tx1, ty1, color.r, color.g, color.b, color.a);
  sgl_v2f_t2f_c4f(px0, py1, tx0, ty1, color.r, color.g, color.b, color.a);
  sgl_end();
}

void gfx_draw_image(ng_game_image* img, ng_point_t parent_pos) {
    if(img->deleted || img->hidden)
        return;
    if(img->type == IMG_TEXT) {
        float scalex = img->scale.x;
        if(img->scale.x == 0) scalex = 1.0f;
        font_render(img->text.font, parent_pos.x + img->pos.x, gfx_state.height - (parent_pos.y + img->pos.y), scalex, img->text.text, img->color, img->text.flags);
    } else if(img->type == IMG_SHAPE) {
        sgl_c4f(img->color.r, img->color.g, img->color.b, img->color.a);
        sgl_disable_texture();
        sgl_begin_triangle_strip();
        _draw_rect_radius(parent_pos.x + img->pos.x + img->shape.rect.pos.x, (parent_pos.y + img->pos.y + img->shape.rect.pos.y), img->shape.rect.size.x, img->shape.rect.size.y, img->shape.radius);
        sgl_end();
        sgl_enable_texture();
    } else if(img->type == IMG_LINE) {
        // TODO:
        sgl_c4f(img->color.r, img->color.g, img->color.b, img->color.a);
        sgl_disable_texture();
        sgl_begin_lines();
        sgl_v2f(img->line.p1.x, img->line.p1.y);
        sgl_v2f(img->line.p2.x, img->line.p2.y);
        sgl_end();
        sgl_enable_texture();
    } else if(img->type == IMG_IMAGE) {
        if(img->image && img->image->ss_img) {
            float x = parent_pos.x + img->pos.x;
            float y = gfx_state.height - (parent_pos.y + img->pos.y);
            gfx_draw_sprite(img->image, (ng_point_t){x, y}, img->color);
        }
    } else if(img->type == IMG_SPINE) {
        if(sspine_instance_valid(img->spine.instance)) {
          sspine_set_color(img->spine.instance, (sg_color){img->color.r, img->color.g, img->color.b, img->color.a});
          sspine_set_position(img->spine.instance, (sspine_vec2){ .x=img->pos.x + parent_pos.x, .y=img->pos.y + parent_pos.y });
          sspine_draw_instance_in_layer(img->spine.instance, 0);
        }
    } else {
        NG_ASSERT(0 && "Invalid image type");
    }
    for(uint32_t i = 0; i < gfx_state.images.count; i++) {
        ng_game_image* child = gfx_state.images.data[i];
        if(child->parent == img && !child->deleted) {
            gfx_draw_image(child, ng_add(img->pos, parent_pos));
        }
    }
}

void gfx_screensize(float width, float height) {
    gfx_state.width = width;
    gfx_state.height = height;
    sgl_ortho(0.0f, width, height, 0.0f, -1.0f, +1.0f);
}
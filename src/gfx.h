static struct {
  sg_sampler smp;
} gfx_state;

void gfx_init(void) {
    gfx_state.smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_NEAREST,
    });
}

void gfx_draw_sprite(ng_image* sprite, ng_point_t pos, float alpha) {
  sgl_enable_texture();
  sgl_texture(sprite->view, gfx_state.smp);

  sg_image img = sg_query_view_image(sprite->view);
  sg_image_desc desc = sg_query_image_desc(img);
  float tx0 = (float)(sprite->ss_img->frame.pos.x) / desc.width;
  float ty0 = (float)(sprite->ss_img->frame.pos.y) / desc.height;
  float tx1 = tx0 + (float)(sprite->ss_img->frame.size.x) / desc.width;
  float ty1 = ty0 + (float)(sprite->ss_img->frame.size.y) / desc.height;

  float px0 =  sprite->ss_img->spriteSourceSize.pos.x + pos.x - sprite->ss_img->spriteSourceSize.size.x * 0.5f;
  float py0 =  sprite->ss_img->spriteSourceSize.pos.y + pos.y - sprite->ss_img->spriteSourceSize.size.y * 0.5f;
  float px1 = px0 + sprite->ss_img->frame.size.x;
  float py1 = py0 + sprite->ss_img->frame.size.y;
  
  sgl_begin_quads();
  sgl_v2f_t2f_c4f(px0, py0, tx0, ty0, 1.0f, 1.0f, 1.0f, alpha);
  sgl_v2f_t2f_c4f(px1, py0, tx1, ty0, 1.0f, 1.0f, 1.0f, alpha);
  sgl_v2f_t2f_c4f(px1, py1, tx1, ty1, 1.0f, 1.0f, 1.0f, alpha);
  sgl_v2f_t2f_c4f(px0, py1, tx0, ty1, 1.0f, 1.0f, 1.0f, alpha);
  sgl_end();
}

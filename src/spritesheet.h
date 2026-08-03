static void _ng_read_spritesheet_size(ng_dictionary_t *j_frame, ng_point_t *vec) {
  vec->x = ng_dict_int(j_frame, "w", 0);
  vec->y = ng_dict_int(j_frame, "h", 0);
}

static void _ng_read_spritesheet_rect(ng_dictionary_t *j_frame, ng_rect *rect) {
  rect->w = ng_dict_int(j_frame, "w", 0);
  rect->h = ng_dict_int(j_frame, "h", 0);
  rect->x = ng_dict_int(j_frame, "x", 0);
  rect->y = ng_dict_int(j_frame, "y", 0);
}

static void _ng_spritesheet_read_image(ng_spritesheet_image *spritesheet, ng_dictionary_t *j_spritesheet) {
  ng_dictionary_t *j_frame = ng_dict_dict(j_spritesheet, "frame");
  _ng_read_spritesheet_rect(j_frame, &spritesheet->frame);
  ng_dictionary_t *j_spriteSourceSize = ng_dict_dict(j_spritesheet, "spriteSourceSize");
  _ng_read_spritesheet_rect(j_spriteSourceSize, &spritesheet->spriteSourceSize);
  ng_dictionary_t *j_sourceSize = ng_dict_dict(j_spritesheet, "sourceSize");
  _ng_read_spritesheet_size(j_sourceSize, &spritesheet->sourceSize);
}

static ng_spritesheet * ng_read_spritesheet(ng_dictionary_t *j_spritesheet) {
    NG_ASSERT(ng_spritesheets.count<MAX_SPRITESHEETS);
    ng_spritesheet *spritesheet = &ng_spritesheets.data[ng_spritesheets.count++];
    // spritesheet->name = NG_STRING(state->vm.vm->arena, sheet);
    spritesheet->view = sg_alloc_view();
    spritesheet->images.count = 0;
    ng_dictionary_t *j_frames = ng_dict_dict(j_spritesheet, "frames");
    ng_dict_iter_t iter = ng_dict_iter(j_frames);
    char *key;
    while((key = ng_dict_next(&iter))) {
        ng_dictionary_t *j_frame = ng_dict_dict(j_frames, key);
        NG_ASSERT(spritesheet->images.count<MAX_SPRITESHEET_IMAGES);
        ng_spritesheet_image* image = &spritesheet->images.data[spritesheet->images.count++];
        image->name.data = (uint8_t*)key;
        image->name.size = (uint32_t)strlen(key);
        _ng_spritesheet_read_image(image, j_frame);
    }
    return spritesheet;
}

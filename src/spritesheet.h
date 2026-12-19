static void _ng_read_spritesheet_size(ng_dictionary_t *j_frame, ng_point_t *vec) {
	vec->x = ng_dict_int(j_frame, NG_STRING("w"));
	vec->y = ng_dict_int(j_frame, NG_STRING("h"));
}

static void _ng_read_spritesheet_rect(ng_dictionary_t *j_frame, ng_rect_t *rect) {
	rect->x1 = ng_dict_int(j_frame, NG_STRING("x"));
	rect->y1 = ng_dict_int(j_frame, NG_STRING("y"));
	rect->x2 = rect->x1 + ng_dict_int(j_frame, NG_STRING("w"));
	rect->y2 = rect->y1 + ng_dict_int(j_frame, NG_STRING("h"));
}

static void _ng_spritesheet_read_image(ng_spritesheet_image_t *spritesheet, ng_dictionary_t *j_spritesheet) {
	ng_dictionary_t *j_frame = ng_dict_dict(j_spritesheet, NG_STRING("frame"));
	_ng_read_spritesheet_rect(j_frame, &spritesheet->frame);
	ng_dictionary_t *j_spriteSourceSize = ng_dict_dict(j_spritesheet, NG_STRING("spriteSourceSize"));
	_ng_read_spritesheet_rect(j_spriteSourceSize, &spritesheet->spriteSourceSize);
	NG_ASSERT(spritesheet->scale > 0);
	spritesheet->spriteSourceSize.x1 /= spritesheet->scale;
	spritesheet->spriteSourceSize.y1 /= spritesheet->scale;
	spritesheet->spriteSourceSize.x2 /= spritesheet->scale;
	spritesheet->spriteSourceSize.y2 /= spritesheet->scale;
	ng_dictionary_t *j_sourceSize = ng_dict_dict(j_spritesheet, NG_STRING("sourceSize"));
	_ng_read_spritesheet_size(j_sourceSize, &spritesheet->sourceSize);
	spritesheet->sourceSize.x /= spritesheet->scale;
	spritesheet->sourceSize.y /= spritesheet->scale;
}

static ng_spritesheet_t *ng_read_spritesheet(ng_dictionary_t *j_spritesheet, float scale) {
	NG_ASSERT(ng_spritesheets.count < MAX_SPRITESHEETS);
	ng_spritesheet_t *spritesheet = &ng_spritesheets.data[ng_spritesheets.count++];
	spritesheet->images.count = 0;
	ng_dictionary_t *j_frames = ng_dict_dict(j_spritesheet, NG_STRING("frames"));
	ng_dict_iter_t iter = ng_dict_iter(j_frames);
	ng_string_t key;
	while (ng_dict_next(&iter, &key)) {
		ng_dictionary_t *j_frame = ng_dict_dict(j_frames, key);
		NG_ASSERT(spritesheet->images.count < MAX_SPRITESHEET_IMAGES);
		ng_spritesheet_image_t *image = &spritesheet->images.data[spritesheet->images.count++];
		image->name = key;
		image->scale = scale;
		_ng_spritesheet_read_image(image, j_frame);
	}
	return spritesheet;
}

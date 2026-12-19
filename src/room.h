#define MIN_ASPECT_RATIO (4.f / 3.f)
#define MAX_ASPECT_RATIO (16.f / 9.f)
#define NG_HD_POINT_SCALE 1.5f

static void room_exit(arena_t *arena, ng_room *room);
static uint8_t quad_contains_point(ng_quad_t *quad, ng_point_t point, float tolerance);
static void room_remove_all_triggers(ng_room *self);
static ng_value_t savegame_load_value(ng_value_t obj);
static void room_lazy_init(ng_room *this);
static void room_rebuild_walkbox_graph(ng_room *this, uint8_t force);
static double ps_perlin_noise_ex(double x, double persistence);
static void room_push_entity(ng_room *room, entity_t *e);
static ng_string_t best_scaled_filename(ng_string_t filename, float *return_scale);
static void room_purge_deleted(ng_room *room);

static ng_room *ng_room_by_id(uint32_t id) {
	for (uint32_t i = 0; i < state->rooms.count; i++) {
		ng_dictionary_t *table = ng_dict(state->rooms.data[i].table);
		ng_value_t v_id = ng_dict_get(table, NG_STRING("_id"));
		if (v_id.type == NGInteger && ng_int(v_id) == id) {
			return &state->rooms.data[i];
		}
	}
	return 0;
}

static ng_room *room_by_key(ng_string_t name) {
	for (uint32_t i = 0; i < state->rooms.count; i++) {
		ng_string_t key = state->rooms.data[i].key;
		if (str_equals(key, name)) {
			return &state->rooms.data[i];
		}
	}
	return 0;
}

static ng_room *ng_room_by_table(ng_value_t table) {
	for (uint32_t i = 0; i < state->rooms.count; i++) {
		if (ng_dict(state->rooms.data[i].table) == ng_dict(table)) {
			return &state->rooms.data[i];
		}
	}
	return 0;
}

static backend_texture_t ng_load_ktx_data(ng_pack_data data, ng_string_t label) {
	const uint8_t ktx1Identifier[12] = {
		0xAB, 0x4B, 0x54, 0x58, 0x20, 0x31,
		0x31, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};
	int size = 0;
	char *ptr = (char *)(data.data);
	char *decoded_ptr = NULL; /* only the zlib decoder allocates; pack data lives in an arena */
	if (!ptr) {
		fprintf(stderr, "Missing KTX image data: %.*s\n", (int)label.size, label.data);
		exit(1);
	}
	if (data.size < sizeof(ktx1Identifier) || memcmp(ktx1Identifier, ptr, sizeof(ktx1Identifier))) {
		if (data.size < 2) {
			fprintf(stderr, "Invalid KTX image data: %.*s\n", (int)label.size, label.data);
			exit(1);
		}
		ptr = stbi_zlib_decode_noheader_malloc(ptr + 2, (int)(data.size - 2), &size);
		decoded_ptr = ptr;
		if (!ptr) {
			fprintf(stderr, "Failed to decompress KTX image: %.*s\n", (int)label.size, label.data);
			exit(1);
		}
	} else {
		size = (int)data.size;
	}
	if (size < (int)sizeof(KTXTextureHeader)) {
		free(decoded_ptr);
		fprintf(stderr, "Truncated KTX image: %.*s\n", (int)label.size, label.data);
		exit(1);
	}
	uint8_t *end = (uint8_t *)ptr + size;
	KTXTextureHeader *header = (KTXTextureHeader *)ptr;
	ptr = (char *)ptr + sizeof(KTXTextureHeader);
	bool isKTX1 = memcmp(ktx1Identifier, header->identifier, sizeof(ktx1Identifier)) == 0;
	if (isKTX1) {
		NG_ASSERT(header->glInternalFormat == 0x8E8C);
		size_t kvBytesRead = 0;
		while (kvBytesRead < header->bytesOfKeyValueData) {
			if ((uint8_t *)ptr + 4 > end) {
				break;
			}
			uint32_t kvCount = *(uint32_t *)ptr;
			ptr += 4;
			if ((uint8_t *)ptr + kvCount > end) {
				break;
			}
			ptr += kvCount;
			kvBytesRead += 4 + kvCount;
			// Align to 4 bytes boundary.
			uint32_t pad = (uint32_t)((4 - (kvCount & 3)) & 3);
			if ((uint8_t *)ptr + pad > end) {
				break;
			}
			ptr += pad;
			kvBytesRead += pad;
		}

		backend_mip_t mips[BACKEND_MAX_MIP_LEVELS] = {0};
		if (!header->numberOfMipmapLevels || header->numberOfMipmapLevels > BACKEND_MAX_MIP_LEVELS) {
			fprintf(stderr, "Invalid mip count for KTX image: %.*s\n", (int)label.size, label.data);
			exit(1);
		}
		for (uint32_t mip_index = 0; mip_index < header->numberOfMipmapLevels; mip_index++) {
			// The first four bytes of each mipmap level holds the size of the level
			// image data.
			if ((uint8_t *)ptr + 4 > end) {
				free(decoded_ptr);
				fprintf(stderr, "Truncated KTX mip data: %.*s\n", (int)label.size, label.data);
				exit(1);
			}
			uint32_t levelSizeInBytes = *(uint32_t *)ptr;
			ptr += 4;
			// But this size must also align to a four byte boundary.
			uint32_t alignedSizeInBytes = (levelSizeInBytes + 3u) & ~3u;
			if ((uint8_t *)ptr + alignedSizeInBytes > end) {
				free(decoded_ptr);
				fprintf(stderr, "Truncated KTX mip data: %.*s\n", (int)label.size, label.data);
				exit(1);
			}

			mips[mip_index] = (backend_mip_t){.data = ptr, .size = (size_t)(levelSizeInBytes)};
			ptr += alignedSizeInBytes;
		}

		char c_label[256];
		snprintf(c_label, sizeof(c_label), "%.*s", (int)label.size, label.data);
		backend_texture_t texture = backend_texture_create((int)header->pixelWidth, (int)header->pixelHeight,
														   (int)header->numberOfMipmapLevels,
														   BACKEND_PIXELFORMAT_BC7, mips, c_label);
		if (decoded_ptr)
			free(decoded_ptr);
		return texture;
	}
	free(decoded_ptr);
	fprintf(stderr, "Invalid KTX image: %.*s\n", (int)label.size, label.data);
	exit(1);
}

static backend_texture_t ng_load_png_data(ng_pack_data data, ng_string_t label) {
	int x, y, comp;
	uint8_t *pixels = stbi_load_from_memory(data.data, data.size, &x, &y, &comp, 4);
	if (!pixels) {
		fprintf(stderr, "Failed to decode PNG image: %.*s: %s\n", (int)label.size, label.data, stbi_failure_reason());
		exit(1);
	}
	backend_mip_t mip = {.data = pixels, .size = 4 * x * y};
	char c_label[256];
	snprintf(c_label, sizeof(c_label), "%.*s", (int)label.size, label.data);
	backend_texture_t texture = backend_texture_create(x, y, 1, BACKEND_PIXELFORMAT_RGBA8, &mip, c_label);
	free(pixels);
	return texture;
}

// The map keeps its key by reference: cached images own a copy, freed when the entry is evicted.
static void ng_image_cache_put(ng_string_t name, ng_image_entry_value value) {
	ng_image_entry *existing = ng_shgetp_null(state->cache.images, name);
	if (existing) {
		backend_texture_destroy(existing->value.texture);
		existing->value = value;
		return;
	}
	uint8_t *copy = (uint8_t *)malloc(name.size + 1);
	memcpy(copy, name.data, name.size);
	copy[name.size] = 0;
	name.data = copy;
	ng_shput(state->cache.images, name, value);
}

static backend_texture_t ng_load_png(ng_string_t name) {
	ng_image_entry *entry = ng_shgetp_null(state->cache.images, name);
	backend_texture_t texture;
	if (!entry) {
		uint64_t temp_arena_pos = arena_pos(state->temp_arena);
		ng_pack_data data = ng_packs_read(state->temp_arena, name);
		texture = ng_load_png_data(data, name);
		arena_restore(state->temp_arena, temp_arena_pos);
		ng_image_entry_value value = (ng_image_entry_value){texture, state->game.game_time};
		ng_image_cache_put(name, value);
	} else {
		texture = entry->value.texture;
		entry->value.access_time = state->game.game_time;
	}
	return texture;
}

static backend_texture_t ng_load_ktx(ng_string_t name) {
	ng_image_entry *entry = ng_shgetp_null(state->cache.images, name);
	backend_texture_t texture;
	if (!entry) {
		uint64_t temp_arena_pos = arena_pos(state->temp_arena);
		ng_pack_data data = ng_packs_read(state->temp_arena, name);

		texture = ng_load_ktx_data(data, name);
		arena_restore(state->temp_arena, temp_arena_pos);
		ng_image_entry_value value = (ng_image_entry_value){texture, state->game.game_time};
		ng_image_cache_put(name, value);
	} else {
		texture = entry->value.texture;
		entry->value.access_time = state->game.game_time;
	}
	return texture;
}

static backend_texture_t ng_load_image(ng_image *sprite) {
	return sprite->type == NG_IMAGE_TYPE_KTX ? ng_load_ktx(sprite->image_name) : ng_load_png(sprite->image_name);
}

static ng_point_t _ng_read_parallax(ng_dictionary_t *j_layer) {
	ng_value_t j_parallax = ng_dict_get(j_layer, NG_STRING("parallax"));
	if (j_parallax.type == NGPoint) {
		return ng_pt(j_parallax);
	}

	float value = to_float(j_parallax);
	return (ng_point_t){value, value};
}

static ng_image *room_image(arena_t *arena, ng_string_t name) {
	ng_string_t ss_image_name;
	backend_texture_t texture;
	uint8_t has_entry = 0;

	if(str_ends_with(name, NG_STRING(".png"))) {
		ss_image_name = name;
		if(ng_packs_has_entry(name)) {
			has_entry = 1;
			texture = ng_load_png(name);
		} else {
			name = str_slice(name, 0, -4);
		}
	}

	if(!has_entry) {
		ss_image_name = str_format(arena, "%.*s.ktxbz", (int)name.size, name.data);
		ss_image_name = str_copy(state->arena, best_scaled_filename(ss_image_name, NULL));
		texture = ng_load_ktx(ss_image_name);	
	}

	int width = backend_texture_width(texture);
	int height = backend_texture_height(texture);

	ng_rect_t frame = (ng_rect_t){.x1 = 0, .y1 = 0, .x2 = width, .y2 = height};
	ng_rect_t src = (ng_rect_t){
		.x1 = 0, .y1 = 0,
		.x2 = width / NG_HD_POINT_SCALE,
		.y2 = height / NG_HD_POINT_SCALE};
	ng_spritesheet_image *img = ARENA_ALLOC(arena, ng_spritesheet_image);
	*img = (ng_spritesheet_image){
		.name = name,
		.frame = frame,
		.spriteSourceSize = src,
		.sourceSize = (ng_point_t){rect_width(src), rect_height(src)}};

	ng_image *image = (ng_image *)gc_alloc(GC_SCAN, sizeof(ng_image));
	image->ss_img = img;
	image->image_name = ss_image_name;
	image->type = NG_IMAGE_TYPE_KTX;
	return image;
}

static ng_string_t best_scaled_filename(ng_string_t filename, float *return_scale) {
	static const char* kGGPackfileScaleSuffixesAnyNames[] = {"4k", "hd", "sd"};
	static const float kGGPackfileScaleSuffixesAnyScales[] = { 3.f, 1.5f, 1.f };
	static const char* kGGPackfileScaleSuffixes720pNames[] = {0, "sd", "hd"};
	static const float kGGPackfileScaleSuffixes720pScales[] = { 1.f, 1.f, 1.5f };
	static const char* kGGPackfileScaleSuffixes1080pNames[] = {"hd", "sd", 0};
	static const float kGGPackfileScaleSuffixes1080pScales[] = { 1.5f, 1.f, 1.f };

	const char** names;
	const float* scales;
	switch(state->packfile_scale) {
		case kNGPackfileScale720p: 
			names = kGGPackfileScaleSuffixes720pNames;
			scales = kGGPackfileScaleSuffixes720pScales;
			break;
		case kNGPackfileScale1080p:
			names = kGGPackfileScaleSuffixes1080pNames;
			scales = kGGPackfileScaleSuffixes1080pScales;
			break;
		default:
			names = kGGPackfileScaleSuffixesAnyNames;
			scales = kGGPackfileScaleSuffixesAnyScales;
			break;
	}

	ng_string_t ext = get_filename_ext(filename);
	for (int i = 0; i < NG_ARRAY_SIZE(kGGPackfileScaleSuffixesAnyNames); i++) {
		if (str_find_str(filename, NG_STRING(kGGPackfileScaleSuffixesAnyNames[i])).found && ng_packs_has_entry(filename)) {
			if (return_scale) {
				*return_scale = kGGPackfileScaleSuffixesAnyScales[i];
			}
			return filename;
		}

		if(names[i]) {
			ng_string_t scaled_filename = str_format(state->temp_arena, "%.*s-%s%.*s", (int)filename.size-ext.size, filename.data, names[i], (int)ext.size, ext.data);
			if (str_find_str(scaled_filename, NG_STRING(names[i])).found && ng_packs_has_entry(scaled_filename)) {
				if (return_scale) {
					*return_scale = scales[i];
				}
				return scaled_filename;
			}
		}
	}

	if (return_scale) {
		*return_scale = 1.f;
	}
	
	return filename;
}

static ng_image *room_get_image(arena_t *arena, ng_string_t sheet, ng_string_t name) {
	if (name.size == 0)
		return 0;

	uint64_t temp_arena_pos = arena_pos(state->temp_arena);
	for (int n = 0; n < 9; n++) {
		ng_string_t spritesheet_name = str_format(state->temp_arena, "%.*s%d.json", (int)sheet.size, sheet.data, n);
		float scale = 1.f;
		spritesheet_name = best_scaled_filename(spritesheet_name, &scale); 
		// check in cache first
		ng_spritesheet *spritesheet = ng_ptr(ng_dict_get(&state->cache.spritesheets, spritesheet_name));
		if (!spritesheet) {
			// not in cache, load it
			ng_value_t j_spritesheet = ng_packs_read_dict(spritesheet_name);
			if (j_spritesheet.type == NGNull)
				continue;
			ng_dictionary_t *j_spritesheet_obj = ng_dict(j_spritesheet);
			spritesheet = ng_read_spritesheet(j_spritesheet_obj, scale);
			ng_dict_set(state->arena, &state->cache.spritesheets, str_copy(state->arena, spritesheet_name), ng_pointer(spritesheet));
		}

		ng_string_t ss_image_name = str_format(state->temp_arena, "%.*s%d", (int)sheet.size, sheet.data, n);
		ng_image_entry *entry = ng_shgetp_null(state->cache.images, ss_image_name);
		ng_string_t real_image_name = {0};
		if (!entry) {
			ng_string_t image_ktx = best_scaled_filename(str_format(state->temp_arena, "%.*s.ktxbz", (int)ss_image_name.size, ss_image_name.data), 0);
			if (ng_packs_has_entry(image_ktx)) {
				real_image_name = str_equals(spritesheet->image_name, image_ktx) ? spritesheet->image_name : str_copy(state->arena, image_ktx);
				spritesheet->image_name = real_image_name;
			} else {
				ng_string_t image_png = best_scaled_filename(str_format(state->temp_arena, "%.*s.png", (int)ss_image_name.size, ss_image_name.data), 0);
				if (ng_packs_has_entry(image_png)) {
					real_image_name = str_equals(spritesheet->image_name, image_png) ? spritesheet->image_name : str_copy(state->arena, image_png);
					spritesheet->image_name = real_image_name;
				}
			}
		}

		if(str_cends_with(name, "_en")) {
			name = str_format(state->temp_arena, "%.*s%.*s", name.size-2, name.data, state->game.language.size, state->game.language.data);
		}

		for (uint16_t i = 0; i < spritesheet->images.count; i++) {
			if (str_equals(spritesheet->images.data[i].name, name)) {
				ng_spritesheet_image *img = &spritesheet->images.data[i];
				ng_image *image = (ng_image *)gc_alloc(GC_SCAN, sizeof(ng_image));
				image->ss_img = img;
				image->image_name = real_image_name;
				image->type = str_cends_with(real_image_name, ".ktxbz") ? NG_IMAGE_TYPE_KTX : NG_IMAGE_TYPE_PNG;
				arena_restore(state->temp_arena, temp_arena_pos);
				return image;
			}
		}
	}

	arena_restore(state->temp_arena, temp_arena_pos);
	return 0;
}

static ng_image *room_image_from_id(arena_t *arena, ng_string_t id) {
	str_find_result_t res = str_find(id, ':');
	if (res.found) {
		ng_string_t sheet = {id.data, res.index};
		ng_string_t name = {id.data + res.index + 1, id.size - res.index - 1};
		return room_get_image(arena, sheet, name);
	}
	return room_image(arena, id);
}

static void _ng_image_add(ng_image **image1, ng_image *image2) {
	if (!(*image1)) {
		*image1 = image2;
		return;
	}
	ng_image *current = *image1;
	while (current->next) {
		current = current->next;
	}
	current->next = image2;
}

static void room_create_images(arena_t *arena, ng_room *room, uint8_t just_background) {
	if (!room->sheet.size)
		return;

	if (!just_background) {
		ng_array_t *j_layers = ng_dict_arr(ng_dict(room->j_room), NG_STRING("layers"));

		for (size_t i = 0; i < MAX_LAYERS; i++) {
			room->layer_parallax[i] = (ng_point_t){1.0f, 1.0f};
		}

		// create images for layers
		for (uint32_t i = 0; i < ng_arr_count(j_layers); i++) {
			ng_value_t j_layer = ng_arr_v(j_layers, i);
			ng_string_t layer_fit = ng_dict_str(ng_dict(j_layer), NG_STRING("fit"));
			int zsort = ng_dict_int(ng_dict(j_layer), NG_STRING("zsort"));
			int idx = zsort + 5;
			NG_ASSERT(idx >= 0 && idx < MAX_LAYERS);
			room->layer_fit[idx] = str_parse_fit(layer_fit);
			ng_value_t j_offset = ng_dict_get(ng_dict(j_layer), NG_STRING("offset"));
			if (j_offset.type != NGNull) {
				room->layer_offset[idx] = ng_pt(j_offset);
			}
			room->layer_hidden[idx] = ng_dict_int(ng_dict(j_layer), NG_STRING("hidden"));
			if (ng_dict_get(ng_dict(j_layer), NG_STRING("parallax")).type != NGNull) {
				room->layer_parallax[idx] = _ng_read_parallax(ng_dict(j_layer));
			} else {
				room->layer_parallax[idx] = (ng_point_t){1.0f, 1.0f};
			}
			ng_value_t layer_name = ng_dict_get(ng_dict(j_layer), NG_STRING("name"));
			if (layer_name.type == NGString) {
				ng_image *layer_image = room_get_image(arena, room->sheet, ng_str(layer_name));
				if (!layer_image) {
					continue;
				}
				layer_image->offset = room->layer_offset[idx];
				_ng_image_add(&room->layer_images[idx], layer_image);
			} else if (layer_name.type == NGArray) {
				ng_array_t *a = ng_arr(layer_name);
				uint32_t n = ng_arr_count(a);
				ng_image *i1 = 0;
				ng_image *i2 = 0;
				if (n > 0 && ng_arr_v(a, 0).type == NGString)
					i1 = room_get_image(arena, room->sheet, ng_str(ng_arr_v(a, 0)));
				if (i1 && n > 1 && ng_arr_v(a, 1).type == NGString)
					i2 = room_get_image(arena, room->sheet, ng_str(ng_arr_v(a, 1)));
				if (!i1)
					continue;
				ng_point_t off = room->layer_offset[idx];
				i1->offset = off;
				_ng_image_add(&room->layer_images[idx], i1);
				if (i2) {
					float w1 = i1->ss_img->sourceSize.x, w2 = i2->ss_img->sourceSize.x;
					i1->offset = (ng_point_t){ceilf(-w2 * 0.5f) + 0.0625f + off.x, off.y};
					i2->offset = (ng_point_t){floorf(w1 * 0.5f) - 0.0625f, 0.0f};
					_ng_image_add(&room->layer_images[idx], i2);
				}
			}
		}
	}

	room->layer_images[5] = room_get_image(arena, room->sheet, room->background1);
	if (room->background2.size) {
		_ng_image_add(&room->layer_images[5], room_get_image(arena, room->sheet, room->background2));
	}

	ng_image *img = room->layer_images[5];
	if (!img) {
		fprintf(stderr, "Room '%.*s': missing background image '%.*s'\n", (int)room->key.size, room->key.data, (int)room->background1.size, room->background1.data);
		return;
	}
	room->room_source_size = img->ss_img->sourceSize;

	if (img->next) {
		ng_point_t bg2_size = img->next->ss_img->sourceSize;
		ng_point_t bg1_offset;
		ng_point_t bg2_offset;
		if (rect_width(room->room_bounds) < rect_height(room->room_bounds)) {
			bg1_offset.x = 0.0f;
			bg1_offset.y = floorf(-bg2_size.y * 0.5f) + 0.0625f;
			bg2_offset.x = 0.0f;
			bg2_offset.y = ceilf(bg2_size.y * 0.5f) - 0.0625f;

			room->room_source_size.y += bg2_size.y;
		} else {
			float half_w = bg2_size.x * 0.5f;
			bg1_offset.x = ceilf(-half_w) + 0.0625f;
			bg1_offset.y = 0.0f;
			bg2_offset.x = floorf(room->room_source_size.x * 0.5f) - 0.0625f;
			bg2_offset.y = 0.0f;

			room->room_source_size.x += bg2_size.x;
		}

		img->offset = bg1_offset;
		img->next->offset = bg2_offset;
	}
}

static int _sort_objects(const void *a, const void *b) {
	sort_entity_t *e1 = (sort_entity_t *)a;
	sort_entity_t *e2 = (sort_entity_t *)b;

	if (e1->e->layer == e2->e->layer) {
		if (e1->e->zsort == e2->e->zsort) {
			if (e1->zsort_id == e2->zsort_id) {
				return e1->index - e2->index;
			}
			return e1->zsort_id - e2->zsort_id;
		}
		return (e2->e->zsort - e1->e->zsort);
	}
	return (e2->e->layer - e1->e->layer);
}

static ng_point_t ng_use_pos(entity_t *e) {
	if (e->type != ENTITY_TYPE_ACTOR) {
		float x = e->pos.x + e->use_pos.x + e->offset.x;
		float y = e->pos.y + e->use_pos.y + e->offset.y;
		return (ng_point_t){x, y};
	}
	NG_ASSERT(0 && "use_pos not supported for type ENTITY_TYPE_ACTOR");
	return (ng_point_t){0, 0};
}

static int etype_from_dict(ng_dictionary_t *d) {
	int t = ENTITY_TYPE_OBJECT;
	if (ng_dict_int_or(d, NG_STRING("prop"), 0))    t = ENTITY_TYPE_PROP;
	if (ng_dict_int_or(d, NG_STRING("spot"), 0))    t = ENTITY_TYPE_SPOT;
	if (ng_dict_int_or(d, NG_STRING("trigger"), 0)) t = ENTITY_TYPE_TRIGGER;
	if (ng_dict_int_or(d, NG_STRING("emitter"), 0)) t = ENTITY_TYPE_EMITTER;
	return t;
}

static void room_create_objects(arena_t *arena, ng_room *room) {
	ng_dictionary_t *j_room_obj = ng_dict(room->j_room);
	if (!j_room_obj)
		return;

	ng_dictionary_t *room_tbl = ng_dict(room->table);
	ng_array_t *j_objects = ng_dict_arr(j_room_obj, NG_STRING("objects"));
	uint32_t objs_count = ng_arr_count(j_objects);
	for (uint32_t i = 0; i < objs_count; i++) {
		ng_dictionary_t *j_object = ng_arr_dict(j_objects, i);
		if (ng_dict_int_or(j_object, NG_STRING("disable"), 0))
			continue;

		int layer = ng_dict_int(j_object, NG_STRING("layer"));
		NG_ASSERT(layer >= -5 && layer < (MAX_LAYERS - 5));
		ng_string_t key = ng_dict_str(j_object, NG_STRING("name"));
		ng_value_t j_entt = ng_arr_v(j_objects, i);
		int etype = etype_from_dict(ng_dict(j_entt));
		ng_value_t obj_table = ng_dict_get(room_tbl, key);
		if ((obj_table.type != NGDictionary && etype == ENTITY_TYPE_TRIGGER) || etype == ENTITY_TYPE_SPOT) {
			obj_table = ng_dictionary(arena);
			ng_dict_set(arena, ng_dict(room->table), key, obj_table);
		}

		entity_t *obj = obj_new_with_dict(key, j_object, room->sheet);
		obj->j_dict = j_entt;
		obj->type = etype;
		obj->table = obj_table;

		obj_set_room(obj, room);

		if(obj_table.type) {
			ng_dict_set(arena, ng_dict(obj_table), NG_STRING("_id"), ng_integer(obj->id));
			ng_dict_set(arena, ng_dict(obj_table), NG_STRING("_key"), ng_string(arena, key.data, key.size));

			if (obj->type != ENTITY_TYPE_SPOT) {
				ng_dict_set(arena, ng_dict(obj_table), NG_STRING("_type"), ng_integer((int)obj->type));
				ng_dict_set(arena, ng_dict(obj_table), NG_STRING("_room_id"), ng_integer(room->id));
			}

			if (obj->type != ENTITY_TYPE_SPOT && obj->init_state.size && !ng_dict_has_key(ng_dict(obj_table), NG_STRING("init_state"))) {
				ng_dict_set(arena, ng_dict(obj_table), NG_STRING("init_state"), ng_string(arena, obj->init_state.data, obj->init_state.size));
			}
		}

		obj->scale = (ng_point_t){1.0f, 1.0f};
		obj->pos = ng_dict_point_or(ng_dict(j_entt), NG_STRING("pos"), (ng_point_t){0.0f, 0.0f});
		obj->zsort = ng_dict_int_or(ng_dict(j_entt), NG_STRING("zsort"), obj->pos.y);
		obj->room_scale = ng_dict_point_or(ng_dict(j_entt), NG_STRING("scale"), (ng_point_t){1.0f, 1.0f});
		obj->windfactor = ng_dict_point_or(ng_dict(j_entt), NG_STRING("windfactor"), (ng_point_t){0.0f, 0.0f});
		obj->rotate_motor.float_value = ng_dict_float_or(ng_dict(j_entt), NG_STRING("rotation"), 0.0f);
		obj->timescale = ng_dict_float_or(ng_dict(j_entt), NG_STRING("timescale"), 1.0f);
		obj->use_pos = ng_dict_point_or(ng_dict(j_entt), NG_STRING("usepos"), (ng_point_t){0.0f, 0.0f});
		obj->use_dir = ng_dict_dir_or(ng_dict(j_entt), NG_STRING("usedir"), 0);
		obj->use_pos2 = ng_dict_point_or(ng_dict(j_entt), NG_STRING("usepos2"), (ng_point_t){0.0f, 0.0f});
		obj->use_dir2 = ng_dict_dir_or(ng_dict(j_entt), NG_STRING("usedir2"), 0);
		obj->hotspot = ng_dict_quad_or(ng_dict(j_entt), NG_STRING("hotspot"), (ng_quad_t){{0, 0}, {0, 0}, {0, 0}, {0, 0}});
		obj->layer = ng_dict_int_or(ng_dict(j_entt), NG_STRING("layer"), 0);
		NG_ASSERT(obj->layer >= -5 && obj->layer < (MAX_LAYERS - 5));
		obj->alpha_motor.float_value = ng_dict_float_or(ng_dict(j_entt), NG_STRING("alpha"), 1.0f);
		obj->hidden = 0;
		obj->use_lighting = ng_dict_int_or(ng_dict(j_entt), NG_STRING("lighting"), 0);
		obj->render_group = (uint8_t)ng_dict_int_or(ng_dict(j_entt), NG_STRING("renderGroup"), 0);

		if (obj->type == ENTITY_TYPE_SPOT) {
			ng_point_t use_pos = ng_use_pos(obj);
			ng_dict_set(arena, ng_dict(obj_table), NG_STRING("point"), ng_point(use_pos.x, use_pos.y));
			ng_dict_set(arena, ng_dict(obj_table), NG_STRING("x"), ng_float(use_pos.x));
			ng_dict_set(arena, ng_dict(obj_table), NG_STRING("y"), ng_float(use_pos.y));
			ng_dict_set(arena, ng_dict(obj_table), NG_STRING("dir"), ng_float(obj->use_dir));
		} else if (obj->type == ENTITY_TYPE_EMITTER) {
			obj->emitter_data.type = ng_dict_int_or(ng_dict(j_entt), NG_STRING("emitterType"), 0);
			obj->emitter_data.autostart = ng_dict_int_or(ng_dict(j_entt), NG_STRING("emitterAutostart"), 1);
			obj->emitter_data.count_factor = ng_dict_float_or(ng_dict(j_entt), NG_STRING("emitterCountFactor"), 1.0f);
			obj->emitter_data.lifetime_factor = ng_dict_float_or(ng_dict(j_entt), NG_STRING("emitterLifetimeFactor"), 1.0f);
			obj->emitter_data.name = ng_dict_str(ng_dict(j_entt), NG_STRING("emitterName"));
			obj->emitter_data.prime = ng_dict_float_or(ng_dict(j_entt), NG_STRING("emitterPrime"), 0.f);
		} else if(obj_table.type == NGNull) {
			obj->type = ENTITY_TYPE_PROP;
			obj->untouchable = 1;
		}
		
		if (obj->type != ENTITY_TYPE_EMITTER) {
			// normalize hotspot
			qd_normalize(&obj->hotspot);
		}

		if (ng_dict_has_key(ng_dict(obj_table), NG_STRING("targetPos"))) {
			obj->target_pos = ng_dict_point_or(ng_dict(obj_table), NG_STRING("targetPos"), (ng_point_t){0, 0});
		} else {
			obj->target_pos = (ng_point_t){
				(obj->hotspot.p1.x + obj->hotspot.p2.x + obj->hotspot.p3.x + obj->hotspot.p4.x) * 0.25f,
				(obj->hotspot.p1.y + obj->hotspot.p2.y + obj->hotspot.p3.y + obj->hotspot.p4.y) * 0.25f};
		}

		room_push_entity(room, obj);
		obj->layer = layer;
	}

	ng_dict_iter_t it = ng_dict_iter(room_tbl);
	ng_string_t k = {0};
	while (ng_dict_next(&it, &k)) {
		ng_value_t v = ng_dict_get(room_tbl, k);
		if (v.type != NGDictionary)
			continue;
		ng_dictionary_t *t = ng_dict(v);
		if (ng_dict_int_or(t, NG_STRING("_type"), 0) != 6) {
			if (ng_dict_int_or(t, NG_STRING("_id"), 0) == -12345) {
				fprintf(stderr, "Warning: Object %.*s as no .wimpy object.\n", (int)k.size, k.data);
			}
			continue;
		}
		entity_t *e = obj_new_with_dict(k, NULL, (ng_string_t){0});
		e->table = v;
		obj_set_room(e, room);
		ng_dict_set(arena, t, NG_STRING("_id"), ng_integer(e->id));
		ng_dict_set(arena, t, NG_STRING("_room_id"), ng_integer(room->id));
		ng_dict_set(arena, t, NG_STRING("_key"), ng_string(arena, k.data, k.size));
		ng_dict_set(arena, t, NG_STRING("_type"), ng_integer(6));
	}
}

// Utility function: Swaps two GGPoint structures
static void pt_swap(ng_point_t *a, ng_point_t *b) {
	ng_point_t temp = *a;
	*a = *b;
	*b = temp;
}

// Utility function: Calculates polar angle in degrees [0.0, 360.0) from origin to target
static float pt_calculate_angle_degrees(const ng_point_t *origin, const ng_point_t *target) {
	// 57.2957764f is the conversion factor from radians to degrees (180.0 / PI)
	float angle = atan2f(target->x - origin->x, target->y - origin->y) * 57.2957764f;
	if (angle < 0.0f) {
		angle += 360.0f;
	}
	return angle;
}

// Comparison: returns true if 'a' is to the left of 'b' (or lower on Y in case of a tie on X)
static bool pt_is_less(const ng_point_t *a, const ng_point_t *b) {
	if (a->x != b->x) {
		return a->x < b->x;
	}
	return a->y < b->y;
}

static void qd_normalize(ng_quad_t *quad) {
	if (!quad)
		return;

	// 1. Early exit: check if the quad is entirely zero-initialized
	if (quad->p1.x == 0.0f && quad->p1.y == 0.0f &&
		quad->p2.x == 0.0f && quad->p2.y == 0.0f &&
		quad->p3.x == 0.0f && quad->p3.y == 0.0f &&
		quad->p4.x == 0.0f && quad->p4.y == 0.0f) {
		return;
	}

	// 2. Select anchor point (p1)
	// Ensures p1 is the leftmost point (and bottommost in case of a tie on X)
	if (pt_is_less(&quad->p2, &quad->p1)) {
		pt_swap(&quad->p1, &quad->p2);
	}
	if (pt_is_less(&quad->p3, &quad->p1)) {
		pt_swap(&quad->p1, &quad->p3);
	}
	if (pt_is_less(&quad->p4, &quad->p1)) {
		pt_swap(&quad->p1, &quad->p4);
	}

	// 3. Sort p2, p3, and p4 by their polar angle relative to anchor p1
	float angle2 = pt_calculate_angle_degrees(&quad->p1, &quad->p2);
	float angle3 = pt_calculate_angle_degrees(&quad->p1, &quad->p3);
	float angle4 = pt_calculate_angle_degrees(&quad->p1, &quad->p4);

	// Guarantees p2 receives the vertex with the smallest angle relative to p1
	if (angle3 < angle2 && angle3 < angle4) {
		pt_swap(&quad->p2, &quad->p3);
	} else if (angle4 < angle2 && angle4 < angle3) {
		pt_swap(&quad->p2, &quad->p4);
	}

	// 4. Sort remaining points (p3 and p4) relative to p2
	float angle23 = pt_calculate_angle_degrees(&quad->p2, &quad->p3);
	float angle24 = pt_calculate_angle_degrees(&quad->p2, &quad->p4);

	if (angle24 <= angle23) {
		pt_swap(&quad->p3, &quad->p4);
	}
}

static ng_room *room_add_with_name(arena_t *arena, ng_string_t room_key) {

	ng_room *room = room_by_key(room_key);
	if (room) {
		return room;
	}

	NG_ASSERT(state->rooms.count < MAX_ROOMS);
	room = &state->rooms.data[state->rooms.count++];
	room->name = room_key;

	if (str_cequals(room_key, "Void")) {
		room->id = state->next_room_id.next_id;
		room->key = room_key;
		state->next_room_id.next_id++;
		return room;
	}

	ng_string_t filename = str_format(arena, "%.*s.wimpy", (int)room_key.size, room_key.data);
	ng_value_t j_room = ng_packs_read_dict(filename);
	if (j_room.type == NGNull) {
		j_room = ng_packs_read_dict(filename);
	}

	room->j_room = j_room;

	ng_dictionary_t *j_room_obj = ng_dict(j_room);
	room->sheet = ng_dict_str(j_room_obj, NG_STRING("sheet"));

	ng_value_t j_background = ng_dict_get(j_room_obj, NG_STRING("background"));
	if (j_background.type == NGArray) {
		ng_array_t *j_background_arr = ng_arr(j_background);
		uint32_t count = ng_arr_count(j_background_arr);
		if (count == 1) {
			room->background1 = ng_arr_str(j_background_arr, 0);
		} else if (count == 2) {
			room->background1 = ng_arr_str(j_background_arr, 0);
			room->background2 = ng_arr_str(j_background_arr, 1);
		} else {
			NG_ASSERT(0 && "unsupported background count");
		}
	} else {
		room->background1 = ng_str(j_background);
	}

	room->room_scale = to_float(ng_dict_get(j_room_obj, NG_STRING("room_scale")));
	room->room_bounds = ng_dict_rect_or(j_room_obj, NG_STRING("room_bounds"), (ng_rect_t){0, 0, 0, 0});
	room->camera_bounds = room->room_bounds;
	room->camera_bounds_original = room->room_bounds;
	room->key = room->name;
	room->id = state->next_room_id.next_id;
	state->next_room_id.next_id++;

	ng_value_t j_walkboxes = ng_dict_get(j_room_obj, NG_STRING("walkboxes"));
	wb_init(&room->walkboxes, room, j_walkboxes);

	room->wind_angle = ng_dict_float_or(j_room_obj, NG_STRING("windAngle"), 0.0f);
	room->wind_speed = ng_dict_float_or(j_room_obj, NG_STRING("windSpeed"), 0.0f);
	room->ambient_light = ng_dict_color_or(j_room_obj, NG_STRING("ambient_light"), (color_t){1.0f, 1.0f, 1.0f, 1.0f});
	ng_array_t *lights = ng_dict_arr(j_room_obj, NG_STRING("lights"));
	if (lights) {
		for (uint32_t light_index = 0; light_index < ng_arr_count(lights); light_index++) {
			ng_dictionary_t *light_dict = ng_arr_dict(lights, light_index);
			if (light_index >= MAX_LIGHTS)
				break;

			ng_light_t *light = &room->lights[light_index];
			light->enabled = 1;
			light->pos = ng_dict_point_or(light_dict, NG_STRING("pos"), (ng_point_t){0, 0});
			light->color = ng_dict_color_or(light_dict, NG_STRING("color"), (color_t){1.0f, 1.0f, 1.0f, 1.0f});
			light->color1 = ng_dict_color_or(light_dict, NG_STRING("color1"), (color_t){1.0f, 1.0f, 1.0f, 1.0f});
			light->color2 = ng_dict_color_or(light_dict, NG_STRING("color2"), (color_t){1.0f, 1.0f, 1.0f, 1.0f});
			light->inner_radius = ng_dict_float_or(light_dict, NG_STRING("iradius"), 0.0f);
			light->outer_radius = ng_dict_float_or(light_dict, NG_STRING("oradius"), 0.0f);
			light->rate = ng_dict_float_or(light_dict, NG_STRING("rate"), 0.0f);
			light->rate_countdown = ng_dict_float_or(light_dict, NG_STRING("rate_countdown"), 0.0f);
			light->brightness = ng_dict_float_or(light_dict, NG_STRING("brightness"), 0.0f);
			light->clipping_rect = ng_dict_rect_or(light_dict, NG_STRING("clipping"), (ng_rect_t){0, 0, 0, 0});
		}
	}

	ng_array_t *zooms = ng_dict_arr(j_room_obj, NG_STRING("zoom"));
	if (zooms && ng_arr_count(zooms) > 0) {
		for (uint32_t zoom_index = 0; zoom_index < ng_arr_count(zooms); zoom_index++) {
			ng_dictionary_t *zoom_dict = ng_arr_dict(zooms, zoom_index);
			if (zoom_index >= MAX_ZOOM_MAGNETS)
				break;

			ng_zoom_magnet_t *zoom = &room->zoom_magnets[zoom_index];
			zoom->enabled = ng_dict_int_or(zoom_dict, NG_STRING("enabled"), 0);
			zoom->wait_for_stand = ng_dict_int_or(zoom_dict, NG_STRING("stand"), 0);
			zoom->pos = ng_dict_point_or(zoom_dict, NG_STRING("pos"), (ng_point_t){0, 0});
			zoom->offset = ng_dict_point_or(zoom_dict, NG_STRING("offset"), (ng_point_t){0, 0});

			if (ng_dict_has_key(zoom_dict, NG_STRING("radius"))) {
				zoom->outer_radius = ng_dict_float_or(zoom_dict, NG_STRING("radius"), 0.0f);
				zoom->inner_radius = 50.0f;
			} else {
				zoom->inner_radius = ng_dict_float_or(zoom_dict, NG_STRING("inner_radius"), 0.0f);
				zoom->outer_radius = ng_dict_float_or(zoom_dict, NG_STRING("outer_radius"), 0.0f);
			}

			zoom->zoom = ng_dict_float_or(zoom_dict, NG_STRING("zoom"), 0.0f);
			zoom->zone = ng_dict_rect_or(zoom_dict, NG_STRING("zone"), (ng_rect_t){0, 0, 0, 0});
		}
	}

	return room;
}

static void room_enter(arena_t *arena, ng_room *room) {
	room->hide_render = 0;

	// TODO: shaders

	room_remove_all_triggers(room);
	room_create_images(arena, room, 0);
	room_rebuild_walkbox_graph(room, 0);

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type != ENTITY_TYPE_ACTOR)
			continue;
		ng_point_t pos = (ng_point_t){0, 0};
		obj_set_room_position(e, *obj_room_position(e, &pos), 0);
		obj_create_sprite(e);
		obj_reset_animation(e);
	}

	vm_call_root_func(NG_STRING("_receiveEnterRoom"), room->table, ng_integer(1));

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type == ENTITY_TYPE_ACTOR)
			continue;
		obj_create_images(arena, e);
		e->deleted = 0;
	}

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type == ENTITY_TYPE_ACTOR)
			continue;
		if (e->type == ENTITY_TYPE_EMITTER) {
			if (e->emitter_data.autostart) {
				obj_start_emitter(e);
			}
		}
		obj_enter_room(e);
		// if (e->layer == 0) {
		//   obj_update_render_entity(e);
		// } else {
		//   obj_attach_to_layer(e, e->layer);
		// }
	}

	vm_call_root_func(NG_STRING("_receiveEnterRoom"), room->table, ng_integer(2));

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type != ENTITY_TYPE_ACTOR)
			continue;
		// if (e->layer == 0) {
		//   obj_update_render_entity(e);
		// } else {
		//   obj_attach_to_layer(e, e->layer);
		// }
	}

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type != ENTITY_TYPE_ACTOR)
			continue;
		obj_enter_room(e);
		e->last_triggers_mask = 0;
		obj_check_triggers(e, 1);
		obj_create_sprite(e);
	}

	vm_call_root_func(NG_STRING("_receiveEnterRoom"), room->table, ng_integer(3));
}

static void stop_local_threads(void) {
	for (uint32_t i = 0; i < state->vm.threads.count; i++) {
		dink_thread_t *t = &state->vm.threads.data[i];
		if (!t->global) {
			t->dying = 1;
		}
	}
}

static void room_release_images(ng_room *room) {
	for (size_t i = 0; i < MAX_LAYERS; i++) {
		ng_image *img = room->layer_images[i];
		while (img) {
			ng_image *next = img->next;
			img->next = 0;
			img = next;
		}
		room->layer_images[i] = 0;
	}
}

static void room_exit(arena_t *arena, ng_room *room) {
	stop_local_threads();

	room_release_images(room);

	ng_log("Exiting room stage 1\n");
	vm_call_root_func(NG_STRING("_receiveExitRoom"), room->table, ng_integer(1));

	// for all objects:
	// - stop emitter if any
	// - detach from layer
	// - release images
	// - exit room
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type == ENTITY_TYPE_ACTOR)
			continue;
		if (e->type == ENTITY_TYPE_EMITTER) {
			// obj_start_emitter recreates them when the room is entered again
			for (uint32_t slot = 0; slot < MAX_ATTACHED_EMITTERS; slot++)
				attached_emitter_free(&e->attached_emitters[slot]);
		}
		// TODO: room_attach_to_layer(room, e, 0xFFFFFC19); ?
		obj_release_images(e);
		obj_exit_room(e);
	}

	// for all actors:
	// - detach from layer
	// - stop walking
	// - exit room
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type != ENTITY_TYPE_ACTOR)
			continue;
		// TODO: room_attach_to_layer(room, e, 0xFFFFFC19); ?
		obj_stop_walking(e);
		obj_exit_room(e);
	}

	vm_call_root_func(NG_STRING("_receiveExitRoom"), room->table, ng_integer(2));

	// TODO: clear render queue ?

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->temporary) {
			printf("**** Deleting temporary entity with key: %.*s\n", (int)e->key.size, e->key.data);
			ng_dict_rm(ng_dict(room->table), e->key);
			e->deleted = 1;
		}
	}

	// drop the temporary entities and recycle their slots
	room_purge_deleted(room);

	// etc.
}

static void img_update(ng_game_image *img, float elapsed_s) {
	if (img->frozen)
		return;

	if (img->alpha_motor.enabled) {
		ng_motor_update(&img->alpha_motor, elapsed_s);
		img->color.a = img->alpha_motor.float_value;
	}
	if (img->pos_motor.enabled) {
		ng_motor_update(&img->pos_motor, elapsed_s);
		img->pos = img->pos_motor.point_value;
	}
	if (img->offset_motor.enabled) {
		ng_motor_update(&img->offset_motor, elapsed_s);
		img->offset = img->offset_motor.point_value;
	}

	if (img->type == IMG_ANIM_SPRITE && !img->hidden) {
		anim_sprite_update(&img->anim_sprite, elapsed_s);
	}

	if (img->noise_value == 0.0f) {
		return;
	}

	float scaled_delta = elapsed_s * img->noise_speed;
	img->noise_time += scaled_delta;

	double noise_base_offset = (double)img->noise_offset;
	double noise_val_double = (double)img->noise_value;

	double noise_x = ps_perlin_noise_ex(noise_base_offset + (double)img->noise_time, 0.0);
	img->offset.x = (float)(noise_x * noise_val_double);

	double noise_y = ps_perlin_noise_ex(noise_base_offset + (double)img->noise_time + 1000.0, 0.5);
	img->offset.y = (float)(noise_y * noise_val_double);
}

static void room_rebuild_walkbox_graph(ng_room *this, uint8_t force) {
	if (force) {
		this->walkboxes_dirty = 1;
		wb_build_graph(&this->walkboxes, 0);
		this->walkboxes_dirty = 0;
	} else if (this->walkboxes_dirty) {
		wb_build_graph(&this->walkboxes, 0);
		this->walkboxes_dirty = 0;
	}
}

static void ng_room_update(ng_room *room, float elapsed_s) {
	if (!room)
		return;

	uint8_t walkboxes_dirty = room->walkboxes_dirty;
	if (walkboxes_dirty) {
		room_rebuild_walkbox_graph(room, 0);
	}
	wb_update(&room->walkboxes, elapsed_s);

	for (int i = 0; i < MAX_LIGHTS; i++) {
        ng_light_t* light = &room->lights[i];
        if (light->rate > 0.0f) {
            float noise_input = state->game.game_time * light->rate;
            float noise_val = ps_perlin_noise_ex(noise_input, 0.5f);
            light->color = color_blend(light->color1, light->color2, noise_val);
        } else {
			light->color = light->color1;
		}
    }

	ng_room *room_snapshot = state->scene.room;

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *entity = room->entities.data[i];
		if (entity->type == ENTITY_TYPE_ACTOR)
			continue;
		obj_update(entity, elapsed_s);
		if (room_snapshot != state->scene.room) {
			return;
		}
	}

	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *entity = room->entities.data[i];
		if (entity->type != ENTITY_TYPE_ACTOR)
			continue;
		if (walkboxes_dirty) {
			obj_rebuilt_walkboxes(entity);
		}
		if (!entity->screen_space) {
			obj_update(entity, elapsed_s);
		}
		if (room_snapshot != state->scene.room) {
			return;
		}
	}

	while (room_snapshot == state->scene.room) {
		entity_t *arrived_actor = NULL;

		for (uint32_t i = 0; i < room->entities.count; i++) {
			entity_t *entity = room->entities.data[i];
			if (entity->type != ENTITY_TYPE_ACTOR)
				continue;
			if (entity->has_arrived) {
				arrived_actor = entity;
				break;
			}
		}

		if (!arrived_actor) {
			return;
		}

		arrived_actor->has_arrived = 0;
		vm_call_root_func(NG_STRING("_receiveActorArrived"), arrived_actor->table);
	}
}

static inline float clamp_c(float c) {
    if (!(c >= 1.0f/255.0f)) return 0.0f;      /* 0.00392156886f */
    if (!(c <= 254.0f/255.0f)) return 1.0f;    /* 0.996078432f  */
    return c;
}

static color_t room_actor_lighting(ng_room* this, entity_t* actor) {
    color_t out = this->ambient_light;

    for (int i = 0; i < MAX_LIGHTS; i++) {
        ng_light_t *l = &this->lights[i];
        if (!l->enabled)
            continue;

        float x1 = l->clipping_rect.x1, y1 = l->clipping_rect.y1;
        float x2 = l->clipping_rect.x2, y2 = l->clipping_rect.y2;
        if (x1 == 0 && y1 == 0 && x2 == 0 && y2 == 0) {
            float r = l->outer_radius;
            x1 = y1 = -r;
            x2 = y2 =  r;
        }

        ng_point_t p;
		obj_room_position(actor, &p);
        float lx = l->pos.x, ly = l->pos.y;

        if (p.x < lx + x1 || p.x > lx + x2 ||
            p.y < ly + y1 || p.y > ly + y2)
            continue;

        float dx = p.x - lx, dy = p.y - ly;
        float dist = sqrtf(dx*dx + dy*dy);
        if (dist > l->outer_radius)
            continue;

        float t = 0.0f;
        float radius_range = l->outer_radius - l->inner_radius;
        if (dist > l->inner_radius && radius_range > 0.0f)
            t = (dist - l->inner_radius) / radius_range;
        float w = 1.0f - t;

        color_t c;
        c.r = clamp_c(w * l->color.r + t * out.r);
        c.g = clamp_c(w * l->color.g + t * out.g);
        c.b = clamp_c(w * l->color.b + t * out.b);
        c.a = clamp_c(out.a);
        out = c;
    }
    return out;
}


/* Defined in particle_sys.h, included later; the render-group state tells which pass we are in. */
static uint8_t ps_rendering_light_pass(void);

static uint8_t room_entity_render_enabled(entity_t *entity) {
	(void)entity;
	/* Traverse all entities in both passes; body/attachment filtering decides what draws. */
	return 1;
}

static uint8_t room_entity_body_render_enabled(entity_t *entity) {
	uint32_t group = entity ? entity->render_group : 0;
	uint32_t id = group & kGGRenderGroupID;
	if (ps_rendering_light_pass()) {
		/* Only the Light render group is active in the original light pass. Actor skeletons are
		 * traversed so their light slots (named "#light") can be drawn into the light buffer. */
		if (id == kGGRenderGroupLight)
			return 1;
		if (entity && entity->type == ENTITY_TYPE_ACTOR && entity->spine)
			return 1;
		return 0;
	}
	/* During the lighting postprocess, explicit Light-group bodies render only into the light buffer. */
	if (state && state->scene.lighting.enabled && !state->scene.distortion.enabled && !state->scene.spyglass.enabled &&
		id == kGGRenderGroupLight)
		return 0;
	return 1;
}
static void room_render_layer(ng_room *room, sort_entity_t *entities, int32_t layer, ng_point_t camera_pos) {
	backend_push_matrix();

	ng_point_t half_source_size = (ng_point_t){
		room->room_source_size.x * 0.5f,
		room->room_source_size.y * 0.5f};

	float parallax_x = room->layer_parallax[layer].x;
	float parallax_y = room->layer_parallax[layer].y;

	ng_image *layer_image = room->layer_images[layer];

	if (layer_image && room->layer_fit[layer] != 0) {
		ng_point_t screen_size;
		scene_screen_size(&screen_size, LAYOUT_POINTS);

		float avail_x = room->room_source_size.x - screen_size.x;
		float avail_y = room->room_source_size.y - screen_size.y;

		ng_rect_t rect = layer_image->ss_img->frame;
		float img_width = fabsf((float)(rect.x2 - rect.x1)) - screen_size.x;
		float img_height = fabsf((float)(rect.y2 - rect.y1)) - screen_size.y;

		if ((room->layer_fit[layer] & FIT_X) && avail_x > 0.0f) {
			float max_parallax_x = (img_width - 1.0f) / avail_x;
			if (parallax_x < 0.0f)
				parallax_x = 0.0f;
			else if (parallax_x > max_parallax_x)
				parallax_x = max_parallax_x;
		}
		if ((room->layer_fit[layer] & FIT_Y) && avail_y > 0.0f) {
			float max_parallax_y = (img_height - 1.0f) / avail_y;
			if (parallax_y < 0.0f)
				parallax_y = 0.0f;
			else if (parallax_y > max_parallax_y)
				parallax_y = max_parallax_y;
		}
	}

	ng_point_t parallax_offset;
	parallax_offset.x = -(camera_pos.x - half_source_size.x) * parallax_x;
	parallax_offset.y = -(camera_pos.y - half_source_size.y) * parallax_y;

	backend_translate(parallax_offset.x, parallax_offset.y, 0);

	// draw layer background
	backend_layer(layer);
	if (!ps_rendering_light_pass() && !room->layer_hidden[layer]) {
		for (ng_image *img = layer_image; img; img = img->next) {
			gfx_draw_sprite(img, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
		}
	}

	backend_translate(-half_source_size.x, -half_source_size.y, 0);

	// draw objects of the layer
	if (layer != 5) {
		for (uint32_t obj_index = 0; obj_index < room->entities.count; obj_index++) {
			entity_t *entity = entities[obj_index].e;
			if (entity->screen_space || (entity->layer + 5) != layer)
				continue;
			if (!room_entity_render_enabled(entity))
				continue;

			color_t color = entity->color;
			if (!ps_rendering_light_pass() && entity->use_lighting) {
				color = room_actor_lighting(room, entity);
			}

			obj_render_attachments(entity, 0x8000, color);
			if (room_entity_body_render_enabled(entity))
				obj_render(entity, color);
			obj_render_attachments(entity, 0x1000, color);
		}
	}

	backend_pop_matrix();
}

static void room_render(ng_room *room, ng_point_t camera_pos) {
	if (room->hide_render)
		return;

	// sort objects
	uint64_t temp_pos = arena_pos(state->temp_arena);
	sort_entity_t *nodes = ARENA_ALLOC_ARRAY(state->temp_arena, sort_entity_t, room->entities.count);
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		nodes[i].e = e;
		nodes[i].index = i;
		nodes[i].zsort_id = e->zsort_id;
	}
	qsort(nodes, room->entities.count, sizeof(nodes[0]), _sort_objects);

	// render background layers
	for (int32_t layer = 10; layer >= 6; layer--) {
		room_render_layer(room, nodes, layer, camera_pos);
	}

	// render the main layer with parallax and center offset
	room_render_layer(room, nodes, 5, camera_pos);

	backend_push_matrix();

	ng_point_t parallax_offset;
	parallax_offset.x = -(camera_pos.x - room->room_source_size.x * 0.5f) * room->layer_parallax[5].x;
	parallax_offset.y = -(camera_pos.y - room->room_source_size.y * 0.5f) * room->layer_parallax[5].y;
	backend_translate(parallax_offset.x, parallax_offset.y, 0);

	ng_point_t center_offset;
	center_offset.x = -room->room_source_size.x * 0.5f;
	center_offset.y = -room->room_source_size.y * 0.5f;
	backend_translate(center_offset.x, center_offset.y, 0);

	// draw objects of the layer
	for (uint32_t obj_index = 0; obj_index < room->entities.count; obj_index++) {
		entity_t *entity = nodes[obj_index].e;
		if (entity->screen_space || entity->layer)
			continue;
		if (!room_entity_render_enabled(entity))
			continue;

		color_t color = entity->color;
		if (!ps_rendering_light_pass() && entity->use_lighting) {
			color = room_actor_lighting(room, entity);
		}
			
		obj_render_attachments(entity, 0x8000, color);
		if (room_entity_body_render_enabled(entity))
			obj_render(entity, color);
		obj_render_attachments(entity, 0x1000, color);
	}

	backend_pop_matrix();

	// render foreground layers
	for (int32_t layer = 4; layer >= 0; layer--) {
		room_render_layer(room, nodes, layer, camera_pos);
	}

	arena_restore(state->temp_arena, temp_pos);
}

#if 0
static void room_remove_entity(ng_room* room, int layer, entity_t* e) {
  for (uint32_t i = 0; i < room->layer_entities.count; i++) {
    if(room->layer_entities.data[i] == e) {
      room->layer_entities.data[i] = room->layer_entities.data[room->layer_entities.count-1];
      room->layer_entities.count--;
      return;
    }
  }
}
#endif

static void room_add_entity(ng_room *room, int layer, entity_t *e) {
	NG_ASSERT(room->entities.count < MAX_OBJECTS_BY_ROOM);
	e->room = room;
	e->room_id = room->id;
	e->layer = layer;
	room_push_entity(room, e);
}

static void adjust_camera_magnets(ng_room *room, entity_t *actor) {
	// TODO: adjust camera magnets based on actor position and room settings
	if (!actor)
		return;

	ng_point_t actor_pos;
	obj_room_position(actor, &actor_pos);

	for (int i = 0; i < 5; ++i) {
		ng_zoom_magnet_t *magnet = &room->zoom_magnets[i];

		if (!magnet->enabled)
			continue;

		// Intersection test with the AABB (Axis-Aligned Bounding Box) if defined
		if (magnet->zone.x1 != 0.0f || magnet->zone.y1 != 0.0f ||
			rect_width(magnet->zone) != 0.0f || rect_height(magnet->zone) != 0.0f) {
			// If actor is outside the bounding rectangle (AABB), skip to the next magnet
			float min_x = magnet->zone.x1;
			float max_x = magnet->zone.x2;
			if (actor_pos.x < min_x || actor_pos.x > max_x)
				continue;

			float min_y = magnet->zone.y1;
			float max_y = magnet->zone.y2;
			if (actor_pos.y < min_y || actor_pos.y > max_y)
				continue;
		}

		// Compute the distance between the actor and the center of the magnet
		float dx = actor_pos.x - magnet->pos.x;
		float dy = actor_pos.y - magnet->pos.y;
		float dist = sqrtf(dx * dx + dy * dy);

		// If the actor is outside the outer radius, skip to the next magnet
		if (dist > magnet->outer_radius)
			continue;

		// Special condition: ignored if the option is enabled and the actor is walking
		if (magnet->wait_for_stand && actor->walking_flag)
			break;

		// Case A: The actor is within the inner radius of the magnet. In this case, we apply the target zoom and offset of the magnet to the camera.
		if (dist <= magnet->inner_radius) {
			state->scene.camera_base_zoom_dest = magnet->zoom;
			state->scene.camera_follow_offset.x = magnet->offset.x;
			state->scene.camera_follow_offset.y = magnet->offset.y;
			return;
		}

		// Case B: The actor is BETWEEN the inner and outer radius
		float range = magnet->outer_radius - magnet->inner_radius;
		float t = (dist - magnet->inner_radius) / range;

		t = NG_CLAMP(t, 0.0f, 1.0f);

		// Linear interpolation (Lerp):
		// t = 0 -> 100% magnet (inner radius)
		// t = 1 -> 100% normal camera (outer radius)
		float factor = 1.0f - t;

		// Interpolate the Zoom (between the magnet's zoom and the default zoom 1.0)
		float target_zoom = magnet->zoom * factor + 1.0f * t;

		// Interpolate the Offset (between the magnet's offset and (0,0))
		float offset_x = magnet->offset.x * factor;
		float offset_y = magnet->offset.y * factor;

		// Apply to the game scene
		state->scene.camera_base_zoom_dest = target_zoom;
		state->scene.camera_follow_offset.x = offset_x;
		state->scene.camera_follow_offset.y = offset_y;
		return;
	}

	// Reset the camera to default values if no magnet is affecting the actor
	state->scene.camera_base_zoom_dest = 1.0f;
	state->scene.camera_follow_offset.x = 0.0f;
	state->scene.camera_follow_offset.y = 0.0f;
}

static ng_point_t *room_parallax_offset(const entity_t *entity, ng_point_t *out_offset) {
	if (!entity->layer) {
		out_offset->x = 0.0f;
		out_offset->y = 0.0f;
		return out_offset;
	}

	float room_center_x = state->scene.room->room_source_size.x * 0.5f;
	float room_center_y = state->scene.room->room_source_size.y * 0.5f;

	float cam_offset_x = state->scene.camera_position.x - room_center_x;
	float cam_offset_y = state->scene.camera_position.y - room_center_y;

	NG_ASSERT(entity->layer >= -5 && entity->layer < (MAX_LAYERS - 5));
	ng_point_t parallax = state->scene.room->layer_parallax[entity->layer + 5];

	out_offset->x = cam_offset_x * (1.0f - parallax.x);
	out_offset->y = cam_offset_y * (1.0f - parallax.y);

	return out_offset;
}

static float room_scale_at_pos(ng_room *room, ng_point_t pos) {
	if (!room->lazy_inited) {
		room_lazy_init(room);
	}

	int matching_zone_index = 0;
	for (int zone_idx = 4; zone_idx >= 1; --zone_idx) {
		if (room->actor_scale_lookup[zone_idx].count) {
			if (rect_contains(room->scaling_zones[zone_idx].rect, pos)) {
				matching_zone_index = zone_idx;
				break;
			}
		}
	}

	actor_scale_lookup_t *scale_table = &room->actor_scale_lookup[matching_zone_index];
	if (!scale_table->count) {
		return 1.0f;
	}

	int y_index = NG_CLAMP((int)pos.y, 0, (int)(room->room_source_size.y) - 1);
	if (y_index >= (int)scale_table->count) {
		y_index = (int)scale_table->count - 1;
	}
	NG_ASSERT(y_index >= 0 && y_index < (int)scale_table->count);
	return scale_table->data[y_index];
}

static entity_t *room_find_actor_at(ng_room *room, ng_point_t room_pos, entity_t *exclude_actor, bool ignore_touchable, float epsilon) {
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->deleted || e->type != ENTITY_TYPE_ACTOR)
			continue;

		if (e == exclude_actor) {
			continue;
		}

		if (!e->untouchable || ignore_touchable) {
			ng_quad_t hotspotQuad;
			obj_hotspot(e, &hotspotQuad);

			if (quad_contains_point(&hotspotQuad, room_pos, epsilon)) {
				return e;
			}
		}
	}

	return 0;
}

static void room_remove_all_triggers(ng_room *self) {
	for (uint32_t i = 0; i < MAX_TRIGGERS; i++) {
		ng_trigger_t *trigger = &self->triggers[i];

		trigger->object = 0;
		trigger->id = 0;
		trigger->enabled = 0;
		trigger->executing = 0;
		trigger->callback = ng_null();
	}
}

static uint32_t room_add_trigger(ng_room *self, entity_t *object, ng_value_t code) {
	if (!object) {
		return 0;
	}

	for (int32_t slot = 0; slot < MAX_TRIGGERS; slot++) {
		ng_trigger_t *trigger = &self->triggers[slot];

		if (trigger->id == 0) {
			ng_quad_t hotspot_quad;
			obj_hotspot(object, &hotspot_quad);

			trigger->quad = hotspot_quad;

			if (code.type != NGNull) {
				trigger->callback = code;
			}

			trigger->id = object->id;
			// Set default trigger flags to 6 (0x02 Enter + 0x04 Exit enabled)
			trigger->enabled = 0x06;
			trigger->object = object;
			return trigger->id;
		}
	}

	return 0;
}

static void room_remove_trigger(ng_room *self, int32_t id) {
	for (int32_t slot = 0; slot < MAX_TRIGGERS; slot++) {
		ng_trigger_t *trigger = &self->triggers[slot];
		if (trigger->id == id) {
			trigger->object = 0;
			trigger->id = 0;
			trigger->enabled = 0;
			trigger->executing = 0;
			trigger->callback = ng_null();
			return;
		}
	}
}

static void room_enable_trigger(ng_room *self, uint32_t id, int32_t state) {
	uint8_t target_state = (state == 1) ? 6 : (uint8_t)state;

	for (int32_t slot = 0; slot < MAX_TRIGGERS; slot++) {
		ng_trigger_t *trigger = &self->triggers[slot];
		if (trigger->id == id) {
			trigger->enabled = target_state;
		}
	}
}

static float room_wind_rotation(const ng_room *self, const ng_point_t *factor) {
	float windAngleRad = self->wind_angle * DEG_TO_RAD;
	float windSpeed = self->wind_speed;

	float windXComponent = cosf(windAngleRad) * windSpeed * (factor->x * factor->x);
	float windYComponent = sinf(windAngleRad) * windSpeed * (factor->y * factor->y);

	float rotationOffset = windXComponent + windYComponent;

	if (rotationOffset < -90.0f) {
		return -90.0f;
	}
	if (rotationOffset > 90.0f) {
		return 90.0f;
	}

	return rotationOffset;
}

static void room_detach_from_layer(ng_room *this, entity_t *e) {
	if (e->layer < -5 || e->layer >= (MAX_LAYERS - 5)) {
		fprintf(stderr, "Entity %.*s has invalid layer %d\n", (int)e->key.size, e->key.data, e->layer);
		return;
	}

	if (e->type == ENTITY_TYPE_ACTOR) {
		e->layer = 0;
	}
}

static void room_remove_actor(ng_room *this, entity_t *actor) {
	if (actor->type != ENTITY_TYPE_ACTOR) {
		fprintf(stderr, "Removing non-actor %.*s from a room.\n", (int)actor->key.size, actor->key.data);
		return;
	}

	for (uint32_t i = 0; i < this->entities.count; i++) {
		if (this->entities.data[i] == actor) {
			this->entities.data[i] = this->entities.data[this->entities.count - 1];
			this->entities.count--;
			break;
		}
	}
	room_detach_from_layer(this, actor);
	obj_set_room(actor, NULL);
	obj_delete_all_attachments(actor);
}

static void room_add_actor(ng_room *this, entity_t *actor) {
	if (!actor) {
		return;
	}

	if (actor->type != ENTITY_TYPE_ACTOR) {
		fprintf(stderr, "Adding non-actor %.*s to a room.\n", (int)actor->key.size, actor->key.data);
		return;
	}

	ng_room *current_room = actor->room;
	if (current_room != this) {
		if (current_room) {
			room_remove_actor(current_room, actor);
		}

		obj_set_room(actor, this);
		if (obj_is_in_current_room(actor)) {
			obj_create_sprite(actor);
		}

		room_push_entity(this, actor);
		// TODO: room_add_sorted_object(this, actor, &this->_actor_list);
	}
}

static void _room_process_entity(entity_t *entity, ng_point_t room_pos, ng_point_t camera_pos, float dist, ng_array_t *result) {
	if (!entity || entity->untouchable || entity->hidden || (entity->type - 1) > 1) {
		return;
	}

	ng_point_t target_pos;
	obj_target_pos(entity, &target_pos);

	float posX = target_pos.x;
	float posY = target_pos.y;

	int32_t layer = entity->layer;
	NG_ASSERT(layer >= -5 && layer < (MAX_LAYERS-5));
	if (layer != 0) {
		float half_width = entity->room->room_source_size.x * 0.5f;
		float half_height = entity->room->room_source_size.y * 0.5f;

		float parallax_y = entity->room->layer_parallax[layer].y;
		float parallax_x = entity->room->layer_parallax[layer].x;

		float offset_x = -(camera_pos.x - half_width) * parallax_x;
		float offset_y = -(camera_pos.y - half_height) * (parallax_y - entity->controller_dist);

		posX += offset_x;
		posY += offset_y;
	}

	float dx = room_pos.x - posX;
	float dy = room_pos.y - posY;
	float euclideanDist = sqrtf(dx * dx + dy * dy);

	float scale_factor = entity->controller_dist;
	if (scale_factor == 0.0f) {
		scale_factor = 1.0f;
	}

	float calculated_dist = euclideanDist / scale_factor;

	if (calculated_dist >= dist) {
		return;
	}

	entity->temp_sort = calculated_dist;

	ng_arr_append(state->arena, result, entity->table);
}

ng_value_t room_find_objects_around(ng_room *this, ng_point_t room_pos, ng_point_t camera_pos, float dist) {
	ng_value_t result = ng_array(state->arena);
	ng_array_t *arr = ng_arr(result);

	for (uint32_t i = 0; i < this->entities.count; i++) {
		_room_process_entity(this->entities.data[i], room_pos, camera_pos, dist, arr);
	}

	return result;
}

static entity_t *room_find_object(ng_room *room, ng_string_t key_str) {
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->type != ENTITY_TYPE_ACTOR && str_equals(e->key, key_str)) {
			return e;
		}
	}
	return 0;
}

static void room_load_dictionary(ng_room *room, ng_dictionary_t *dict) {
	ng_value_t vars_obj = ng_dict_get(dict, NG_STRING("vars"));
	if (vars_obj.type != NGDictionary) {
		fprintf(stderr, "malformed or missing 'vars' entry\n");
		return;
	}

	remove_saveable_vars(ng_dict(room->table));

	ng_dictionary_t *vars_dict = ng_dict(vars_obj);
	ng_dict_iter_t iter = ng_dict_iter(vars_dict);
	ng_string_t key = {0};
	while (ng_dict_next(&iter, &key)) {
		ng_value_t obj_value = ng_dict_get(vars_dict, key);
		ng_value_t value = savegame_load_value(obj_value);
		ng_dict_set(state->arena, ng_dict(room->table), key, value);
	}

	ng_value_t objects_obj = ng_dict_get(dict, NG_STRING("objects"));
	if (objects_obj.type != NGArray) {
		fprintf(stderr, "malformed or missing 'objects' entry\n");
		return;
	}

	ng_array_t *objects_list = ng_arr(objects_obj);
	for (uint32_t i = 0; i < ng_arr_count(objects_list); i++) {
		ng_value_t object_dict = objects_list->data[i];
		ng_string_t key_str = ng_dict_str(ng_dict(object_dict), NG_STRING("key"));

		if (key_str.data && key_str.size > 0) {
			entity_t *entity = room_find_object(room, key_str);
			if (entity) {
				obj_load_dict(entity, object_dict);
			} else {
				fprintf(stderr, "Can't find object '%.*s'\n", (int)key_str.size, key_str.data);
			}
		}
	}
}

static ng_room *room_from_key(ng_string_t key) {
	for (uint32_t i = 0; i < state->rooms.count; i++) {
		ng_room *room = &state->rooms.data[i];
		if (str_equals(room->key, key)) {
			return room;
		}
	}
	return 0;
}

static void room_load_scaling_data(ng_room *this, ng_value_t scaling) {
	if (scaling.type == NGNull)
		return;

	ng_rect_t default_init_rect = (ng_rect_t){10.0f, 10.0f, 50.0f, 50.0f};

	for (int i = 0; i < 5; ++i) {
		this->scaling_zones[i].rect = default_init_rect;
		memset(this->scaling_zones[i].scale_data, 0, sizeof(this->scaling_zones[i].scale_data));
	}

	ng_array_t *scalings = ng_arr(scaling);
	for (uint32_t i = 0; i < ng_arr_count(scalings); i++) {
		ng_value_t dict_val = scalings->data[i];
		ng_dictionary_t *dict = ng_dict(dict_val);
		int zone_idx = ng_dict_int_or(dict, NG_STRING("zone"), 0);

		if (zone_idx >= 0 && zone_idx <= 4) {

			ng_array_t *data_points = ng_dict_arr(dict, NG_STRING("data"));
			if (data_points) {
				int pt_idx = 0;
				for (uint32_t j = 0; j < ng_arr_count(data_points); j++) {
					if (pt_idx >= 5)
						break; // Buffer overflow safeguard
					ng_value_t pt_obj_val = data_points->data[j];
					ng_point_t pt_obj = ng_pt(pt_obj_val);

					this->scaling_zones[zone_idx].scale_data[pt_idx].y = pt_obj.y;
					this->scaling_zones[zone_idx].scale_data[pt_idx].scale = pt_obj.x;
					pt_idx++;
				}
			}

			ng_rect_t default_rect = (ng_rect_t){50.0f, 50.0f, 50.0f, 50.0f};
			this->scaling_zones[zone_idx].rect = ng_dict_rect_or(dict, NG_STRING("rect"), default_rect);
		}
	}
}

static void room_build_actor_scaling(ng_room *this) {
	int max_y = (int)this->room_source_size.y;

	for (int zone_idx = 0; zone_idx < 5; ++zone_idx) {

		if (this->actor_scale_lookup[zone_idx].count) {
			free(this->actor_scale_lookup[zone_idx].data);
			this->actor_scale_lookup[zone_idx].data = NULL;
			this->actor_scale_lookup[zone_idx].count = 0;
		}

		float prev_scale = 1.0f;
		int prev_y = 0;

		for (int point_idx = 0; point_idx < 5; ++point_idx) {
			ng_scaling_data_t *current_pt = &this->scaling_zones[zone_idx].scale_data[point_idx];
			float curr_scale = current_pt->scale;
			int target_y = (int)current_pt->y;

			if (curr_scale != 0.0f) {

				if (!this->actor_scale_lookup[zone_idx].count) {
					int num_entries = max_y + 1;
					this->actor_scale_lookup[zone_idx].data = (float *)malloc(num_entries * sizeof(float));
					this->actor_scale_lookup[zone_idx].count = num_entries;

					for (int y = 0; y <= max_y; ++y) {
						this->actor_scale_lookup[zone_idx].data[y] = 1.0f;
					}
				}

				if (prev_y <= target_y) {
					float y_span = (float)(target_y - prev_y);

					for (int y = prev_y; y <= target_y; ++y) {
						if (y >= 0 && y <= max_y) {
							if (y_span <= 0.0f) {
								this->actor_scale_lookup[zone_idx].data[y] = prev_scale;
							} else {
								float t = (float)(y - prev_y) / y_span;

								if (t <= 0.0f) {
									this->actor_scale_lookup[zone_idx].data[y] = prev_scale;
								} else if (t < 1.0f) {
									this->actor_scale_lookup[zone_idx].data[y] = (1.0f - t) * prev_scale + t * curr_scale;
								} else {
									this->actor_scale_lookup[zone_idx].data[y] = curr_scale;
								}
							}
						}
					}
				}

				for (int y = target_y + 1; y <= max_y; ++y) {
					if (y >= 0) {
						this->actor_scale_lookup[zone_idx].data[y] = curr_scale;
					}
				}

				prev_scale = curr_scale;
				prev_y = target_y;
			}
		}
	}
}

static void room_lazy_init(ng_room *this) {
	if (this->lazy_inited)
		return;

	ng_value_t room_dict = this->j_room;
	if (room_dict.type == NGNull)
		return;

	if (this->room_source_size.x == 0.0f && this->room_source_size.y == 0.0f) {
		room_create_images(state->arena, this, 1);
		room_dict = this->j_room;
	}

	ng_value_t raw_scaling = ng_dict_get(ng_dict(room_dict), NG_STRING("scaling"));

	room_load_scaling_data(this, raw_scaling);
	room_build_actor_scaling(this);

	this->lazy_inited = true;
}

static void room_find_walk_path(ng_polygon_t *result, ng_room *this, int32_t set, ng_point_t start, ng_point_t end, uint32_t options) {
	wb_find_walk_path(result, &this->walkboxes, start, end, options);
}

static void room_debug_draw(ng_room *room) {
	backend_disable_texture();
	wb_debug_draw(&room->walkboxes);

	for (uint32_t i = 0; i < state->entities.count; ++i) {
		entity_t *e = &state->entities.data[i];
		if (e->walking_flag) {
			wb_debug_draw_path(&e->full_walk_path);
		}
	}

	for(uint32_t i = 0; i < MAX_LIGHTS; ++i) {
		backend_disable_texture();
		if (room->lights[i].enabled) {
			float room_center_x = state->scene.room->room_source_size.x * 0.5f;
			float room_center_y = state->scene.room->room_source_size.y * 0.5f;

			float cam_offset_x = state->scene.camera_position.x - room_center_x;
			float cam_offset_y = state->scene.camera_position.y - room_center_y;
			
			backend_color4f(room->lights[i].color1.r, room->lights[i].color1.g, room->lights[i].color1.b, 1);
			draw_circle((circle_t){room->lights[i].pos.x - cam_offset_x, room->lights[i].pos.y - cam_offset_y, room->lights[i].inner_radius, 24});
			backend_color4f(room->lights[i].color2.r, room->lights[i].color2.g, room->lights[i].color2.b, 1);
			draw_circle((circle_t){room->lights[i].pos.x - cam_offset_x, room->lights[i].pos.y - cam_offset_y, room->lights[i].outer_radius, 24});
		}
		backend_enable_texture();
	}
}

static int32_t room_walkboxes_hidden(ng_room *room, ng_string_t name, uint8_t state) {
	int32_t result = wb_walkboxes_hidden(&room->walkboxes, name, state);
	if (result)
		room->walkboxes_dirty = 1;
	return result;
}

static void room_adjust_camera_magnets(ng_room *this_room, entity_t *actor) {
	if (!actor)
		return;

	ng_point_t actor_pos;
	obj_room_position(actor, &actor_pos);
	float actor_x = actor_pos.x;
	float actor_y = actor_pos.y;

	for (int i = 0; i < 5; i++) {
		ng_zoom_magnet_t *magnet = &this_room->zoom_magnets[i];

		if (!magnet->enabled) {
			continue;
		}

		float dx = actor_x - magnet->pos.x;
		float dy = actor_y - magnet->pos.y;
		float dist_sq = (dx * dx) + (dy * dy);
		float dist = sqrtf(dist_sq);

		if (dist > magnet->outer_radius) {
			continue;
		}

		if (magnet->wait_for_stand && actor->walking_flag) {
			break;
		}

		if (dist <= magnet->inner_radius) {
			state->scene.camera_base_zoom_dest = magnet->zoom;
			state->scene.camera_follow_offset.x = magnet->offset.x;
			state->scene.camera_follow_offset.y = magnet->offset.y;
			return;
		}

		float range = magnet->outer_radius - magnet->inner_radius;
		float t = (range > 0.0f) ? (dist - magnet->inner_radius) / range : 0.0f;

		if (t < 0.0f)
			t = 0.0f;
		if (t > 1.0f)
			t = 1.0f;

		state->scene.camera_base_zoom_dest = magnet->zoom;
		state->scene.camera_follow_offset.x = magnet->offset.x;
		state->scene.camera_follow_offset.y = magnet->offset.y;
		return;
	}

	state->scene.camera_base_zoom_dest = 1.0f;
	state->scene.camera_follow_offset.x = 0.0f;
	state->scene.camera_follow_offset.y = 0.0f;
}

static void room_magnet_enabled(ng_room *this, int32_t magnet_id, uint8_t magnet_state) {
	if (magnet_id > 4)
		return;

	this->zoom_magnets[magnet_id].enabled = magnet_state;
	room_adjust_camera_magnets(this, state->scene.actor);
}

static void room_layer_hidden(ng_room *this, int32_t layer_id, uint8_t hidden) {
	if (layer_id >= -5 && layer_id < (MAX_LAYERS - 5)) {
		this->layer_hidden[5 + layer_id] = hidden;
	}
}

static void room_attach_to_layer(ng_room *room, entity_t *e, int32_t layer) {
	if (!e) {
		return;
	}

	room_detach_from_layer(room, e);

	if (layer == -999) {
		return;
	}

	e->layer = layer;
	NG_ASSERT(layer >= -5 && layer < (MAX_LAYERS-5));
}

static ng_point_t room_find_walk_point(ng_room *r, int set, ng_point_t pos) {
    (void)set;
    return wb_find_walk_point(&r->walkboxes, pos, WB_INVALID_POINT);
}

static void room_purge_deleted(ng_room *room) {
	uint32_t j = 0;
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->deleted && e->temporary) {
			room_detach_from_layer(room, e);
			obj_delete_all_attachments(e);
			ng_dict_rm(ng_dict(room->table), e->key);
			if (entity_can_be_recycled(e)) {
				entity_recycle(e);
			}
			continue;
		}
		room->entities.data[j++] = e;
	}
	room->entities.count = j;
}

static void room_push_entity(ng_room *room, entity_t *e) {
	if (room->entities.count >= MAX_OBJECTS_BY_ROOM)
		room_purge_deleted(room);
	NG_ASSERT(room->entities.count < MAX_OBJECTS_BY_ROOM);
	room->entities.data[room->entities.count++] = e;
}
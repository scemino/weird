static ng_game_image *to_image(ng_value_t value) {
	if (value.type == NGInteger && (ng_int(value) == -1 || ng_int(value) == 0)) {
		return 0;
	}
	return ng_ptr(value);
}

static int32_t cmdDeleteImage(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *img = to_image(vm_get(thread, 0));
	if (img) {
		scene_delete_image(img);
	}
	vm_push(thread, ng_integer(0));
	return 1;
}

static int32_t cmdIsImageValid(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *img = to_image(vm_get(thread, 0));
	if (!img) {
		vm_push_null(thread);
		return 1;
	}
	vm_push(thread, ng_integer(scene_is_image_valid(img)));
	return 1;
}

static int32_t cmdCreateImage(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 0) {
		ng_image *image = (ng_image *)gc_alloc(GC_SCAN, sizeof(ng_image));
		ng_game_image *game_image = scene_image_new();
		game_image->type = IMG_IMAGE;
		game_image->image = image;
		game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
		scene_add(game_image);
		vm_push(thread, ng_pointer(game_image));
		return 1;
	} else if (num_params == 1) {
		ng_string_t sheet_name = ng_str(vm_get(thread, 0));
		ng_image *img = room_image_from_id(state->arena, sheet_name);
		NG_ASSERT(img);
		ng_game_image *game_image = scene_image_new();
		game_image->type = IMG_IMAGE;
		game_image->image = img;
		game_image->origin = (ng_point_t){rect_width(img->ss_img->spriteSourceSize) * 0.5f, rect_height(img->ss_img->spriteSourceSize) * 0.5f};
		game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
		scene_add(game_image);
		vm_push(thread, ng_pointer(game_image));
		return 1;
	} else if (num_params == 2) {
		ng_string_t sheet = ng_str(vm_get(thread, 0));
		// HACK: I have to trim this string due to a bug in regex capture ("@image fmod")
		ng_string_t name = str_trim_start(ng_str(vm_get(thread, 1)));
		str_find_result_t res = str_find(name, '.');
		if(!sheet.size && res.found) {
			name = str_slice(name, 0, res.index);
		}
		ng_image *img = sheet.size ? room_get_image(state->arena, sheet, name) : room_image(state->arena, name);
		NG_ASSERT(img);
		ng_game_image *game_image = scene_image_new();
		game_image->type = IMG_IMAGE;
		game_image->image = img;
		game_image->origin = (ng_point_t){rect_width(img->ss_img->spriteSourceSize) * 0.5f, rect_height(img->ss_img->spriteSourceSize) * 0.5f};
		game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
		scene_add(game_image);
		vm_push(thread, ng_pointer(game_image));
		return 1;
	} else if (num_params == 3) {
		ng_string_t sheet = ng_str(vm_get(thread, 0));
		ng_value_t names_v = vm_get(thread, 1);
		if (names_v.type == NGArray) {
			ng_point_t pos = ng_pt(vm_get(thread, 2));
			ng_array_t *arr = ng_arr(names_v);
			uint32_t n = ng_arr_count(arr);
			if (n == 0) return 0;

			int32_t fps = 0;
			uint32_t start = 0;
			ng_value_t first = ng_arr_v(arr, 0);
			if (first.type == NGInteger || first.type == NGFloat) {
				fps = (int32_t)to_float(first);
				start = 1;
			}

			ng_value_t frames = ng_array(state->arena);
			for (uint32_t i = start; i < n; i++) {
				ng_value_t v = ng_arr_v(arr, i);
				if (v.type == NGNull) continue;
				ng_arr_append(state->arena, ng_arr(frames), v);
			}

			ng_game_image *game_image = fps
				? anim_sprite_new_with_images((float)fps, frames, sheet)
				: image_node_new_with_images(frames, sheet);
			game_image->pos = pos;
			scene_add(game_image);
			vm_push(thread, ng_pointer(game_image));
			return 1;
		} else if(names_v.type == NGString) {
			ng_point_t pos = ng_pt(vm_get(thread, 2));
			ng_image *img = room_get_image(state->arena, sheet, ng_str(names_v));
			NG_ASSERT(img);
			ng_game_image *game_image = scene_image_new();
			game_image->type = IMG_IMAGE;
			game_image->image = img;
			game_image->origin = (ng_point_t){rect_width(img->ss_img->spriteSourceSize) * 0.5f, rect_height(img->ss_img->spriteSourceSize) * 0.5f};
			game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
			game_image->pos = pos;
			scene_add(game_image);
			vm_push(thread, ng_pointer(game_image));
			return 1;
		}
	} else {
		NG_ASSERT(0 && "Invalid number of parameters for CreateImage");
	}

	return 1;
}

static int32_t cmdCreateLineImage(dink_thread_t *thread, uint32_t num_params) {
	ng_point_t p1 = ng_pt(vm_get(thread, 0));
	ng_point_t p2 = ng_pt(vm_get(thread, 1));
	color_t color = to_color_v(vm_get(thread, 2));
	int width = ng_int(vm_get(thread, 3));
	ng_game_image *game_image = scene_image_new();
	game_image->type = IMG_LINE;
	game_image->line.p1 = p1;
	game_image->line.p2 = p2;
	game_image->line.width = width;
	game_image->color = color_a(color, 1.f);
	scene_add(game_image);
	vm_push(thread, ng_pointer(game_image));
	return 1;
}
static int32_t cmdImageAt(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *img = to_image(vm_get(thread, 0));
	if (num_params == 1) {
		if (img) {
			vm_push(thread, ng_point(img->pos.x, img->pos.y));
		} else {
			vm_push(thread, ng_point(0, 0));
		}
		return 1;
	} else if (num_params == 2) {
		if (img) {
			img->pos = ng_pt(vm_get(thread, 1));
		}
		return 0;
	} else if (num_params == 3) {
		if (img) {
			float x = to_float(vm_get(thread, 1));
			float y = to_float(vm_get(thread, 2));
			img->pos = (ng_point_t){x, y};
		}
		return 0;
	} else {
		NG_ASSERT(0 && "Invalid number of parameters");
		return 0;
	}
}

static void img_set_color(ng_game_image *img, color_t color) {
	img->color = color;
	for (int i = 0; i < state->gfx.images.count; i++) {
		ng_game_image *child = state->gfx.images.data[i];
		if (child->parent == img) {
			img_set_color(child, color);
		}
	}
}

static int32_t cmdImageColor(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *img = to_image(vm_get(thread, 0));
	if (img) {
		color_t color = to_color_v(vm_get(thread, 1));
		color = color_a(color, img->color.a);
		img_set_color(img, color);
	}
	return 0;
}

static int32_t cmdImageSort(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *img = to_image(vm_get(thread, 0));
	if (img) {
		int sort = ng_int(vm_get(thread, 1));
		img->sort = sort;
		scene_sort_image();
	}
	return 0;
}

static int32_t cmdCreateButton(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t id = vm_get(thread, 0);
	ng_game_image *img = ng_ptr(vm_get(thread, 1));
	ng_game_image *parent = ng_ptr(vm_get(thread, 2));
	ng_value_t code = vm_get(thread, 3);
	ng_button *button = (ng_button *)gc_alloc(GC_SCAN, sizeof(ng_button));
	button->id = id;
	button->img = img;
	button->code = code;
	button->parent = parent;
	button->zsort = img ? img->sort : 0;
	// img->parent = parent;
	scene_add_button(button);
	vm_push(thread, ng_pointer(button));
	return 1;
}

static int32_t cmdCreateTextImage(dink_thread_t *thread, uint32_t num_params) {
	ng_font *font = ng_ptr(vm_get(thread, 0));
	ng_value_t text_value = vm_get(thread, 1);
	ng_string_t text = text_value.type == NGString ? ng_str(text_value) : (ng_string_t){0};
	uint32_t flags = ng_int(vm_get(thread, 2));
	if (!flags) {
		flags = ALIGN_CENTER;
	}
	ng_game_image *game_image = scene_image_new();
	game_image->type = IMG_TEXT;
	game_image->color = (color_t){1.f, 1.f, 1.f, 1.f};
	uint64_t temp_pos = arena_pos(state->temp_arena);
	game_image->text = font_text(state->arena, font, translate_text(state->temp_arena, text), flags);
	arena_restore(state->temp_arena, temp_pos);
	game_image->origin = (ng_point_t){game_image->text->bounds_w * 0.5f, game_image->text->bounds_h * 0.5f};
	scene_add(game_image);
	vm_push(thread, ng_pointer(game_image));
	return 1;
}

static int32_t cmdImageAlpha(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *img = to_image(vm_get(thread, 0));
	if (img) {
		float alpha = to_float(vm_get(thread, 1));
		img->color.a = alpha;
	}
	return 0;
}

static int32_t cmdImageParentChild(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image1 = to_image(vm_get(thread, 0));
	ng_game_image *game_image2 = to_image(vm_get(thread, 1));
	if (game_image2) {
		// TODO: investigate why we need to do that
		ng_game_image *slow = game_image1;
		ng_game_image *fast = game_image1;
		while (slow) {
			if (slow == game_image2) {
				fprintf(stderr, "imageParentChild: parent %p would create a cycle for image %p\n",
						(void *)game_image1, (void *)game_image2);
				vm_dump_callstack(thread);
				return 0;
			}
			slow = slow->parent;
			if (fast && fast->parent)
				fast = fast->parent->parent;
			else
				fast = NULL;
			if (slow && slow == fast) {
				fprintf(stderr, "imageParentChild: parent %p already has a cyclic ancestry\n",
						(void *)game_image1);
				vm_dump_callstack(thread);
				return 0;
			}
		}
		game_image2->parent = game_image1;
		game_image2->child_order = 0;
		if (game_image1) {
			game_image2->child_order = 1;
			for (uint32_t i = 0; i < state->gfx.images.count; i++) {
				ng_game_image *sibling = state->gfx.images.data[i];
				if (sibling != game_image2 && sibling->parent == game_image1 &&
					sibling->child_order >= game_image2->child_order) {
					game_image2->child_order = sibling->child_order + 1;
				}
			}
		}
	}
	return 0;
}

static int32_t cmdImageAlphaFromTo(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	if (!game_image)
		return 0;
	int easing = ng_int(vm_get(thread, 1));
	float time = to_float(vm_get(thread, 2));
	float from = to_float(vm_get(thread, 3));
	float to = to_float(vm_get(thread, 4));
	game_image->color.a = from;
	ng_motor_from_to_float(&game_image->alpha_motor, from, to, time, easing);
	return 0;
}

static int32_t cmdImageScale(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	if (num_params == 2) {
		ng_point_t scale = vm_get_point(thread, 1);
		game_image->scale = scale;
	} else if (num_params == 4) {
		float time = to_float(vm_get(thread, 1));
		float from = to_float(vm_get(thread, 2));
		float to = to_float(vm_get(thread, 3));
		// If 'from' is -1, use the current scale as the starting point for the animation.
		ng_point_t pt_from = from == -1 ? game_image->scale : (ng_point_t){from, from};
		ng_point_t pt_to = (ng_point_t){to, to};
		game_image->scale = pt_from;
		ng_motor_from_to_point(&game_image->scale_motor, pt_from, pt_to, time, NG_MOTOR_EASING_LINEAR);
	}
	return 0;
}

static int32_t cmdImageRotate(dink_thread_t *thread, uint32_t num_params) {
	if (num_params == 2) {
		ng_game_image *game_image = to_image(vm_get(thread, 0));
		float rotation = to_float(vm_get(thread, 1));
		game_image->rotation = rotation;
	} else {
		NG_ASSERT(0 && "Unsupported number of parameters for imageRotate");
	}
	return 0;
}

static int32_t cmdImageHide(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	int hide = to_int(vm_get(thread, 1));
	int frozen = num_params == 3 ? to_int(vm_get(thread, 2)) : 0;
	if (game_image) {
		game_image->hidden = hide;
		game_image->frozen = frozen;
	}
	return 0;
}

static int32_t cmdImagePushPopFrozen(dink_thread_t *thread, uint32_t num_params) {
	scene_img_push_pop_frozen(to_int(vm_get(thread, 0)) ? 1 : -1);
	return 0;
}

static int32_t cmdImageSize(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *img = to_image(vm_get(thread, 0));
	ng_point_t size = img_size(img);
	vm_push(thread, ng_point(size.x, size.y));
	return 1;
}

static int32_t cmdCreateRectImage(dink_thread_t *thread, uint32_t num_params) {
	ng_value_t v1 = vm_get(thread, 0);
	ng_value_t v2 = vm_get(thread, 1);
	ng_value_t v3 = vm_get(thread, 2);
	ng_point_t p1 = v1.type == NGPoint ? ng_pt(v1) : (ng_point_t){to_float(v1), to_float(v1)};
	ng_point_t p2 = v2.type == NGPoint ? ng_pt(v2) : (ng_point_t){to_float(v2), to_float(v2)};
	color_t fill_color;
	uint32_t radius = 0;
	if (v3.type == NGDictionary) {
		// ex: {fill_color = 0xFF400000, stroke_color = -1, stroke_width = 3, radius = 10}
		fill_color = ng_dict_color_or(ng_dict(v3), NG_STRING("fill_color"), (color_t){0});
		radius = ng_dict_int_or(ng_dict(v3), NG_STRING("radius"), 0);
	} else {
		fill_color = to_color_v(vm_get(thread, 2));
		radius = num_params == 4 ? ng_int(vm_get(thread, 3)) : 0;
	}
	ng_game_image *game_image = scene_image_new();
	game_image->type = IMG_SHAPE;
	game_image->shape.rect = (ng_rect_t){p1.x, p1.y, p2.x, p2.y};
	game_image->color = color_a(fill_color, 1.f);
	game_image->shape.radius = radius;
	// TODO: stroke_color, stroke_width
	scene_add(game_image);
	vm_push(thread, ng_pointer(game_image));
	return 1;
}

static int32_t cmdImageWiggle(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	if (!game_image) {
		fprintf(stderr, "cmdImageWiggle: game_image is NULL\n");
		return 0;
	}
	float time = to_float(vm_get(thread, 1));
	float amount = to_float(vm_get(thread, 2));
	int loops = to_int(vm_get(thread, 3));
	ng_motor_from_to_wiggle_point(&game_image->offset_motor, (ng_point_t){0, 0}, (ng_point_t){amount, amount}, time, loops);
	return 0;
}

static int32_t cmdImageMoveFromTo(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	int type = to_int(vm_get(thread, 1));
	float time = to_float(vm_get(thread, 2));
	ng_point_t from = vm_get_point(thread, 3);
	ng_point_t to = vm_get_point(thread, 4);
	game_image->pos = from;
	ng_motor_from_to_point(&game_image->pos_motor, from, to, time, type);
	return 0;
}

static int32_t cmdImageAlign(dink_thread_t *thread, uint32_t num_params) {
	// TODO: cmdImageAlign
	fprintf(stderr, "TODO: cmdImageAlign\n");
	vm_dump_callstack(thread);
	return 0;
}

static int32_t cmdImageOffsetNoise(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	float amount = to_float(vm_get(thread, 1));
	img_offset_noise(game_image, amount);
	return 0;
}

static int32_t cmdImageTouchable(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	int touchable = to_int(vm_get(thread, 1));
	if (game_image) {
		game_image->untouchable = !touchable;
	}
	return 0;
}

static int32_t cmdButtonAdjust(dink_thread_t *thread, uint32_t num_params) {
	// TODO: cmdButtonAdjust
	fprintf(stderr, "TODO: cmdButtonAdjust\n");
	return 0;
}

static int32_t cmdImageReplaceText(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	ng_string_t text = ng_str(vm_get(thread, 1));
	font_update_text(state->arena, game_image->text, text);
	return 0;
}

static int32_t cmdImageName(dink_thread_t *thread, uint32_t num_params) {
	// TODO: cmdImageName
	fprintf(stderr, "TODO: cmdImageName\n");
	return 0;
}

static int32_t cmdImageClampToScreen(dink_thread_t *thread, uint32_t num_params) {
	ng_game_image *game_image = to_image(vm_get(thread, 0));
	uint8_t clamp_to_screen = to_int(vm_get(thread, 1));
	if (game_image) {
		game_image->clamp_to_screen = clamp_to_screen;
	}
	return 0;
}

static int32_t cmdFindButtonAt(dink_thread_t *thread, uint32_t num_params) {
	ng_point_t p = vm_get_point(thread, 0);
	ng_button *btn = scene_find_button_at(p);
	if (!btn) {
		vm_push_null(thread);
		return 1;
	}

	vm_push(thread, btn->id);
	return 1;
}

static int32_t cmdImageTextOutline(dink_thread_t *thread, uint32_t num_params) {
	// ng_game_image* game_image = to_image(vm_get(thread, 0));
	// color_t color = to_color_v(vm_get(thread, 1));
	int outline_thickness = num_params == 3 ? to_int(vm_get(thread, 2)) : 1;
	// TODO:
	fprintf(stderr, "TODO: cmdImageTextOutline %d\n", outline_thickness);
	// if(game_image) {
	//   game_image->text->outline = outline;
	// }
	return 0;
}

static void imagelib_init(void) {
	vm_add_native_func("deleteImage", 1, 1, cmdDeleteImage);
	vm_add_native_func("isImageValid", 1, 1, cmdIsImageValid);
	vm_add_native_func("createImage", 0, 4, cmdCreateImage);
	vm_add_native_func("createLineImage", 4, 4, cmdCreateLineImage);
	vm_add_native_func("imageAt", 1, 3, cmdImageAt);
	vm_add_native_func("imageColor", 2, 2, cmdImageColor);
	vm_add_native_func("imageSort", 1, 2, cmdImageSort);
	vm_add_native_func("imageAlpha", 2, 2, cmdImageAlpha);
	vm_add_native_func("createButton", 4, 4, cmdCreateButton);
	vm_add_native_func("createTextImage", 3, 3, cmdCreateTextImage);
	vm_add_native_func("createRectImage", 3, 4, cmdCreateRectImage);
	vm_add_native_func("imageParentChild", 2, 2, cmdImageParentChild);
	vm_add_native_func("imageAlphaFromTo", 5, 5, cmdImageAlphaFromTo);
	vm_add_native_func("imageScale", 2, 3, cmdImageScale);
	vm_add_native_func("imageScaleFromTo", 4, 4, cmdImageScale);
	vm_add_native_func("imageRotate", 2, 2, cmdImageRotate);
	vm_add_native_func("imageHide", 2, 3, cmdImageHide);
	vm_add_native_func("imagePushPopFrozen", 1, 1, cmdImagePushPopFrozen);
	vm_add_native_func("imageSize", 1, 1, cmdImageSize);
	vm_add_native_func("imageWiggle", 4, 4, cmdImageWiggle);
	vm_add_native_func("imageMoveFromTo", 5, 5, cmdImageMoveFromTo);
	vm_add_native_func("imageAlign", 2, 2, cmdImageAlign);
	vm_add_native_func("imageOffsetNoise", 2, 2, cmdImageOffsetNoise);
	vm_add_native_func("imageTouchable", 2, 2, cmdImageTouchable);
	vm_add_native_func("buttonAdjust", 2, 3, cmdButtonAdjust);
	vm_add_native_func("imageReplaceText", 2, 2, cmdImageReplaceText);
	vm_add_native_func("imageName", 2, 2, cmdImageName);
	vm_add_native_func("imageClampToScreen", 2, 2, cmdImageClampToScreen);
	vm_add_native_func("findButtonAt", 1, 1, cmdFindButtonAt);
	vm_add_native_func("imageTextOutline", 2, 3, cmdImageTextOutline);
}

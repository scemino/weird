static void app_joystick_vibrate_pause(uint8_t state);
static void scene_render_overlays(void);
static ng_point_t scene_screen_to_window(ng_point_t p, uint8_t invertYAxis);
ng_rect_t *scene_screen_frame(ng_rect_t *out_rect, ng_layout_units_t units);
static void dlg_update(void);
static void scene_end_yack(void);
static void sayline_done(int32_t id);
static void app_quit_now(void);
static void scene_input_state(uint32_t new_state);
static void button_callback(ng_value_t *code, ng_value_t *button_id, int event, ng_point_t pos, int flags);
static int app_update_button_hover(void);
static void app_update_hover(void);
static uint8_t _update_button_drag(ng_point_t pos);
static void app_invalidate_button_hover(ng_point_t pos);

static ng_point_t scene_aspect_size(float dw, float dh, float ref_w, float ref_h, float min_aspect, float max_aspect) {
	float win_aspect = dw / dh;
	float clamped = NG_CLAMP(win_aspect, min_aspect, max_aspect);
	float ref_aspect = ref_w / ref_h;
	if (ref_aspect < clamped) {
		return (ng_point_t){.x = ceilf(ref_h * clamped), .y = ref_h};
	}
	return (ng_point_t){.x = ref_w, .y = ceilf(ref_w / clamped)};
}

static uint32_t _scene_find_empty_img_slot(void) {
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		ng_game_image_t *image = state->gfx.images.data[i];
		if (image->deleted && image->pooled) {
			game_image_release(image);
			return i;
		}
	}
	if (state->gfx.images.count < 1024)
		return state->gfx.images.count++;
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		if (state->gfx.images.data[i]->deleted) {
			return i;
		}
	}
	return state->gfx.images.count;
}

static void scene_sort_image(void) {
	for (uint32_t i = 1; i < state->gfx.images.count; i++) {
		ng_game_image_t *image = state->gfx.images.data[i];
		uint32_t j = i;

		while (j > 0 && state->gfx.images.data[j - 1]->sort > image->sort) {
			state->gfx.images.data[j] = state->gfx.images.data[j - 1];
			j--;
		}

		state->gfx.images.data[j] = image;
	}
}

static void scene_add(ng_game_image_t *image) {
	uint32_t i = _scene_find_empty_img_slot();
	NG_ASSERT(i < 1024);
	image->sort = 1;
	state->gfx.images.data[i] = image;
	state->gfx.images_dirty = 1;
}

static void scene_detach_image(ng_game_image_t *image) {
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		if (state->gfx.images.data[i] == image) {
			game_image_unlink(image);
			image->child_order = 0;
			return;
		}
	}
}

static uint8_t scene_is_image_valid(ng_game_image_t *image) {
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		if (state->gfx.images.data[i] == image && state->gfx.images.data[i]->deleted == 0) {
			return 1;
		}
	}
	return 0;
}

static ng_string_t scene_image_name(ng_game_image_t *image) {
	ng_string_t s = {0, 0};
	if (image->name.size) {
		s = image->name;
	} else if (image->type == IMG_IMAGE && image->image && image->image->ss_img) {
		s = image->image->ss_img->name;
	} else if (image->type == IMG_TEXT) {
		s = image->text->text;
	}
	return s;
}

static void scene_delete_image(ng_game_image_t *image) {
	if (image->deleted)
		return;
	// mark buttons associated with this image as deleted first
	for (uint32_t i = 0; i < state->scene.buttons.count; i++) {
		if (state->scene.buttons.data[i]->img == image) {
			state->scene.buttons.data[i]->deleted = 1;
			ng_string_t s = scene_image_name(state->scene.buttons.data[i]->img);
			printf("Deleted button %p for image %.*s\n", state->scene.buttons.data[i], (int)s.size, s.data);
		}
	}
	// then mark image as deleted as well as its children
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		if (state->gfx.images.data[i] == image) {
			state->gfx.images.data[i]->deleted = 1;
			// ng_string_t s = scene_image_name(state->gfx.images.data[i]);
			// printf("Deleted image %p (%.*s)\n", state->gfx.images.data[i], (int)s.size, s.data);
		}
	}
	for (ng_game_image_t *child = image->first_child; child; child = child->next_sibling) {
		scene_delete_image(child);
	}
	image->deleted = 1;
}

static uint32_t _scene_find_empty_btn_slot(void) {
	if (state->scene.buttons.count < 1024)
		return state->scene.buttons.count++;
	for (uint32_t i = 0; i < state->scene.buttons.count; i++) {
		if (state->scene.buttons.data[i]->deleted) {
			return i;
		}
	}
	return state->scene.buttons.count;
}

static void scene_add_button(ng_button_t *button) {
	uint32_t i = _scene_find_empty_btn_slot();
	NG_ASSERT(i < 1024);
	state->scene.buttons.data[i] = button;
}

static void scene_render_saylines(void) {
	if (!state->scene.room)
		return;

	backend_push_matrix();
	const color_t default_color = {1.0f, 1.0f, 1.0f, 1.0f};
	for (uint32_t i = 0; i < state->entities.count; i++) {
		entity_t *e = &state->entities.data[i];
		if (e->type != ENTITY_TYPE_ACTOR)
			continue;
		entity_render_attachments(e, 0x800, default_color);
	}
	backend_pop_matrix();
}

static void ps_render_group_enable(uint32_t group, int enabled);
static void ps_render_group_enable_only(uint32_t group);
static void ps_render_group_restore_default(void);
static uint8_t ps_rendering_light_pass(void);
static uint8_t ps_rendering_overlay_pass(void);
static void scene_update_lightning(float elapsed_s);
static void scene_render_lightning(void);
static void scene_update_quick_message(float elapsed_s);

static uint8_t scene_entity_light_render_enabled(entity_t *entity) {
	(void)entity;
	/* Traverse all entities so light-group emitters attached to normal entities can render. */
	return 1;
}

static uint8_t scene_entity_body_render_enabled(entity_t *entity) {
	if (!entity) return 0;
	uint32_t group = entity->render_group;
	uint32_t id = group & kNGRenderGroupID;
	if (ps_rendering_light_pass()) {
		/* Only the Light render group is active in the original light pass. Actor skeletons are
		 * traversed so their light slots (named "#light") can be drawn into the light buffer. */
		if (id == kNGRenderGroupLight)
			return 1;
		if (entity->type == ENTITY_TYPE_ACTOR && entity->spine)
			return 1;
		return 0;
	}
	if (ps_rendering_overlay_pass()) {
		/* Overlay pass: only Overlay-group bodies (tint layers) render into the overlay buffer. */
		return id == kNGRenderGroupOverlay;
	}
	/* During the lighting postprocess, explicit Light-group bodies render only into the light buffer. */
	if (state && state->scene.lighting.enabled && id == kNGRenderGroupLight)
		return 0;
	/* Overlay-group bodies render only into the overlay buffer, never the color pass. */
	if (id == kNGRenderGroupOverlay)
		return 0;
	return 1;
}

static void scene_render_screen_entities(void) {
	if (state->scene.screen_entities_count == 0)
		return;

	color_t default_color = {1.0f, 1.0f, 1.0f, 1.0f};

	for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
		entity_t *entity = state->scene.screen_entities[i];
		if (!entity)
			continue;
		if (!scene_entity_light_render_enabled(entity))
			continue;

		entity_render_attachments(entity, 0x8000, default_color);
		if (scene_entity_body_render_enabled(entity))
			entity_render(entity, default_color);
		entity_render_attachments(entity, 0x1000, default_color);
	}
}

static void scene_render_room(void) {
	if (!state->scene.room)
		return;

	float cam_matrix[16];
	backend_modelview();
	backend_push_matrix();
	camera_matrix(cam_matrix, CAM_OPT_SHAKE | CAM_OPT_ROTATE);
	backend_mult_matrix(cam_matrix);

	ng_point_t camera_pos;
	if (!state->scene.camera_detached) {
		clamped_camera_translation(&camera_pos, CAM_OPT_TRANSLATE | CAM_OPT_ROTATE);
	} else {
		camera_pos = state->scene.camera_position;
	}

	room_render(state->scene.room, camera_pos);
	backend_pop_matrix();
}

static void scene_render_light_entities(void) {
	/* Mirrors original: enable light render group, renderRoom + renderScreenEntities. */
	ng_point_t screen_size;
	scene_screen_size(&screen_size, LAYOUT_POINTS);

	backend_projection();
	backend_identity();
	backend_ortho(0.0f, screen_size.x, 0.0f, screen_size.y, -1.0f, 1.0f);
	backend_modelview();
	backend_identity();

	ps_render_group_enable_only(kNGRenderGroupLight);
	scene_render_room();
	scene_render_screen_entities();
	ps_render_group_restore_default();
}

static void scene_render_overlay_entities(void) {
	ng_point_t screen_size;
	scene_screen_size(&screen_size, LAYOUT_POINTS);

	backend_projection();
	backend_identity();
	backend_ortho(0.0f, screen_size.x, 0.0f, screen_size.y, -1.0f, 1.0f);
	backend_modelview();
	backend_identity();

	ps_render_group_enable_only(kNGRenderGroupOverlay);
	scene_render_room();
	scene_render_screen_entities();
	ps_render_group_restore_default();
}

static bool scene_has_overlay_entities(void) {
	if (state->scene.room) {
		ng_room_t *room = state->scene.room;
		for (uint32_t i = 0; i < room->entities.count; i++) {
			entity_t *e = room->entities.data[i];
			if (e && !e->hidden && !e->deleted && (e->render_group & kNGRenderGroupID) == kNGRenderGroupOverlay)
				return true;
		}
	}
	for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
		entity_t *e = state->scene.screen_entities[i];
		if (e && !e->hidden && !e->deleted && (e->render_group & kNGRenderGroupID) == kNGRenderGroupOverlay)
			return true;
	}
	return false;
}

static void scene_render_images(int sort) {
	if (state->gfx.images_dirty) {
		scene_sort_image();
		state->gfx.images_dirty = 0;
	}
	backend_push_matrix();
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		ng_game_image_t *img = state->gfx.images.data[i];

		if (img->hidden || img->detached || img->parent)
			continue;
		if (!((sort < 0 && img->sort < 0) || (sort > 0 && img->sort > 0)))
			continue;

		ng_point_t off = {0, 0};
		if (img->clamp_to_screen) {
		    ng_point_t scr;
		    scene_screen_size(&scr, LAYOUT_POINTS);
		    float bounds[4];
		    img_bounds(img, bounds);
		    float l = img->pos.x + bounds[0], rt = img->pos.x + bounds[2];
		    float t = img->pos.y + bounds[1], b  = img->pos.y + bounds[3];
		    ng_point_t m = state->settings.SAFE_SAYLINE_MARGIN;

		    if (m.x <= l) { 
				if (!(rt <= scr.x - m.x)) {
					off.x = scr.x - rt - m.x; 
				}
			}
		    else {
				off.x = m.x - l;
			}
		    if (m.y <= t) { 
				if (!(b  <= scr.y - m.y)) {
					off.y = scr.y - b  - m.y; 
				}
			}
		    else {
				off.y = m.y - t;
			}
		}

        backend_push_matrix();
        backend_translate(off.x, off.y, 0);
        gfx_draw_image(img, (ng_point_t){0, 0}, 0, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
        backend_pop_matrix();
    }
    backend_pop_matrix();
}

static void scene_render(void) {
	ng_point_t screen_size;
	scene_screen_size(&screen_size, LAYOUT_POINTS);

	backend_projection();
	backend_identity();

	float view_w = screen_size.x;
	float view_h = screen_size.y;
	backend_ortho(0.0f, view_w, 0.0f, view_h, -1.0f, +1.0f);

	backend_modelview();
	backend_identity();

	scene_render_room();

	scene_render_screen_entities();

	scene_render_overlays();

	backend_modelview();
	backend_identity();

	backend_layer(-1);

	if (state->scene.room && state->debug.show_path) {
		room_debug_draw(state->scene.room);
	}

	if(state->save.pending != 1) {
		scene_render_images(-1);
		scene_render_saylines();
		scene_render_images(1);

		float dw = backend_window_widthf();
		float dh = backend_window_heightf();
		backend_viewport(0, 0, dw, dh, true);

		backend_projection();
		backend_identity();
		backend_ortho(0.0f, dw, dh, 0.0f, -1.0f, +1.0f);

		backend_modelview();
		backend_identity();

		if(state->scene.master_fade_color_motor.enabled) {
			gfx_draw_fill_rect(0, 0, dw, dh, state->scene.master_fade_color_motor.color_value);
		}

		if(state->scene.overlay_flash_color_motor.enabled) {
			gfx_draw_fill_rect(0, 0, dw, dh, state->scene.overlay_flash_color_motor.color_value);
		}

		if (state->game.input_state & NG_INPUT_CURSOR) {
			ng_point_t p = scene_screen_to_window(state->cursor.pos, true);

			backend_translate(p.x, p.y, 0);
			gfx_draw_sprite(state->cursor.image, (color_t){1.0f, 1.0f, 1.0f, 1.0f});
		}
	}
}

#define POSTPROCESS_COLUMNS 80
#define POSTPROCESS_ROWS 45

static void scene_render_postprocess(void) {
	ng_point_t screen_size;
	scene_screen_size(&screen_size, LAYOUT_POINTS);
	if (screen_size.x <= 0.0f || screen_size.y <= 0.0f)
		return;
	backend_texture_t source = backend_render_texture();
	if (!backend_texture_valid(source))
		return;

	ng_rect_t frame;
	scene_screen_frame(&frame, LAYOUT_PIXELS);
	backend_layer(-2);
	backend_viewport(frame.x1, frame.y1, rect_width(frame), rect_height(frame), true);
	backend_projection();
	backend_identity();
	backend_ortho(0.0f, screen_size.x, 0.0f, screen_size.y, -1.0f, 1.0f);
	backend_modelview();
	backend_identity();
	backend_enable_texture();
	backend_texture_bind(source);

	const int columns = POSTPROCESS_COLUMNS;
	const int rows = POSTPROCESS_ROWS;
	const float pi = 3.14159265359f;

	float wave_x[POSTPROCESS_COLUMNS + 1];
	float wave_y[POSTPROCESS_ROWS + 1];
	for (int column = 0; column <= columns; column++) {
		float u = (float)column / (float)columns;
		float clip_x = 2.0f * u - 1.0f;
		wave_x[column] = state->scene.distortion.enabled
							 ? state->scene.distortion.amplitude.x *
								   sinf(pi * state->scene.distortion.frequency.x * clip_x + state->scene.distortion.time.x)
							 : 0.0f;
	}
	for (int row = 0; row <= rows; row++) {
		float v = 1.0f - (float)row / (float)rows;
		float clip_y = 2.0f * v - 1.0f;
		wave_y[row] = state->scene.distortion.enabled
						  ? state->scene.distortion.amplitude.y *
								sinf(pi * state->scene.distortion.frequency.y * clip_y + state->scene.distortion.time.y)
						  : 0.0f;
	}

	backend_begin_quads();
	for (int row = 0; row < rows; row++) {
		float y0 = screen_size.y * (float)row / (float)rows;
		float y1 = screen_size.y * (float)(row + 1) / (float)rows;
		for (int column = 0; column < columns; column++) {
			float x0 = screen_size.x * (float)column / (float)columns;
			float x1 = screen_size.x * (float)(column + 1) / (float)columns;
			float px[4] = {x0, x1, x1, x0};
			float py[4] = {y0, y0, y1, y1};
			float wx[4] = {wave_x[column], wave_x[column + 1], wave_x[column + 1], wave_x[column]};
			float wy[4] = {wave_y[row], wave_y[row], wave_y[row + 1], wave_y[row + 1]};
			float u[4], v[4];

			for (int i = 0; i < 4; i++) {
				u[i] = px[i] / screen_size.x;
				v[i] = 1.0f - py[i] / screen_size.y;

				if (state->scene.distortion.enabled) {
					// Same as the original shader: the sine wave is evaluated per vertex in clip space,
					// and the resulting offset is scaled by `amount` pixels.
					u[i] += state->scene.distortion.amount * wx[i] / screen_size.x;
					v[i] += state->scene.distortion.amount * wy[i] / screen_size.y;
				}
				u[i] = NG_CLAMP(u[i], 0.0f, 1.0f);
				v[i] = NG_CLAMP(v[i], 0.0f, 1.0f);
			}

			for (int i = 0; i < 4; i++)
				backend_vertex2f_uv2f_color4f(px[i], py[i], u[i], v[i], 1.0f, 1.0f, 1.0f, 1.0f);
		}
	}
	backend_end();
	backend_layer(0);
}

static void scene_img_push_pop_frozen(int32_t delta) {
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		ng_game_image_t *child = state->gfx.images.data[i];
		child->frozen += delta;
	}
}

static void scene_update_images(void) {
	for (uint32_t i = 0; i < ng_shlenu(state->cache.images);) {
		ng_image_entry_t *entry = &state->cache.images[i];
		ng_string_t name = entry->key;
		float age = state->game.game_time - entry->value.access_time;
		if (age > 6) {
			backend_texture_destroy(entry->value.texture);
			state->cache.texture_gen++;
			ng_shdel(state->cache.images, name);
			free(name.data);
			continue;
		}
		i++;
	}
}

static void scene_poll_controller(ng_point_t left_stick, ng_point_t right_stick) {
	/* Original: skip when input_mode bit 26 is set. */
	if ((state->scene.input_mode >> 26) & 1)
		return;

	bool left_nonzero = (left_stick.x != 0.0f || left_stick.y != 0.0f);
	bool right_nonzero = (right_stick.x != 0.0f || right_stick.y != 0.0f);
	bool controller_ui = ((state->scene.input_mode >> 24) & 1) != 0;

	if (left_nonzero || (controller_ui && state->input.controller_left_nonzero)) {
		if (!controller_ui) {
			state->cursor.pos.x += left_stick.x * state->settings.CONTROLLER_SPEED.x;
			state->cursor.pos.y += left_stick.y * state->settings.CONTROLLER_SPEED.y;
			ng_point_t screen_size;
			scene_screen_size(&screen_size, LAYOUT_POINTS);
			state->cursor.pos.x = NG_CLAMP(state->cursor.pos.x, 0.0f, screen_size.x);
			state->cursor.pos.y = NG_CLAMP(state->cursor.pos.y, 0.0f, screen_size.y);
			/* Equivalent of the original vtable[0x57] cursor refresh. */
			ng_point_t ip = {(float)(int)state->cursor.pos.x, (float)(int)state->cursor.pos.y};
			int hit = (state->game.input_state & NG_INPUT_BUTTONS) ? app_update_button_hover() : 0;
			if (hit || (state->game.input_state & 0x11))
				vm_call_root_func(NG_STRING("_receiveMouseMoved"), ng_point(ip.x, ip.y));
			if (!hit)
				app_update_hover();
		} else {
			vm_call_root_func(NG_STRING("_receiveControllerPos"),
							  ng_integer(1), ng_point(left_stick.x, left_stick.y));
		}
		state->input.controller_left_nonzero = 1;
	} else if (controller_ui && state->input.controller_left_nonzero) {
		vm_call_root_func(NG_STRING("_receiveControllerPos"), ng_integer(1), ng_point(0.0f, 0.0f));
		state->input.controller_left_nonzero = 0;
	}

	if (right_nonzero || (controller_ui && state->input.controller_right_nonzero)) {
		if (controller_ui)
			vm_call_root_func(NG_STRING("_receiveControllerPos"),
							  ng_integer(2), ng_point(right_stick.x, right_stick.y));
		state->input.controller_right_nonzero = 1;
	} else if (controller_ui && state->input.controller_right_nonzero) {
		vm_call_root_func(NG_STRING("_receiveControllerPos"), ng_integer(2), ng_point(0.0f, 0.0f));
		state->input.controller_right_nonzero = 0;
	}
}

static void scene_update(float elapsed_s) {
	achievements_flush();
	ng_motor_update(&state->room_fade_color_motor, elapsed_s);
	ng_motor_update(&state->scene.master_fade_color_motor, elapsed_s);
	ng_motor_update(&state->scene.overlay_flash_color_motor, elapsed_s);
	scene_update_lightning(elapsed_s);
	scene_update_quick_message(elapsed_s);
	ng_motor_update(&state->scene.motor, elapsed_s);
	deform_update_time(elapsed_s);
	state->scene.distortion.time.x += state->scene.distortion.speed.x * elapsed_s;
	state->scene.distortion.time.y += state->scene.distortion.speed.y * elapsed_s;
	scene_update_images();

	if (state->scene.input_on_delay > 0) {
		state->scene.input_on_delay--;

		if (state->scene.input_on_delay <= 0) {
			state->scene.input_on_delay = 0;
			vm_call_root_func(NG_STRING("_receiveInputStateChange"), ng_integer(state->game.input_state));

			printf("Input Delayed: OFF\n");
		}
	}

	if (!state->scene.drag_button_id
		&& state->scene.touchbegan_time != 0
		&& state->game.game_time > state->scene.touchbegan_time + 0.5f) {
		vm_call_root_func(NG_STRING("_receiveClickedDragAt"), ng_point((float)(int)state->cursor.pos.x, (float)(int)state->cursor.pos.y));
	}

	if (state->dialog.yack_started && !state->dialog.pause_yack) {
		if (!state->dialog.is_done)
			dlg_update();
		else
			scene_end_yack();
	}

	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		if (!state->gfx.images.data[i]->deleted && !state->gfx.images.data[i]->frozen) {
			ng_game_image_t *img = state->gfx.images.data[i];
			img_update(img, elapsed_s);
		}
	}
	for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
		entity_t *entity = state->scene.screen_entities[i];
		if (!entity)
			continue;

		entity_update(entity, elapsed_s);
	}
}

static ng_point_t screen_to_room(ng_point_t pos, uint32_t options) {
	if (!state->scene.room) {
		return (ng_point_t){0, 0};
	}

	float m[16], inv[16];
	camera_matrix(m, options);
	camera_matrix_affine_inverse(m, inv);

	float room_x = pos.x * inv[0] + pos.y * inv[4] + inv[12];
	float room_y = pos.x * inv[1] + pos.y * inv[5] + inv[13];

	if (options & CAM_OPT_CLAMP) {
		room_x = NG_CLAMP(room_x, 0.0f, state->scene.room->room_source_size.x);
		room_y = NG_CLAMP(room_y, 0.0f, state->scene.room->room_source_size.y);
	}

	return (ng_point_t){room_x, room_y};
}

ng_point_t room_to_screen(ng_point_t pos, uint32_t options) {
	if (!state->scene.room) {
		return (ng_point_t){0, 0};
	}

	float camera_mat[16];
	camera_matrix(camera_mat, options);

	float screen_x = pos.x * camera_mat[0] + pos.y * camera_mat[4] + camera_mat[12];
	float screen_y = pos.x * camera_mat[1] + pos.y * camera_mat[5] + camera_mat[13];

	if (options & CAM_OPT_CLAMP) {
		ng_point_t screen_size;
		scene_screen_size(&screen_size, LAYOUT_POINTS);

		screen_x = NG_CLAMP(screen_x, 0.0f, screen_size.x);
		screen_y = NG_CLAMP(screen_y, 0.0f, screen_size.y);
	}

	return (ng_point_t){screen_x, screen_y};
}

static uint8_t quad_contains_point(ng_quad_t *quad, ng_point_t point, float tolerance) {
	ng_point_t p1 = quad->p1;
	ng_point_t p2 = quad->p2;
	ng_point_t p3 = quad->p3;
	ng_point_t p4 = quad->p4;

	float min_x = NG_MIN(NG_MIN(p1.x, p2.x), NG_MIN(p3.x, p4.x)) - tolerance;
	float max_x = NG_MAX(NG_MAX(p1.x, p2.x), NG_MAX(p3.x, p4.x)) + tolerance;
	float min_y = NG_MIN(NG_MIN(p1.y, p2.y), NG_MIN(p3.y, p4.y)) - tolerance;
	float max_y = NG_MAX(NG_MAX(p1.y, p2.y), NG_MAX(p3.y, p4.y)) + tolerance;

	return (point.x >= min_x && point.x <= max_x && point.y >= min_y && point.y <= max_y);
}

static entity_t *find_object_at(ng_point_t room_pos) {
	ng_room_t *room = state->scene.room;
	int zsort = INT_MAX;
	entity_t *result = 0;
	if (!room)
		return 0;
	for (uint32_t i = 0; i < room->entities.count; i++) {
		entity_t *e = room->entities.data[i];
		if (e->deleted || e->hidden || e->untouchable || e->type != ENTITY_TYPE_OBJECT)
			continue;

		ng_quad_t hotspotQuad;
		entity_hotspot(e, &hotspotQuad);

		if (e->layer != 0) {
			ng_point_t centerOffset = (ng_point_t){
				state->scene.camera_position.x - (state->scene.room->room_source_size.x * 0.5f),
				state->scene.camera_position.y - (state->scene.room->room_source_size.y * 0.5f)};

			ng_point_t parallaxFactor = (ng_point_t){
				state->scene.room->layer_parallax[5 + e->layer].x - 1.0f,
				state->scene.room->layer_parallax[5 + e->layer].y - 1.0f};

			ng_point_t layerOffset = (ng_point_t){
				-centerOffset.x * parallaxFactor.x,
				-centerOffset.y * parallaxFactor.y};

			hotspotQuad.p1.x += layerOffset.x;
			hotspotQuad.p1.y += layerOffset.y;
			hotspotQuad.p2.x += layerOffset.x;
			hotspotQuad.p2.y += layerOffset.y;
			hotspotQuad.p3.x += layerOffset.x;
			hotspotQuad.p3.y += layerOffset.y;
			hotspotQuad.p4.x += layerOffset.x;
			hotspotQuad.p4.y += layerOffset.y;
		}

		if (quad_contains_point(&hotspotQuad, room_pos, 0)) {
			if (e->zsort < zsort) {
				result = e;
				zsort = e->zsort;
			}
		}
	}
	return result;
}

static void scene_set_actor(entity_t *e) {
	if (state->scene.actor == e)
		return;
	state->scene.actor = e;
	vm_call_root_func(NG_STRING("_selectedActorChanged"), e ? e->table : ng_null());
}

static bool btn_active(ng_button_t *b) {
	ng_game_image_t *i = b->img;
	if (!i || i->hidden || i->untouchable || i->frozen)
		return false;
	for (ng_game_image_t *p = b->parent; p; p = p->parent)
		if (p->hidden || p->untouchable || p->frozen)
			return false;
	return true;
}

static ng_button_t *scene_find_button_with_uid(ng_value_t id) {
	for (uint32_t i = 0; i < state->scene.buttons.count; i++) {
		ng_button_t *btn = state->scene.buttons.data[i];
		if (!btn->deleted && ng_equals(btn->id, id))
			return btn;
	}
	return 0;
}

static ng_button_t *scene_find_button_at(ng_point_t pos, float epsilon) {
	int zsort = INT_MIN;
	ng_button_t *hover_button = 0;
	for (uint32_t i = 0; i < state->scene.buttons.count; i++) {
		ng_button_t *btn = state->scene.buttons.data[i];
		if (btn->deleted || !btn_active(btn))
			continue;
		uint8_t is_hover = button_hit_test(btn, pos, epsilon);
		if (is_hover && btn->zsort >= zsort) {
			hover_button = btn;
			zsort = btn->zsort;
		}
	}
	return hover_button;
}

static ng_game_image_t *scene_find_image_at(ng_point_t pos) {
	int zsort = INT_MIN;
	ng_game_image_t *hover_image = 0;
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		ng_game_image_t *img = state->gfx.images.data[i];
		if (img->deleted)
			continue;
		uint8_t is_hover = image_hit_test(img, pos);
		if (is_hover && img->sort >= zsort) {
			hover_image = img;
			zsort = img->sort;
		}
	}
	return hover_image;
}

static void scene_skip_cutscene(void) {
	NG_ASSERT(state->game.cutscene_id && !state->game.doing_override && state->game.cutscene_override_code.type != NGNull);
	state->game.doing_override = 1;
	vm_call_root_func(NG_STRING("_overrideCutscene"), ng_integer(1));
	dink_thread_t *cutscene_thread = vm_get_thread(state->game.cutscene_id);
	if (cutscene_thread) {
		cutscene_thread->dying = 1;
	}

	uint32_t tid = vm_start_thread(ng_func(state->game.cutscene_override_code));
	if (!tid) {
		vm_thread_ended(state->game.cutscene_id);
	}
	state->game.cutscene_id = tid;
}

static void scene_fade_color_to(color_t color, float duration) {
	state->room_fade_color_motor.enabled = false;

	if (duration == 0.0f) {
		state->room_fade_color_motor.color_value = color;
		return;
	}

	ng_motor_from_to_color(&state->room_fade_color_motor, state->room_fade_color_motor.color_value, color, duration, NG_MOTOR_EASING_LINEAR);
}

static void scene_render_overlays(void) {
	backend_projection();
	backend_identity();
	backend_ortho(0.0f, state->scene.virtual_screen_size.x, 0.0f, state->scene.virtual_screen_size.y, -1.0f, +1.0f);

	backend_modelview();
	backend_identity();

	backend_layer(-1);

	ng_rect_t fullscreen = {0.0f, 0.0f, state->scene.virtual_screen_size.x, state->scene.virtual_screen_size.y};
	if (state->scene.room_overlay_color.a != 0.0f) {
	    gfx_draw_fill_rect(fullscreen.x1, fullscreen.y1, rect_width(fullscreen), rect_height(fullscreen), state->scene.room_overlay_color);
	}

	// if (state->overlay_flash_color.a != 0.0f) {
	//     gfx_draw_fill_rect(fullscreen.x1, fullscreen.y1, rect_width(fullscreen), rect_height(fullscreen), state->overlay_flash_color);
	// }

	if (state->room_fade_color_motor.color_value.a != 0.0f) {
		gfx_draw_fill_rect(fullscreen.x1, fullscreen.y1, rect_width(fullscreen), rect_height(fullscreen), state->room_fade_color_motor.color_value);
	}

	scene_render_lightning();
}

static void scene_event_triggered(entity_t *actor, ng_string_t event_name) {
	if (event_name.size == 0) {
		return;
	}

	// printf("Event triggered: %.*s\n", (int)event_name.size, event_name.data);

	static const char *const prefixes[] = {"front/", "back/", "right/", "left/"};
	for (uint32_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i) {
		const char *prefix = prefixes[i];
		size_t len = strlen(prefix);
		if (str_starts_with(event_name, NG_STRING(prefix))) {
			event_name = (ng_string_t){event_name.data + len, event_name.size - len};
			break;
		}
	}

	for (uint32_t i = 0; i < state->vm.threads.count; i++) {
		dink_thread_t *thread = &state->vm.threads.data[i];
		if (thread->state != THREAD_PAUSED || thread->break_kind != BK_UNTIL_EVENT)
			continue;
		if (thread->break_object2.type != NGNull && vm_entity_from_value(thread->break_object2) != actor)
			continue;

		ng_string_t break_event_name = ng_str(thread->break_object);
		if (str_equals(event_name, break_event_name)) {
			thread->break_time = 0.0f;
		}
	}
}

static void scene_check_events(void) {
	for (uint32_t i = 0; i < state->entities.count; i++) {
		entity_t *e = &state->entities.data[i];
		if (!e->spine || !e->sprite || e->sprite->type != IMG_SPINE)
			continue;
		for (size_t j = 0; j < e->sprite->spine.cur_triggered_event_index; j++) {
			ng_spine_triggered_event_info_t *event = &e->sprite->spine.triggered_events[j];
			scene_event_triggered(e, (ng_string_t){(uint8_t *)event->name.cstr, event->name.len});
			vm_call_root_func(NG_STRING("_triggerEvent"), e->table, ng_string(state->arena, (uint8_t *)event->name.cstr, event->name.len));
		}
		spine_rewind_triggered_events(&e->sprite->spine);
	}
}

static uint8_t scene_is_camera_moving(void) {
	if (state->scene.camera_base_zoom_dest != state->scene.camera_base_zoom) {
		return 1;
	}

	float diff_x = fabsf(state->scene.camera_position.x - state->scene.camera_pos_dest.x);
	if (diff_x > 5.0f) {
		return 1;
	}

	float diff_y = fabsf(state->scene.camera_position.y - state->scene.camera_pos_dest.y);
	if (diff_y > 5.0f) {
		return 1;
	}

	if (state->scene.camera_move_motor.enabled || state->scene.camera_zoom_motor.enabled) {
		return 1;
	}

	return 0;
}

static void _scene_remove_entity(entity_t *e) {
	for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
		entity_t *se = state->scene.screen_entities[i];
		if (se == e) {
			ng_swap(entity_t *, state->scene.screen_entities[i], state->scene.screen_entities[state->scene.screen_entities_count - 1]);
			state->scene.screen_entities_count--;
			return;
		}
	}
}

static void scene_add_entity(entity_t *e) {
	if (!e)
		return;

	entity_create_sprite(e);
	_scene_remove_entity(e);
	if (state->scene.screen_entities_count >= MAX_SCREEN_ENTITIES_COUNT) {
		fprintf(stderr, "Too many screen entities\n");
		return;
	}
	state->scene.screen_entities[state->scene.screen_entities_count++] = e;
	e->screen_space = 1;
}

static void scene_remove(entity_t *e) {
	_scene_remove_entity(e);
	e->screen_space = 0;
}

static void scene_camera_follow_actor(entity_t *actor, bool instant) {
	if (!actor)
		return;

	if (!state->scene.room) {
		return;
	}

	state->scene.camera_move_motor.enabled = 0;
	state->scene.camera_following_actor = actor;

	if (instant) {
		ng_point_t actor_pos;
		entity_room_position(actor, &actor_pos);
		ng_point_t clamped_pos;
		clamp_camera(&clamped_pos, actor_pos);

		state->scene.camera_pos_dest = clamped_pos;
		state->scene.camera_position = clamped_pos;

		state->scene.snap_camera = 1;
	}

	camera_update(0);
}

static void scene_camera_user_zoom(float zoom) {
	state->scene.camera_zoom_motor.float_value = zoom;
	state->scene.camera_zoom_motor.enabled = 0;
	state->scene.snap_camera = 1;
}

static void scene_master_fade_color_to(color_t color, float duration) {
	ng_motor_from_to_color(&state->scene.master_fade_color_motor, state->scene.master_fade_color_motor.color_value, color, duration, NG_MOTOR_EASING_LINEAR);
}

static void scene_enter_room(uint32_t room_id, uint32_t object_id) {
	// if (state->scene.autofade) {
	//     color_t opaque_white = (color_t){ 1.0f, 1.0f, 1.0f, 1.0f };
	//     GGBaseApp_setFadeColor(&opaque_white);
	// }

	// NGRelease(state->hover_entity);
	state->hover_entity = NULL;
	state->ignore_next_click_time = 0.5f;

	ng_room_t *target_room = room_by_id(room_id);
	if (!target_room) {
		NG_ASSERT(0 && "Can't find room");
		return;
	}

	if (state->scene.room) {
		room_exit(state->arena, state->scene.room);
	}

	if (state->scene.actor) {
		entity_reset_animation(state->scene.actor);
	}
	state->scene.distortion.enabled = false;

	state->scene.camera_zoom_speed = state->scene.camera_default_zoom_speed;
	state->scene.camera_base_zoom = 1.0f;
	state->scene.camera_base_zoom_dest = 1.0f;
	state->scene.camera_follow_offset.x = 0.0f;
	state->scene.camera_follow_offset.y = 0.0f;
	scene_camera_user_zoom(1.0f);

	// GGRelease(state->scene.camera_move_motor);
	state->scene.camera_move_motor.enabled = false;

	// GGRelease(state->scene.camera_rotate_motor);
	state->scene.camera_rotate_motor.enabled = false;

	// GGRelease(state->scene.camera_zoom_motor);
	state->scene.camera_zoom_motor.enabled = false;

	// GGRelease(state->scene.camera_offset_motor);
	state->scene.camera_offset_motor.enabled = false;

	state->scene.ship_motion = 0;

	state->scene.camera_rotate_offset_value.x = 0.0f;
	state->scene.camera_rotate_offset_value.y = 0.0f;
	state->scene.camera_offset_value.x = 0.0f;
	state->scene.camera_offset_value.y = 0.0f;

	// TODO: Dinky_Stdlib_stopMotor(0xFFFFFFFF); // Stop all global motors

	state->scene.room = target_room;
	ng_rect_t bounds = target_room->camera_bounds;
	ng_point_t initial_cam_pos = {
		.x = (bounds.x1 + bounds.x2) * 0.5f,
		.y = (bounds.y1 + bounds.y2) * 0.5f};
	camera_at(initial_cam_pos);

	int32_t initial_set_camera_id = state->scene.set_camera;
	room_enter(state->arena, target_room);

	entity_t *focus_object = vm_get_entity_by_id(object_id);
	state->scene.snap_camera = true;

	if (focus_object) {
		if (state->scene.set_camera == initial_set_camera_id) {
			ng_quad_t dummy_quad;
			ng_quad_t *hotspot_quad = entity_hotspot(focus_object, &dummy_quad);

			ng_point_t target_pos = {
				.x = (hotspot_quad->p1.x + hotspot_quad->p2.x + hotspot_quad->p3.x + hotspot_quad->p4.x) * 0.25f,
				.y = (hotspot_quad->p1.y + hotspot_quad->p2.y + hotspot_quad->p3.y + hotspot_quad->p4.y) * 0.25f};

			ng_point_t clamped_pos;
			clamp_camera(&clamped_pos, target_pos);

			state->scene.camera_pos_dest = clamped_pos;
			state->scene.camera_position = clamped_pos;
		}

		camera_update(0);
	}

	// TODO: int32_t expired_actor_count = entity_expire_actors();
	// static int CACHE_KEEP_GENERATIONS = 3;
	// int32_t keep_generations = state->settings.CACHE_KEEP_GENERATIONS;
	// float keep_time = state->settings.CACHE_KEEP_TIME;

	// TODO:
	// if (keep_generations > 0 || (keep_time > (float)expired_actor_count)) {
	//     GGCache_expire(cache, keep_generations, (double)keep_time * 60.0);
	// }

	state->scene.skip_render = true;
	state->scene.entered_room = true;

	if (!state->scene.master_fade_color_motor.enabled && state->scene.autofade) {
		color_t black = { 0.0f, 0.0f, 0.0f, 1.0f };
		state->scene.master_fade_color_motor.color_value = black;

		color_t transparent_overlay = {0.0f, 0.0f, 0.0f, 0.0f};
		scene_master_fade_color_to(transparent_overlay, 1.0f);
	}
}

static void scene_kill_cutscene(void) {
	state->game.cutscene_id = 0;
    state->game.cutscene_override_code = ng_null();
    state->game.doing_override = 0;
}

static void scene_remove_all_screen_entities(void) {
	for (uint32_t i = 0; i < state->scene.screen_entities_count; i++) {
		entity_delete_all_attachments(state->scene.screen_entities[i]);
		state->scene.screen_entities[i] = NULL;
	}
	state->scene.screen_entities_count = 0;
}

static void scene_preload(void) {
	scene_end_yack();

	if (state->game.cutscene_id)
		scene_kill_cutscene();

	state->scene.turbo = 1.0f;
	state->scene.turbo_silent = 1.0f;
	camera_shake(-1.0f, 4.0f);
	audio_stop_all_sounds((ng_string_t){0, 0}, 0);
	audio_update();
	vm_stop_all_threads();
	state->scene.buttons.count = 0;
	for (uint32_t i = 0; i < state->gfx.images.count; i++) {
		if (state->gfx.images.data[i]->pooled)
			game_image_release(state->gfx.images.data[i]);
	}
	state->gfx.images.count = 0;
	state->scene.debug_quick_message = NULL;
	state->scene.debug_quick_message_m1.enabled = 0;
	state->scene.debug_quick_message_m2.enabled = 0;
	state->scene.debug_quick_message_fading = 0;
	scene_remove_all_screen_entities();
	color_t to_color = {0};
	scene_fade_color_to(to_color, 0);
	state->scene.autofade = 1;
	state->scene.camera_trama = 0.0f;
	state->scene.last_click_time = 0.0f;
	scene_input_state(0xf);
	{
		float amplitudes[] = {0.0f, 1.0f};
		backend_joystick_vibrate(0xf, 0.0f, amplitudes, 2);
	}
}

static void scene_on_layout_changed(void) {
	if (!state->vm.booted) {
		return;
	}

	ng_point_t screen_size;
	scene_screen_size(&screen_size, LAYOUT_POINTS);

	int32_t width = (int32_t)screen_size.x;
	int32_t height = (int32_t)screen_size.y;
	int32_t center_x = width / 2;
	int32_t center_y = height / 2;

	ng_value_t root_table = state->vm.root_table;
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_LEFT"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_RIGHT"), ng_integer(width));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_TOP"), ng_integer(height));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_BOTTOM"), ng_integer(0));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_WIDTH"), ng_integer(width));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_HEIGHT"), ng_integer(height));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_CENTER_X"), ng_integer(center_x));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_CENTER_Y"), ng_integer(center_y));
	ng_dict_set(state->arena, ng_dict(root_table), NG_STRING("SCREEN_CENTER"), ng_point((float)center_x, (float)center_y));

	vm_call_root_func(NG_STRING("receiveAppLayoutDidChange"), 0);
}

static void scene_set_layout(ng_point_t window_size, ng_rect_t margins, ng_point_t reference_screen_size) {
	state->scene.window_margins = margins;
	state->scene.window_size = window_size;
	state->scene.reference_screen_size = reference_screen_size;

	float usable_w = window_size.x - margins.x1 - margins.x2;
	float usable_h = window_size.y - margins.y1 - margins.y2;

	float safe_w = ceilf(state->scene.safe_area_size * usable_w);
	float safe_h = ceilf(state->scene.safe_area_size * usable_h);
	float safe_x = floorf((usable_w - safe_w) * 0.5f + state->scene.safe_area_offset.x * usable_w);
	float safe_y = floorf((usable_h - safe_h) * 0.5f + state->scene.safe_area_offset.y * usable_h);

	float target_aspect;
	if (state->scene.emulated_screen_size.x > 0.f && state->scene.emulated_screen_size.y > 0.f) {
		target_aspect = state->scene.emulated_screen_size.x / state->scene.emulated_screen_size.y;
	} else if (state->scene.emulated_aspect_ratio > 0.f) {
		target_aspect = state->scene.emulated_aspect_ratio;
	} else {
		target_aspect = usable_w / usable_h;
	}
	float clamped_aspect = target_aspect;
	if (clamped_aspect < state->scene.min_aspect_ratio)
		clamped_aspect = state->scene.min_aspect_ratio;
	else if (clamped_aspect > state->scene.max_aspect_ratio)
		clamped_aspect = state->scene.max_aspect_ratio;

	ng_point_t virtual_size = reference_screen_size;
	if ((reference_screen_size.x / reference_screen_size.y) < clamped_aspect) {
		virtual_size.x = ceilf(reference_screen_size.y * clamped_aspect);
	} else {
		virtual_size.y = ceilf(virtual_size.x / clamped_aspect);
	}
	state->scene.virtual_screen_size = virtual_size;

	float safe_origin_x = margins.x1 + safe_x;
	float safe_origin_y = margins.y1 + safe_y;
	float virtual_aspect = virtual_size.x / virtual_size.y;

	if (usable_w / usable_h <= virtual_aspect) {
		float bar = (safe_h - safe_w / virtual_aspect) * 0.5f;
		state->scene.screen_frame.x1 = safe_origin_x;
		state->scene.screen_frame.y1 = ceilf(bar) + safe_origin_y;
		state->scene.screen_frame.x2 = safe_origin_x + safe_w - margins.x2;
		state->scene.screen_frame.y2 = safe_origin_y + safe_h - margins.y2 - floorf(bar);
	} else {
		float bar = (safe_w - virtual_aspect * safe_h) * 0.5f;
		state->scene.screen_frame.x1 = ceilf(bar) + safe_origin_x;
		state->scene.screen_frame.y1 = safe_origin_y;
		state->scene.screen_frame.x2 = safe_origin_x + safe_w - margins.x2 - floorf(bar);
		state->scene.screen_frame.y2 = safe_origin_y + safe_h - margins.y2;
	}

	scene_on_layout_changed();
}

ng_rect_t *scene_screen_frame(ng_rect_t *out_rect, ng_layout_units_t units) {
	if (units == LAYOUT_PIXELS) {
		out_rect->x1 = state->scene.screen_frame.x1 * state->scene.device_scale;
		out_rect->y1 = state->scene.screen_frame.y1 * state->scene.device_scale;
		out_rect->x2 = state->scene.screen_frame.x2 * state->scene.device_scale;
		out_rect->y2 = state->scene.screen_frame.y2 * state->scene.device_scale;
	} else {
		*out_rect = (ng_rect_t){
			.x1 = state->scene.screen_frame.x1,
			.y1 = state->scene.screen_frame.y1,
			.x2 = state->scene.screen_frame.x2,
			.y2 = state->scene.screen_frame.y2};
	}

	return out_rect;
}

static ng_point_t *scene_screen_size(ng_point_t *outSize, ng_layout_units_t units) {
	if (!outSize) {
		return NULL;
	}

	if (units == LAYOUT_PIXELS) {
		outSize->x = state->scene.virtual_screen_size.x * state->scene.device_scale;
		outSize->y = state->scene.virtual_screen_size.y * state->scene.device_scale;
	} else {
		outSize->x = state->scene.virtual_screen_size.x;
		outSize->y = state->scene.virtual_screen_size.y;
	}

	return outSize;
}

static ng_point_t *scene_window_size(ng_point_t *outSize, ng_layout_units_t units) {
	if (units == LAYOUT_PIXELS) {
		outSize->x = state->scene.window_size.x * state->scene.device_scale;
		outSize->y = state->scene.window_size.y * state->scene.device_scale;
	} else {
		*outSize = state->scene.window_size;
	}

	return outSize;
}

static ng_point_t scene_screen_to_window(ng_point_t p, uint8_t invertYAxis) {
	ng_point_t windowSize;
	scene_window_size(&windowSize, LAYOUT_POINTS);

	ng_point_t screenSize;
	scene_screen_size(&screenSize, LAYOUT_POINTS);

	ng_rect_t screenFrame;
	scene_screen_frame(&screenFrame, LAYOUT_POINTS);

	float frameWidth = fabsf(screenFrame.x2 - screenFrame.x1);
	float frameHeight = fabsf(screenFrame.y2 - screenFrame.y1);

	float normalizedX = p.x / screenSize.x;
	float normalizedY = p.y / screenSize.y;

	ng_point_t out_point;
	out_point.x = screenFrame.x1 + (frameWidth * normalizedX);
	out_point.y = screenFrame.y1 + (frameHeight * normalizedY);

	if (invertYAxis) {
		out_point.y = windowSize.y - out_point.y;
	}

	return out_point;
}

static ng_point_t *scene_window_to_screen(ng_point_t *out_point, ng_point_t p, uint8_t invert_y_axis) {
	ng_point_t window_size;
	scene_window_size(&window_size, LAYOUT_POINTS);

	ng_point_t screen_size;
	scene_screen_size(&screen_size, LAYOUT_POINTS);

	ng_rect_t screen_frame;
	scene_screen_frame(&screen_frame, LAYOUT_POINTS);

	float frameWidth = fabsf(screen_frame.x2 - screen_frame.x1);
	float frameHeight = fabsf(screen_frame.y2 - screen_frame.y1);

	float inputY = invert_y_axis ? (window_size.y - p.y) : p.y;

	out_point->x = ((p.x - screen_frame.x1) / frameWidth) * screen_size.x;
	out_point->y = ((inputY - screen_frame.y1) / frameHeight) * screen_size.y;

	return out_point;
}

static ng_point_t scene_translate_touch_location(ng_point_t location) {
	ng_point_t point;
	return *scene_window_to_screen(&point, location, true);
}

static void scene_freeze_game(uint8_t freeze) {
	bool is_currently_frozen = NG_TEST_BIT(state->game.game_running_state, 3) != 0;
	if (freeze == is_currently_frozen) {
		return;
	}

	if (freeze) {
		state->game.game_running_state |= (1 << 3);
	} else {
		state->game.game_running_state &= ~(1 << 3);
	}

	vm_pause_all_threads(freeze);

	bool is_paused_or_frozen = (state->game.game_running_state & 0x788) != 0;
	app_joystick_vibrate_pause(is_paused_or_frozen);
}

static void scene_input_state(uint32_t new_state) {
	uint32_t prev_input_state = state->game.input_state;

	if ((new_state & NG_INPUT_POP) != 0) {
		if (state->game.input_states.count <= 0) {
			fprintf(stderr, "Input stack underflow\n");
			return;
		}

		state->game.input_states.count--;
		uint32_t popped_state = state->game.input_states.data[state->game.input_states.count];
		state->game.input_state = popped_state;

		// if (state->settings.DEBUG_INPUT) {
		//     printf("Pop Input: %s [%d]\n", _format_input_state(popped_state), state->game.input_states.count);
		// }

		if (prev_input_state == NG_INPUT_OFF && state->game.input_state != prev_input_state) {
			state->scene.input_on_delay = state->settings.INPUT_ON_DELAY;
			return;
		}

		vm_call_root_func(NG_STRING("_receiveInputStateChange"), ng_integer(state->game.input_state));
		return;
	}

	if ((new_state & NG_INPUT_PUSH) != 0) {
		if (state->game.input_states.count >= MAX_INPUT_STATES) {
			fprintf(stderr, "Input stack overflow\n");
		} else {
			state->game.input_states.data[state->game.input_states.count] = prev_input_state;
			state->game.input_states.count++;
		}
	} else {
		state->game.input_states.count = 0;
	}

	uint32_t extracted_state = new_state & NG_INPUT_MASK;
	state->game.input_state = extracted_state;

	if (prev_input_state == NG_INPUT_OFF && extracted_state != prev_input_state) {
		state->scene.input_on_delay = state->settings.INPUT_ON_DELAY;
	} else {
		vm_call_root_func(NG_STRING("_receiveInputStateChange"), ng_integer(extracted_state));
	}

	// if (state->settings.DEBUG_INPUT) {
	//     const char* prefix = (new_state & INPUT_PUSH) ? "Push Input" : "Input";
	//     printf("%s: %s [%d]\n", prefix, _format_input_state(state->game.input_state), state->game.input_states.data[state->game.input_states.count]);
	// }
}

static void scene_cancel_drag(void) {
	if (state->scene.drag_button_id == 0) {
		return;
	}

	ng_button_t *button = state->scene.drag_button_id;
	if (button) {
		// Trigger cancel event callback at point (0.0, 0.0)
		ng_point_t pos = (ng_point_t){0.0f, 0.0f};
		button_callback(&button->code, &button->id, 6, pos, 0); // BUTTON_ACTION_DRAG_CANCEL
	}

	// Reset active drag state
	state->scene.drag_button_id = 0;
}

static void scene_refresh_ui(int32_t refresh_flags) {
	uint8_t flags = (uint8_t)refresh_flags;

	if (state->scene.doing_refresh || (state->game.game_running_state & 1)
		|| (state->scene.input_mode & 0x5000000))
		return;

	state->scene.doing_refresh = 1;

	if (flags & 2)
		app_invalidate_button_hover(state->cursor.pos);

	if ((flags & 1) && !state->scene.input_on_delay) {
		if (state->game.input_state & NG_INPUT_MOUSE) {
			state->hover_entity = NULL;
			app_update_hover();
		}

		if (state->game.input_state & NG_INPUT_BUTTONS) {
			ng_button_t *buttons[NG_ARRAY_SIZE(state->scene.buttons.data)];
			uint32_t button_count = state->scene.buttons.count;
			if (button_count > NG_ARRAY_SIZE(buttons))
				button_count = NG_ARRAY_SIZE(buttons);
			for (uint32_t i = 0; i < button_count; i++)
				buttons[i] = state->scene.buttons.data[i];

			ng_point_t leave_pos = {0.0f, 0.0f};
			for (uint32_t i = 0; i < button_count; i++) {
				ng_button_t *button = buttons[i];
				if (button && !button->deleted)
					button_callback(&button->code, &button->id, 0 /* BUTTON_EVENT_LEAVE */, leave_pos, 0);
			}
			state->hover_button = NULL;

			app_update_button_hover();
			_update_button_drag(state->cursor.pos);
		}
	}

	if (flags & 4) {
		ng_point_t ip = {(float)(int)state->cursor.pos.x, (float)(int)state->cursor.pos.y};
		int hit = (state->game.input_state & NG_INPUT_BUTTONS) ? app_update_button_hover() : 0;
		if (hit || (state->game.input_state & 0x11))
			vm_call_root_func(NG_STRING("_receiveMouseMoved"), ng_point(ip.x, ip.y));
		if (!hit)
			app_update_hover();
	}

	state->scene.doing_refresh = 0;
}

static void scene_pause_game(uint8_t pause, uint32_t flag) {
	uint8_t is_flag_active = (state->game.game_running_state & flag) != 0;
	if (pause == is_flag_active) {
		return;
	}

	ng_value_t can_pause_ret = vm_call_root_func(NG_STRING("_receiveCanPauseGame"), 0);
	int can_pause = 1;
	if (can_pause_ret.type == NGInteger) {
		can_pause = to_int(can_pause_ret);
	}

	uint8_t is_forced_pause = (flag & 0x600) != 0;
	if (!pause || can_pause || is_forced_pause) {
		const uint32_t prev_pause_bits = state->game.game_running_state & 0x780;

		if (pause) {
			state->game.game_running_state |= flag;
		} else {
			state->game.game_running_state &= ~flag;
		}

		const uint32_t current_pause_bits = state->game.game_running_state & 0x780;
		vm_call_root_func(NG_STRING("_receivePauseGame"), ng_integer(current_pause_bits));
		if (pause) {
			if (prev_pause_bits == 0 && current_pause_bits != 0) {
				if (can_pause || is_forced_pause) {
					ng_value_t sound_ret = vm_call_root_func(NG_STRING("_receivePauseAllSounds"), ng_integer(1));
					if (!to_int(sound_ret)) {
						audio_pause_all_sounds(NG_STRING("master"), true);
					}
				}
				scene_input_state(0x4002);
			}
		} else {
			if (prev_pause_bits != 0 && current_pause_bits == 0) {
				ng_value_t sound_ret = vm_call_root_func(NG_STRING("_receivePauseAllSounds"), ng_integer(0));
				if (!to_int(sound_ret)) {
					audio_pause_all_sounds(NG_STRING("master"), false);
				}
				scene_input_state(0x8000);
			}
		}

		scene_cancel_drag();

		uint8_t is_paused_or_frozen = (state->game.game_running_state & 0x788) != 0;
		app_joystick_vibrate_pause(is_paused_or_frozen);
	}
}

static void scene_overlay_color(color_t *color) {
	state->scene.room_overlay_color_motor.enabled = 0;
	if (color != NULL) {
		state->scene.room_overlay_color = *color;
	}
}

static void scene_load_game(void) {
	color_t color = {0};
	scene_overlay_color(&color);
	scene_fade_color_to(color, 0);
	state->scene.camera_trama = 0.0f;
}

static void scene_post_load(ng_value_t dict) {
	ng_string_t actor = ng_dict_str(ng_dict(dict), NG_STRING("selectedActor"));
	int32_t savegame_unix_time = ng_dict_int_or(ng_dict(dict), NG_STRING("savegameUnixTime"), 0);

	ng_value_t dinky_table = ng_dictionary(state->arena);
	ng_dict_set(state->arena, ng_dict(dinky_table), NG_STRING("savegame_date"), ng_integer(savegame_unix_time));
	ng_dict_set(state->arena, ng_dict(dinky_table), NG_STRING("follow"), ng_string(state->arena, actor.data, actor.size));

	vm_call_root_func(NG_STRING("_receivePostLoadGame"), dinky_table);

	state->scene.last_click_time = 0.0f;
}

static void scene_end_yack(void) {
	if (!state->dialog.yack_started)
		return;
	state->dialog.yack_started = 0;
	state->dialog.deleted = 1;
	state->dialog.pause_yack = 0;
	vm_call_root_func_a(NG_STRING("_receiveEndYack"), 1, 0, 0);
}

static uint8_t scene_is_hover_active(void) {
	if (state->scene.room && !state->scene.drag_button_id && !state->scene.input_on_delay
		&& (state->game.input_state & 0x800001)) {
		if (state->scene.input_mode & 1)
			return 1;

		if (((state->scene.input_mode >> 0x17) & 1) && state->scene.touch_scanning)
			return 1;
	}
	return 0;
}

static void scene_camera_move_to(int32_t type, float time, ng_point_t to) {
	if (!state->scene.camera_zoom_motor.enabled) {
		ng_point_t clamped_to;
		clamp_camera(&clamped_to, to);
		to = clamped_to;
	}

	state->scene.camera_move_motor.enabled = 0;

	if (time == 0.0f) {
		camera_at(to);
		return;
	}

	ng_motor_from_to_point(&state->scene.camera_move_motor, state->scene.camera_position, to, time, type);
}

static void scene_set_language(ng_string_t language) {
	state->game.language = language;
	load_language_table(state->arena);
	vm_call_root_func(NG_STRING("_receiveChangeLanguage"), 0);
}

static void scene_press_to_continue(uint8_t active) {
	// TODO: Implement press to continue functionality
	fprintf(stderr, "TODO: scene_press_to_continue: %d\n", active);
}

static uint8_t scene_is_app_quit_ok(void) {
	if (!(state->game.game_running_state & 0x11) && ng_dict_has_key(ng_dict(state->vm.root_table), NG_STRING("_quitGame"))) {
		ng_value_t ret_value = vm_call_root_func(NG_STRING("_quitGame"), 0);
		int32_t iValue = to_int(ret_value);

		if (!iValue) {
			return (uint8_t)iValue;
		}
	}

	return 1;
}

static uint8_t scene_key_down(uint32_t key, uint32_t raw_flags) {
	if ((state->game.game_running_state >> 10) & 1) {
		state->scene.ignore_key_up = key;
		scene_press_to_continue(0);
		return 1;
	}

	uint32_t combined_key = key | raw_flags;
	ng_key_bindings_t *keys = &state->input.key_bindings;
	{
		// if ((state->game.game_running_state & 1) && console && ((uint16_t)combined_key == 0x1b)) {
		//     app_quit_now();
		// }

		if (combined_key == keys->QUIT) {
			if (scene_is_app_quit_ok()) {
				app_quit_now();
			}
		}

		if (combined_key == keys->FAST_QUIT) {
			exit(0);
		}

		{
			int running_state = state->game.game_running_state;
			if (!(running_state & 1)) {

				if (running_state & 0x11) {
					// if (combined_key == keys->STEP_FRAME) {
					//     state->game.game_running_state = running_state | 0x14;
					//     return 1;
					// }
				} else if ((running_state & 0x788) ||
						   (combined_key == keys->SKIP_DIALOG || combined_key == keys->SKIP_DIALOG2 || combined_key == keys->SKIP_DIALOG3)) {

					float skip_delay = state->settings.SAYLINE_SKIP_DELAY;
					if (skip_delay == 0.0f) {
						sayline_done(-1);
						return 1;
					}

					skip_delay += (float)state->sayline_time;
					if (state->game.game_time < (double)skip_delay) {
						sayline_done(-1);
						return 1;
					}
				}

				if (combined_key == keys->PAUSE_GAME && !((running_state >> 3) & 1)) {
					uint32_t pause_flag = ~((uint32_t)(running_state >> 7)) & 1;
					scene_pause_game(pause_flag, 0x80);
					return 1;
				}

				if (!(running_state & 0x780)) {
					// DinkyValue ret_val;

					// if (combined_key == keys.DEBUG_ANIM_CONTROLLER) {
					//     settings.DEBUG_ANIM_CONTROLLER = !settings.DEBUG_ANIM_CONTROLLER;
					//     DinkyValue* param1 = settings.DEBUG_ANIM_CONTROLLER ? &DinkyValue_CONST1 : &DinkyValue_CONST0;

					//     j_GGDinkyVM_callRootFunction(&ret_val, DKSTR__receiveAnimatonViewer, param1, &DinkyValue_CONSTNULL, NULL, NULL, NULL);

					//     int i_val = (int)*(uint32_t*)&ret_val.value;
					//     if (!i_val) {
					//         settings.DEBUG_ANIM_CONTROLLER = 0;
					//     }
					// }

					// if (combined_key == keys.DEBUG_SAVE) {
					//     DinkyTable* root_table = GGDinkyVM_vm ? GGDinkyVM_vm->_root_table : NULL;
					//     j_GGDinkyVM_callTableFunction(&ret_val, root_table, DKSTR__receiveSaveCheck, NULL, NULL, NULL, NULL, NULL);

					//     int save_allowed = (int)*(uint32_t*)&ret_val.value;
					//     if (save_allowed == 1 && !this->_cutscene_tid && !this->_current_yack) {
					//         j_GameScene_saveGameInSlot(this, 0, 0);
					//         return 1;
					//     }
					// }
					// else if (combined_key == keys.DEBUG_LOAD) {
					// if (combined_key == keys.DEBUG_LOAD) {
					//     DinkyTable* root_table = GGDinkyVM_vm ? GGDinkyVM_vm->_root_table : NULL;
					//     j_GGDinkyVM_callTableFunction(&ret_val, root_table, DKSTR__receiveLoadCheck, NULL, NULL, NULL, NULL, NULL);

					//     int load_allowed = (int)*(uint32_t*)&ret_val.value;
					//     if (load_allowed == 1) {
					//         j_GGDinkyVM_callTableFunction(&ret_val, root_table, DKSTR__receiveLoadUI, NULL, NULL, NULL, NULL, NULL);
					//         return 1;
					//     }
					// }
					// else
					{
						if (!((running_state & 0x11) && !((running_state >> 3) & 1)) &&
							(!state->scene.input_on_delay && (state->game.input_state & 2))) {
							if (key < NG_ARRAY_SIZE(state->input.keys_down))
								state->input.keys_down[key] = 1;
							ng_value_t ret_val = vm_call_root_func(NG_STRING("_receiveKeyDown"), ng_integer(combined_key));
							int vm_handled = ng_int(ret_val);
							if (vm_handled != 1) {
								return 0;
							}
						} else {
							return 0;
						}
					}
				}
			}
		}
	}

	return 1;
}

static uint8_t scene_key_up(int32_t key, int32_t raw_flags) {
	if (key == state->scene.ignore_key_up) {
		state->scene.ignore_key_up = 0;
		return 1;
	}

	int32_t _game_running_state = state->game.game_running_state;
	if (!(_game_running_state & 0x780) &&
		!(_game_running_state & 1) &&
		//! GGDinkyVM__breakpoint_thread &&
		!(_game_running_state & 0x11) &&
		!((state->scene.input_mode >> 0x17) & 1) &&
		!state->scene.input_on_delay &&
		(state->game.input_state & 2)) {

		if (key >= 0 && key < NG_ARRAY_SIZE(state->input.keys_down))
			state->input.keys_down[key] = 0;
		vm_call_root_func(NG_STRING("_receiveKeyUp"), ng_integer(key | raw_flags));
	}

	return 1;
}

static void scene_camera_rotate_from_to(int32_t type, float time, float from, float to) {
	if (time == 0.0f) {
		state->scene.camera_rotate_angle_value = to;
		state->scene.camera_rotate_offset_value.x = 0;
		state->scene.camera_rotate_offset_value.y = 0;
		return;
	}

	if (from == -1234567.0f) {
		from = state->scene.camera_rotate_angle_value;
	}

	state->scene.camera_rotate_angle_value = from;
	state->scene.camera_rotate_offset_value.x = 0;
	state->scene.camera_rotate_offset_value.y = 0;
	ng_motor_from_to_float(&state->scene.camera_rotate_motor, from, to, time, type);
}

static void scene_camera_offset_from_to(int32_t type, float time, ng_point_t from, ng_point_t to) {
	if (time == 0.0f) {
		state->scene.camera_offset_value = to;
		return;
	}

	if (from.x == -1234567.0f && from.y == -1234567.0f) {
		from = state->scene.camera_offset_value;
	}

	state->scene.camera_offset_value = from;
	ng_motor_from_to_point(&state->scene.camera_offset_motor, from, to, time, type);
}

static void img_offset_noise(ng_game_image_t *this, float v) {
	this->noise_value = v;
	this->noise_speed = 1.0f;
	double offset = (double)rand() / 32767.0;
	offset *= 1000.0;
	this->noise_offset = (float)offset;
}

static void scene_debug_quick_message(ng_string_t text, float time) {
	if (state->scene.debug_quick_message) {
		scene_delete_image(state->scene.debug_quick_message);
		state->scene.debug_quick_message = NULL;
	}
	state->scene.debug_quick_message_m1.enabled = 0;
	state->scene.debug_quick_message_m2.enabled = 0;
	state->scene.debug_quick_message_fading = 0;

	if (!text.size)
		return;

	if (!state->scene.debug_quick_font) {
		ng_font_t *font = font_create_mem(NG_STRING("CourierPrime-Regular.ttf"),
										  courier_prime_regular_ttf, (int)sizeof(courier_prime_regular_ttf),
										  48.0f, 1.0f);
		font->spacing = -1.0f;
		state->scene.debug_quick_font = font;
	}

	ng_game_image_t *game_image = scene_image_new();
	game_image->type = IMG_TEXT;
	game_image->text = font_text(state->arena, state->scene.debug_quick_font, text, ALIGN_CENTER);
	game_image->color = (color_t){1.0f, 0.0f, 1.0f, 0.0f};
	game_image->origin = (ng_point_t){game_image->text->bounds_w * 0.5f, game_image->text->bounds_h * 0.5f};
	ng_point_t screen_size;
	scene_screen_size(&screen_size, LAYOUT_POINTS);
	game_image->pos = (ng_point_t){screen_size.x * 0.5f, screen_size.y * 0.5f};
	scene_add(game_image);
	state->scene.debug_quick_message = game_image;

	state->scene.debug_quick_message_time = time;
	ng_motor_from_to_float(&state->scene.debug_quick_message_m1, 0.0f, 1.0f, 0.1f, NG_MOTOR_EASING_OUT);
}

static void scene_update_quick_message(float elapsed_s) {
	ng_game_image_t *image = state->scene.debug_quick_message;
	if (!image)
		return;

	if (state->scene.debug_quick_message_m1.enabled) {
		ng_motor_update(&state->scene.debug_quick_message_m1, elapsed_s);
		image->color.a = state->scene.debug_quick_message_m1.float_value;
	}

	if (!state->scene.debug_quick_message_fading) {
		state->scene.debug_quick_message_time -= elapsed_s;
		if (state->scene.debug_quick_message_time <= 0.0f) {
			state->scene.debug_quick_message_fading = 1;
			ng_motor_from_to_float(&state->scene.debug_quick_message_m2, 1.0f, 0.0f, 0.5f, NG_MOTOR_EASING_OUT);
		}
	} else {
		ng_motor_update(&state->scene.debug_quick_message_m2, elapsed_s);
		image->color.a = state->scene.debug_quick_message_m2.float_value;
		if (!state->scene.debug_quick_message_m2.enabled) {
			scene_delete_image(image);
			state->scene.debug_quick_message = NULL;
		}
	}
}

static void scene_overlay_flash_color(color_t color, float time) {
    if (time == 0.0f) {
        return;
    }

    color_t end = color;
    end.a = 0.0f;

	ng_motor_from_to_color(&state->scene.overlay_flash_color_motor, color, end, time, 1);
}

/* Envelope of a lightning flash: fast ramp up over the first 20% of the
 * duration, then a linear fade out (GameScene::overlayLightning). */
static float scene_lightning_envelope(float t) {
	return NG_CLAMP(t < 0.2f ? 5.0f * t : 1.0f - 1.25f * (t - 0.2f), 0.0f, 1.0f);
}

static double scene_lightning_noise_hash(int32_t x, const int32_t seeds[3]) {
	uint32_t h = ((uint32_t)x << 13) ^ (uint32_t)x;
	uint32_t v = h * h * (uint32_t)seeds[0] + (uint32_t)seeds[1];
	v = v * h + (uint32_t)seeds[2];
	return (double)(v & 0x7fffffffu) * 9.313225746154785e-10; /* 2^-30 */
}

/* Port of the engine's fractal value noise, used to make the flash flicker. */
static double scene_lightning_noise(double x) {
	static const int32_t seeds[6][3] = {
		{15731, 789221, 1376312589},
		{15877, 789589, 1376375047},
		{16007, 791111, 1376357573},
		{16253, 794089, 1376310119},
		{16487, 794137, 1376375443},
		{16901, 794831, 1376377889},
	};
	double result = 0.0;
	double frequency = 1.0;
	double amplitude = 1.0;
	for (int octave = 0; octave < 6; octave++) {
		const int32_t *s = seeds[octave];
		double scaled = frequency * x;
		int32_t i = (int32_t)scaled;
		double fraction = scaled - (double)i;
		double v0 = 1.0 - scene_lightning_noise_hash(i - 1, s);
		double v1 = 1.0 - scene_lightning_noise_hash(i, s);
		double v2 = 1.0 - scene_lightning_noise_hash(i + 1, s);
		double v3 = 1.0 - scene_lightning_noise_hash(i + 2, s);
		double g = 0.25 * v0 + 0.5 * v1 + 0.25 * v2;
		double h = 0.25 * v1 + 0.5 * v2 + 0.25 * v3;
		double weight = 0.5 - 0.5 * sin(fraction * M_PI);
		result += (g + (h - g) * weight) * amplitude;
		frequency *= 2.0;
		amplitude *= 0.5;
	}
	return result;
}

static float scene_lightning_flicker(void) {
	double n = scene_lightning_noise((double)(state->scene.lightning.flicker * state->game.game_time));
	return (float)(n * 0.5 + 0.5);
}

static void scene_overlay_lightning(color_t color, float intensity, float flicker, float time) {
	state->scene.overlay_lightning_motor.enabled = 0;
	state->scene.lightning.enabled = 0;

	if (time == 0.0f) {
		return;
	}

	state->scene.lightning.color = color;
	state->scene.lightning.intensity = intensity;
	state->scene.lightning.flicker = flicker;
	state->scene.lightning.enabled = 1;
	ng_motor_from_to_float(&state->scene.overlay_lightning_motor, 0.0f, 1.0f, time, NG_MOTOR_EASING_LINEAR);
}

static void scene_update_lightning(float elapsed_s) {
	ng_motor_update(&state->scene.overlay_lightning_motor, elapsed_s);
	if (!state->scene.overlay_lightning_motor.enabled) {
		state->scene.lightning.enabled = 0;
	}
}

static void scene_render_lightning(void) {
	if (!state->scene.lightning.enabled) {
		return;
	}

	float envelope = scene_lightning_envelope(state->scene.overlay_lightning_motor.float_value);
	if (envelope <= 0.0f) {
		return;
	}

	/* The original reuses the lighting post-process shader for the lightning
	 * pass, with ambient=(1,1,1,1), dynamic=(0,0,0,1), shadow=0,
	 * midtone=(1,1,1,1), highlightColor=color*envelope, highlightPower=2 and a
	 * black light map, which reduces to:
	 *   added = pow(mix(luma, color, hc.a) * hc.rgb, 2) * intensity
	 * Approximated with an average scene color (0.5) for the flat overlay. */
	color_t color = state->scene.lightning.color;
	float intensity = state->scene.lightning.intensity * (0.75f + 0.5f * scene_lightning_flicker()) * envelope;
	float k = 0.25f * intensity; /* (average mix value 0.5)^2 */

	backend_set_blend(BACKEND_BLEND_ADD);
	gfx_draw_fill_rect(0, 0, state->scene.virtual_screen_size.x, state->scene.virtual_screen_size.y,
					   (color_t){color.r * color.r * k, color.g * color.g * k, color.b * color.b * k, 1.0f});
	backend_set_blend(BACKEND_BLEND_NORMAL);
}

static void scene_camera_ship_motion(float time, ng_point_t origin, ng_point_t distance, float roll) {
	if (time == 0.0f) {
		return;
	}

	scene_camera_offset_from_to(1|0x100, time, origin, distance);
	scene_camera_rotate_from_to(1|0x100, time, -1234567.0f, roll);
	state->scene.ship_motion = 1;
}

static ng_game_image_t *image_node_new_with_images(ng_value_t images, ng_string_t sheet) {
	ng_array_t *arr = ng_arr(images);
	uint32_t n = ng_arr_count(arr);
	NG_ASSERT(n <= MAX_ANIMATION_FRAMES);

	ng_image_t *imgs[MAX_ANIMATION_FRAMES];
	for (uint32_t i = 0; i < n; i++) {
		ng_string_t name = ng_arr_str(arr, i);
		ng_image_t *img = sheet.size ? room_get_image(state->arena, sheet, name)
		                           : room_image(state->arena, name);
		if (!img) return NULL;
		imgs[i] = img;
	}

	ng_game_image_t *node = scene_image_new();
	node->type = IMG_IMAGE;
	node->image = NULL;
	node->color = (color_t){1.f, 1.f, 1.f, 1.f};

	for (uint32_t i = 0; i < n; i++) {
		ng_game_image_t *child = scene_image_new();
		child->type = IMG_IMAGE;
		child->image = imgs[i];
		child->color = (color_t){1.f, 1.f, 1.f, 1.f};
		child->child_order = i + 1;
		game_image_link_child(node, child);
		scene_add(child);
	}
	return node;
}
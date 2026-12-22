static void btn_bounds(ng_button_t *button, float *bounds) {
	float parent_x = 0.f, parent_y = 0.f, outer_scale = 1.0f;
	ng_game_image_t *p = button->parent;
	while (p) {
		parent_x += p->pos.x;
		parent_y += p->pos.y;
		outer_scale = p->scale.x ? p->scale.x : 1.0f;
		p = p->parent;
	}

	if (!button->img) {
		bounds[0] = bounds[1] = bounds[2] = bounds[3] = 0.f;
		return;
	}

	float local[4];
	img_bounds(button->img, local);

	bounds[0] = parent_x + (button->img->pos.x + local[0]) * outer_scale;
	bounds[2] = parent_x + (button->img->pos.x + local[2]) * outer_scale;
	bounds[1] = parent_y + (button->img->pos.y + local[1]) * outer_scale;
	bounds[3] = parent_y + (button->img->pos.y + local[3]) * outer_scale;
}

static uint8_t button_hit_test(ng_button_t *button, ng_point_t cursor_pos, float epsilon) {
	if (!button->img)
		return 0;
	float bounds[4] = {0.f};
	btn_bounds(button, bounds);
	float min_x = bounds[0] + button->hit_adjust.x1 - epsilon;
	float min_y = bounds[1] + button->hit_adjust.y1 - epsilon;
	float max_x = bounds[2] + button->hit_adjust.x2 + epsilon;
	float max_y = bounds[3] + button->hit_adjust.y2 + epsilon;
	if (cursor_pos.x >= min_x && cursor_pos.x <= max_x &&
		cursor_pos.y >= min_y && cursor_pos.y <= max_y) {
		return 1;
	}
	return 0;
}

static uint8_t image_hit_test(ng_game_image_t *image, ng_point_t cursor_pos) {
	if (!image || !image->image || (image->type != IMG_IMAGE && image->type != IMG_TEXT))
		return 0;
	float bounds[4] = {0.f};
	img_absolute_bounds(image, bounds);
	if (cursor_pos.x >= (bounds[0]) && cursor_pos.x <= (bounds[2]) &&
		cursor_pos.y >= (bounds[1]) && cursor_pos.y <= (bounds[3])) {
		return 1;
	}
	return 0;
}
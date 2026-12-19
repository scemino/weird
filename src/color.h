static color_t color_from_rgb(uint32_t value) {
	uint8_t b = (value & 0x000000FF);
	uint8_t g = (value & 0x0000FF00) >> 8;
	uint8_t r = (value & 0x00FF0000) >> 16;
	return (color_t){r / 255.0f, g / 255.0f, b / 255.0f, 1.0f};
}

static color_t color_from_argb(uint32_t value) {
	uint8_t b = (value & 0x000000FF);
	uint8_t g = (value & 0x0000FF00) >> 8;
	uint8_t r = (value & 0x00FF0000) >> 16;
	uint8_t a = (value & 0xFF000000) >> 24;
	return (color_t){r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f};
}

static uint32_t color_to_int(color_t color) {
	uint32_t r = NG_MIN(255, (uint32_t)(color.r * 255.f));
	uint32_t g = NG_MIN(255, (uint32_t)(color.g * 255.f));
	uint32_t b = NG_MIN(255, (uint32_t)(color.b * 255.f));
	return (r << 16) | (g << 8) | b;
}

static color_t color_from_value(ng_value_t value) {
	return color_from_rgb(ng_int(value));
}

static color_t color_a(color_t color, float alpha) {
	return (color_t){color.r, color.g, color.b, alpha};
}

static color_t color_mix(color_t c1, color_t c2) {
	return (color_t){(c1.r * c2.r), (c1.g * c2.g), (c1.b * c2.b), (c1.a * c2.a)};
}

static color_t color_blend(color_t c1, color_t c2, float t) {
	return (color_t){
		c1.r + (c2.r - c1.r) * t,
		c1.g + (c2.g - c1.g) * t,
		c1.b + (c2.b - c1.b) * t,
		c1.a + (c2.a - c1.a) * t
	};
}
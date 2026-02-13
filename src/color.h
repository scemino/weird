static color_t to_color(uint32_t value) {
  uint8_t b = (value & 0x000000FF);
  uint8_t g = (value & 0x0000FF00) >> 8;
  uint8_t r = (value & 0x00FF0000) >> 16;
  return (color_t){r / 255.0f, g / 255.0f, b / 255.0f, 1.0f};
}

static color_t to_color_v(ng_value_t* value) {
  return to_color(ng_int(value));
}

static color_t color_a(color_t color, float alpha) {
  return (color_t){color.r, color.g, color.b, alpha};
}
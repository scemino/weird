static float rect_width(ng_rect_t rect) {
    return rect.x2 - rect.x1;
}

static float rect_height(ng_rect_t rect) {
    return rect.y2 - rect.y1;
}

static uint8_t rect_contains(ng_rect_t rect, ng_point_t point) {
    return (point.x >= rect.x1 && point.x <= rect.x2 && point.y >= rect.y1 && point.y <= rect.y2);
}

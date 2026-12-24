/// @file str.h
/// @brief String parsing utilities.

#include <ctype.h>

#define NG_STR_EMPTY() (ng_string_t){0, 0}
#define NG_STRING(str) \
	(ng_string_t) { (uint8_t *)str, (uint32_t)strlen(str) }
#define NG_STR(arena, str) ng_string(arena, (const uint8_t *)str, (uint32_t)strlen(str))

typedef struct str_parse_i32_result_t {
	uint8_t success;
	int32_t value;
} str_parse_i32_result_t;

typedef struct str_parse_u32_result_t {
	uint8_t success;
	uint32_t value;
} str_parse_u32_result_t;

typedef struct str_find_result_t {
	uint8_t found;
	uint32_t index;
} str_find_result_t;

typedef struct str_parse_f32_result_t {
	uint8_t success;
	float value;
} str_parse_f32_result_t;

typedef struct str_string_result_t {
	uint8_t success;
	ng_string_t value;
	ng_string_t remainder;
} str_string_result_t;

static str_parse_i32_result_t str_parse_i32(ng_string_t s) {
	int32_t v = 0;
	int32_t sign = 1;
	uint32_t pos = 0;
	str_parse_i32_result_t result = {0};
	if (s.size == 0) {
		return result;
	}
	if (s.data[pos] == '-') {
		sign = -1;
		pos++;
	}
	while (pos < s.size && s.data[pos] >= '0' && s.data[pos] <= '9') {
		v = v * 10 + (s.data[pos] - '0');
		pos++;
	}
	if (pos != s.size) {
		return result;
	}
	result.value = sign * v;
	result.success = 1;
	return result;
}

static str_parse_u32_result_t str_parse_u32(ng_string_t s) {
	uint32_t v = 0;
	uint32_t pos = 0;
	str_parse_u32_result_t result = {0};
	while (pos < s.size && s.data[pos] >= '0' && s.data[pos] <= '9') {
		v = v * 10 + (s.data[pos] - '0');
		pos++;
	}
	if (pos != s.size) {
		return result;
	}
	result.value = v;
	result.success = 1;
	return result;
}

static str_find_result_t str_find(ng_string_t s, char c) {
	str_find_result_t result = {0};
	for (uint32_t i = 0; i < s.size; i++) {
		if (s.data[i] == c) {
			result.found = 1;
			result.index = i;
			break;
		}
	}
	return result;
}

static str_find_result_t str_findr(ng_string_t s, char c) {
	str_find_result_t result = {0};
	if (s.size == 0)
		return result;
	for (int32_t i = s.size - 1; i >= 0; i--) {
		if (s.data[i] == c) {
			result.found = 1;
			result.index = i;
			break;
		}
	}
	return result;
}

static str_find_result_t str_find_str(ng_string_t s, ng_string_t sub) {
	str_find_result_t result = {0};
	// An empty needle is treated as "not found": callers like str_replace_all rely on it.
	if (sub.size == 0 || sub.size > s.size)
		return result;
	for (uint32_t i = 0; i + sub.size <= s.size; i++) {
		uint32_t j = 0;
		while (j < sub.size && s.data[i + j] == sub.data[j]) {
			j++;
		}
		if (j == sub.size) {
			result.found = 1;
			result.index = i;
			break;
		}
	}
	return result;
}

#if 0
static uint8_t str_contains(ng_string_t s, ng_string_t sub) {
  return str_find_str(s, sub).found;
}
#endif

static uint8_t str_contains_cstr(ng_string_t s, const char *cstr) {
	return str_find_str(s, NG_STRING(cstr)).found;
}

static str_parse_f32_result_t str_parse_f32(ng_string_t s) {
	float v = 0;
	int decimal = 0;
	int sign = 1;
	uint32_t pos = 0;
	str_parse_f32_result_t result = {0};

	if (s.size == 0) {
		return result;
	}

	// sign
	if (pos < s.size && s.data[pos] == '-') {
		sign = -1;
		pos++;
	}
	if (pos < s.size && s.data[pos] == '+') {
		sign = 1;
		pos++;
	}
	while (pos < s.size && ((s.data[pos] >= '0' && s.data[pos] <= '9') || s.data[pos] == '.')) {
		if (s.data[pos] == '.') {
			decimal = 1;
			pos++;
		} else if (decimal) {
			float d = 0.1f;
			while (pos < s.size && s.data[pos] >= '0' && s.data[pos] <= '9') {
				v += (s.data[pos] - '0') * d;
				d *= 0.1f;
				pos++;
			}
			break;
		} else {
			v = v * 10 + (s.data[pos] - '0');
			pos++;
		}
	}
	if (pos == 0) {
		return result;
	}
	// exponent
	if (pos < s.size && (s.data[pos] == 'e' || s.data[pos] == 'E')) {
		pos++;
		int exp_sign = 1;
		if (pos < s.size && s.data[pos] == '-') {
			exp_sign = -1;
			pos++;
		} else if (pos < s.size && s.data[pos] == '+') {
			pos++;
		}
		uint32_t exp = 0;
		while (pos < s.size && s.data[pos] >= '0' && s.data[pos] <= '9') {
			exp = exp * 10 + (s.data[pos] - '0');
			pos++;
		}
		float exp_v = 1.0f;
		for (uint32_t i = 0; i < exp; i++) {
			exp_v *= 10.0f;
		}
		if (exp_sign == -1) {
			v /= exp_v;
		} else {
			v *= exp_v;
		}
	}
	if (pos != s.size) {
		return result;
	}
	result.value = v * sign;
	result.success = 1;
	return result;
}

static ng_string_t str_trim_start(ng_string_t s) {
	uint32_t i = 0;
	while (i < s.size && s.data[i] == ' ') {
		i++;
	}
	return (ng_string_t){s.data + i, s.size - i};
}

static uint8_t str_any(char c, ng_string_t chars) {
	for (uint32_t i = 0; i < chars.size; i++) {
		if (chars.data[i] == c) {
			return 1;
		}
	}
	return 0;
}

static ng_string_t str_trim(ng_string_t s, ng_string_t left, ng_string_t right) {
	uint32_t start = 0;
	while (start < s.size && str_any(s.data[start], left)) {
		start++;
	}
	uint32_t end = s.size;
	while (end > start && str_any(s.data[end - 1], right)) {
		end--;
	}
	return (ng_string_t){s.data + start, end - start};
}

static ng_string_t str_fill(arena_t *arena, int fill_char, uint32_t size) {
	uint8_t *data = ARENA_ALLOC_ARRAY(arena, uint8_t, size);
	for (uint32_t i = 0; i < size; i++) {
		data[i] = fill_char;
	}
	return (ng_string_t){data, size};
}

static ng_string_t str_append(arena_t *arena, ng_string_t s1, ng_string_t s2) {
	uint32_t new_size = s1.size + s2.size;
	uint8_t *data = ARENA_ALLOC_ARRAY(arena, uint8_t, new_size);
	memcpy(data, s1.data, s1.size);
	memcpy(data + s1.size, s2.data, s2.size);
	return (ng_string_t){data, new_size};
}

static int32_t str_hash(ng_string_t s) {
	int32_t v = s.size;
	int32_t r10_3 = (v | 0x100) >> 8;
	int64_t r8_2 = (int64_t)v + 0x6c53a24a53b2cb79;

	uint32_t i = 0;
	while (v >= r10_3) {
		++i;
		v -= r10_3;
		r8_2 ^= (r8_2 << 5) + (r8_2 >> 2) + (uint64_t)(int16_t)s.data[i - 1];
	}

	v = 1;

	if (r8_2)
		v = (uint32_t)r8_2;

	return v;
}

static ng_point_t str_parse_point(ng_string_t str) {
	if (!str.size)
		return (ng_point_t){0, 0};
	float x, y;
	// TODO: remove this sscanf and parse manually to avoid the overhead of sscanf
	char buf[256];
	snprintf(buf, sizeof(buf), "%.*s", (int)str.size, str.data);
	int parsed = sscanf(buf, "(%f,%f)", &x, &y);
	if (parsed != 2) {
		return (ng_point_t){0, 0};
	}
	return (ng_point_t){x, y};
}

static void str_parse_poly(ng_string_t str, ng_polygon_t *polygon) {
	polygon->count = 0;
	if (!str.size)
		return;
	uint32_t i = 0;
	while (i < str.size && polygon->count < MAX_POLYGON_POINTS) {
		float x, y;
		if (sscanf((char *)str.data + i, "(%f,%f)", &x, &y) != 2) {
			return;
		}
		polygon->points[polygon->count++] = (ng_point_t){x, y};
		const char *next = strchr((char *)str.data + i, ')');
		if (!next)
			break;
		i = (next - (char *)str.data) + 2; // skip );
	}
	NG_ASSERT(polygon->count < MAX_POLYGON_POINTS);
}

static ng_rect_t str_parse_rect(ng_string_t str) {
	if (!str.size)
		return (ng_rect_t){0, 0, 0, 0};
	float x1, y1, x2, y2;
	char buf[256];
	snprintf(buf, sizeof(buf), "%.*s", (int)str.size, str.data);
	int parsed = sscanf(buf, "((%f,%f),(%f,%f))", &x1, &y1, &x2, &y2);
	if (parsed != 4) {
		return (ng_rect_t){0, 0, 0, 0};
	}
	return (ng_rect_t){x1, y1, x2, y2};
}

static ng_quad_t str_parse_quad(ng_string_t str) {
	if (!str.size)
		return (ng_quad_t){0};
	float x1, y1, x2, y2, x3, y3, x4, y4;
	char buf[256];
	snprintf(buf, sizeof(buf), "%.*s", (int)str.size, str.data);
	int parsed = sscanf(buf, "((%f,%f),(%f,%f),(%f,%f),(%f,%f))", &x1, &y1, &x2, &y2, &x3, &y3, &x4, &y4);
	if (parsed != 8) {
		return (ng_quad_t){0};
	}
	return (ng_quad_t){{x1, y1}, {x2, y2}, {x3, y3}, {x4, y4}};
}

static color_t str_parse_color(ng_string_t str) {
	if (!str.size)
		return (color_t){0, 0, 0, 0};
	float r = 0, g = 0, b = 0, a = 1;
	char buf[256];
	snprintf(buf, sizeof(buf), "%.*s", (int)str.size, str.data);
	int parsed = sscanf(buf, "{%f,%f,%f,%f}", &r, &g, &b, &a);
	if (parsed < 3) {
		return (color_t){0, 0, 0, 0};
	}
	return (color_t){.r = r, .g = g, .b = b, .a = parsed >= 4 ? a : 1.0f};
}

static ng_string_t str_format(arena_t *arena, const char *format, ...) {
	va_list args;
	va_start(args, format);
	char buffer[1024];
	int len = vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	NG_ASSERT(len >= 0 && "String formatting error");
	// vsnprintf returns the untruncated length: never copy more than the buffer holds.
	uint32_t size = (uint32_t)NG_MIN(len, (int)sizeof(buffer) - 1);
	char *str_data = ARENA_ALLOC_ARRAY(arena, char, size);
	memcpy(str_data, buffer, size);
	return (ng_string_t){.data = (uint8_t *)str_data, .size = size};
}

static int str_cequals(ng_string_t a, const char *b) {
	if (a.size != strlen(b)) {
		return 0;
	}
	return memcmp(a.data, b, a.size) == 0;
}

static int str_equals(ng_string_t a, ng_string_t b) {
	if (a.size != b.size) {
		return 0;
	}
	return memcmp(a.data, b.data, a.size) == 0;
}

static uint8_t str_ends_with(ng_string_t s, ng_string_t suffix) {
	if (s.size < suffix.size) {
		return 0;
	}
	return memcmp(s.data + s.size - suffix.size, suffix.data, suffix.size) == 0;
}

static uint8_t str_cends_with(ng_string_t s, const char *suffix) {
	uint32_t suffix_len = strlen(suffix);
	if (s.size < suffix_len) {
		return 0;
	}
	return memcmp(s.data + s.size - suffix_len, suffix, suffix_len) == 0;
}

static ng_string_t str_substr(ng_string_t s, uint32_t offset, uint32_t len) {
	if (offset >= s.size) {
		return (ng_string_t){0, 0};
	}
	len = NG_MIN(len, s.size - offset);
	return (ng_string_t){s.data + offset, len};
}

static uint8_t str_starts_with(ng_string_t str, ng_string_t prefix) {
	if (str.size < prefix.size) {
		return 0;
	}
	return memcmp(str.data, prefix.data, prefix.size) == 0;
}

static str_string_result_t str_split_by_character(ng_string_t str, char delimiter) {
	str_string_result_t result = {0};
	for (uint32_t i = 0; i < str.size; i++) {
		if (str.data[i] == delimiter) {
			result.value = (ng_string_t){str.data, i};
			result.remainder = (ng_string_t){str.data + i + 1, str.size - (i + 1)};
			result.success = 1;
			return result;
		}
	}
	return result;
}

static fit_type_t str_parse_fit(ng_string_t layer_fit) {
	return str_cequals(layer_fit, "x") ? FIT_X : (str_cequals(layer_fit, "y") ? FIT_Y : FIT_NONE);
}

static ng_string_t str_replace_all(arena_t *arena, ng_string_t str, ng_string_t find, ng_string_t replace) {
	int count = 0;
	ng_string_t tmp = str;
	do {
		str_find_result_t res = str_find_str(tmp, find);
		if (!res.found)
			break;
		tmp.data += res.index + find.size;
		tmp.size -= res.index + find.size;
		count++;
	} while (1);

	int new_size = str.size - count * find.size + count * replace.size;
	uint8_t *data = ARENA_ALLOC_ARRAY(arena, uint8_t, new_size);
	ng_string_t s = (ng_string_t){data, new_size};
	tmp = str;
	do {
		str_find_result_t res = str_find_str(tmp, find);
		if (!res.found)
			break;
		memcpy(data, tmp.data, res.index);
		tmp.data += res.index + find.size;
		tmp.size -= res.index + find.size;
		data += res.index;
		memcpy(data, replace.data, replace.size);
		data += replace.size;
	} while (1);
	memcpy(data, tmp.data, tmp.size);
	return s;
}

static ng_string_t str_format_size(char *buf, uint32_t buf_len, uint64_t size) {
	// convert size to a human-readable string (e.g., KB, MB, etc.)
	const char *units[] = {"B", "KB", "MB", "GB"};
	float fsize = (float)size;
	int unit_index = 0;
	while (fsize >= 1024.0f && unit_index < 3) {
		fsize /= 1024.0f;
		unit_index++;
	}
	snprintf((char *)buf, buf_len, "%.2f %s", fsize, units[unit_index]);
	return (ng_string_t){.data = (uint8_t *)buf, .size = strlen((char *)buf)};
}

static ng_string_t str_copy(arena_t *arena, ng_string_t str) {
	uint8_t *data = ARENA_ALLOC_ARRAY(arena, uint8_t, str.size);
	memcpy(data, str.data, str.size);
	return (ng_string_t){data, str.size};
}

static ng_string_t str_to_lower(arena_t* arena, ng_string_t s) {
	uint8_t *data = ARENA_ALLOC_ARRAY(arena, uint8_t, s.size);
	memcpy(data, s.data, s.size);
	for (uint32_t i = 0; i < s.size; i++) {
		data[i] = tolower(data[i]);
	}
	return (ng_string_t){data, s.size};
}

static ng_string_t str_slice(ng_string_t str, uint32_t start, int32_t end) {
	if (start >= str.size) {
		return (ng_string_t){0, 0};
	}
	uint32_t size;
	if (end <= 0) {
		int64_t end_abs = (int64_t)str.size + end;
		if (end_abs <= (int64_t)start) {
			return (ng_string_t){0, 0};
		}
		size = (uint32_t)(end_abs - (int64_t)start);
	} else {
		if ((uint32_t)end <= start) {
			return (ng_string_t){0, 0};
		}
		size = (uint32_t)end - start;
	}
	if (start + size > str.size) {
		size = str.size - start;
	}
	return (ng_string_t){.data = str.data + start, .size = size};
}
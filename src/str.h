/// @file str.h
/// @brief String parsing utilities.

typedef struct str_parse_i32_result_t {
  uint8_t success;
  int32_t value;
} str_parse_i32_result_t;

static str_parse_i32_result_t str_parse_i32(ng_string_t s) {
  int32_t v = 0;
  int32_t sign = 1;
  uint32_t pos = 0;
  str_parse_i32_result_t result={0};
  if(s.data[pos]=='-') {
    sign = -1;
  }
  while (s.data[pos] >= '0' && s.data[pos] <= '9') {
    v = v * 10 + (s.data[pos] - '0');
    pos++;
  }
  if(pos != s.size) {
    return result;
  }
  result.value = sign * v;
  result.success = 1;
  return result;
}

typedef struct str_parse_u32_result_t {
  uint8_t success;
  uint32_t value;
} str_parse_u32_result_t;

static str_parse_u32_result_t str_parse_u32(ng_string_t s) {
  uint32_t v = 0;
  uint32_t pos = 0;
  str_parse_u32_result_t result={0};
  while (s.data[pos] >= '0' && s.data[pos] <= '9') {
    v = v * 10 + (s.data[pos] - '0');
    pos++;
  }
  if(pos!=s.size) {
    return result;
  }
  result.value = v;
  result.success = 1;
  return result;
}

typedef struct str_find_result_t {
  uint8_t found;
  uint32_t index;
} str_find_result_t;

static str_find_result_t str_find(ng_string_t s, char c) {
  str_find_result_t result={0};
  for (uint32_t i = 0; i < s.size; i++) {
    if(s.data[i]==c) {
      result.found = 1;
      result.index = i;
      break;
    }
  }
  return result;
}

static str_find_result_t str_find_str(ng_string_t s, ng_string_t sub) {
  str_find_result_t result={0};
  int j=0;
  for (uint32_t i = 0; i < s.size; i++) {
    if(s.data[i]==sub.data[j]) {
      j++;
      if(j==sub.size) {
        result.found = 1;
        result.index = i - j + 1;
        break;
      }
    } else {
      j = 0;
    }
  }
  return result;
}

typedef struct str_parse_f32_result_t {
  uint8_t success;
  float value;
} str_parse_f32_result_t;

static str_parse_f32_result_t str_parse_f32(ng_string_t s) {
  float v = 0;
  int decimal = 0;
  int sign = 1;
  uint32_t pos = 0;
  str_parse_f32_result_t result = {0};

  if(s.size==0) {
    return result;
  }
  
  // sign
  if (s.data[pos] == '-') {
    sign = -1;
    pos++;
  }
  if (s.data[pos] == '+') {
    sign = 1;
    pos++;
  }
  while ((s.data[pos] >= '0' && s.data[pos] <= '9') || s.data[pos] == '.') {
    if (s.data[pos] == '.') {
      decimal = 1;
      pos++;
    } else if (decimal) {
      float d = 0.1f;
      while (s.data[pos] >= '0' && s.data[pos] <= '9') {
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
  if(pos==0) {
    return result;
  }
  // exponent
  if (s.data[pos] == 'e' || s.data[pos] == 'E') {
    pos++;
    int exp_sign = 1;
    if (s.data[pos] == '-') {
      exp_sign = -1;
      pos++;
    } else if (s.data[pos] == '+') {
      pos++;
    }
    uint32_t exp = 0;
    while (s.data[pos] >= '0' && s.data[pos] <= '9') {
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
  if(pos!=s.size) {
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
  return (ng_string_t){s.data+i, s.size-i};
}

static uint8_t str_any(char c, ng_string_t chars) {
  for (uint32_t i = 0; i < chars.size; i++) {
    if(chars.data[i] == c) {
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

static ng_string_t str_fill(arena_t* arena, int fill_char, uint32_t size) {
  uint8_t* data = ARENA_ALLOC_ARRAY(arena, uint8_t, size);
  for (uint32_t i = 0; i < size; i++) {
    data[i] = fill_char;
  }
  return (ng_string_t){data, size};
}

static ng_string_t str_append(arena_t* arena, ng_string_t s1, ng_string_t s2) {
  uint32_t new_size = s1.size + s2.size;
  uint8_t* data = ARENA_ALLOC_ARRAY(arena, uint8_t, new_size);
  memcpy(data, s1.data, s1.size);
  memcpy(data + s1.size, s2.data, s2.size);
  return (ng_string_t){data, new_size};
}
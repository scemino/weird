/// @brief Linearly interpolate between two floats.
/// @param a The start value.
/// @param b The end value.
/// @param s The interpolation factor between 0 and 1.
/// @return The interpolated value.
static float lerp_float(float a, float b, float s) { return a + (b - a) * s; }

static ng_point_t lerp_point(ng_point_t a, ng_point_t b, float s) {
  ng_point_t result;
  result.x = lerp_float(a.x, b.x, s);
  result.y = lerp_float(a.y, b.y, s);
  return result;
}

static color_t lerp_color(color_t a, color_t b, float s) {
  color_t result;
  result.r = lerp_float(a.r, b.r, s);
  result.g = lerp_float(a.g, b.g, s);
  result.b = lerp_float(a.b, b.b, s);
  result.a = lerp_float(a.a, b.a, s);
  return result;
}

static void ng_motor_from_to_float(ng_motor* motor, float from, float to, float duration, ng_motor_easing easing) {
  motor->type = NG_MOTOR_TYPE_FLOAT;
  motor->from_float = from;
  motor->to_float = to;
  motor->float_value = from;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->easing = easing & 0xff;
  motor->looping = (easing & 0x100) ? 1 : 0;
  motor->enabled = 1;
}

static void ng_motor_from_to_point(ng_motor* motor, ng_point_t from, ng_point_t to, float duration, ng_motor_easing easing) {
  motor->type = NG_MOTOR_TYPE_POINT;
  motor->from_point = from;
  motor->to_point = to;
  motor->point_value = from;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->easing = easing & 0xff;
  motor->looping = (easing & 0x100) ? 1 : 0;
  motor->enabled = 1;
}

static void ng_motor_from_to_wiggle_point(ng_motor* motor, ng_point_t from, ng_point_t to, float duration, int loops) {
  motor->type = NG_MOTOR_TYPE_WIGGLE_POINT;
  motor->from_point = from;
  motor->to_point = to;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->loops = loops;
  motor->enabled = 1;
}

static void ng_motor_from_to_color(ng_motor* motor, color_t from, color_t to, float duration, ng_motor_easing easing) {
  motor->type = NG_MOTOR_TYPE_COLOR;
  motor->from_color = from;
  motor->to_color = to;
  motor->color_value = from;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->easing = easing & 0xff;
  motor->looping = (easing & 0x100) ? 1 : 0;
  motor->enabled = 1;
}

static float linear(float t) { return t; }

static float easeIn(float t) {
	return t * t * t * t;
}

static float easeOut(float t) {
	float f = (t - 1.0f);
	return f * f * f * (1.0f - t) + 1.0f;
}

static float easeInOut(float t) {
	if (t < 0.5f)
		return 8.0f * t * t * t * t;
	float f = (t - 1.0f);
	return -8.f * f * f * f * f + 1.f;
}

static float halfSine(float t) {
	return sin(t * M_PI / 2.f);
}

static float fullSine(float t) {
	return sin(t * M_PI);
}

static float bounceOut(float t) {
  // TODO: fix this later
  return t; //t < 1.f / 2.75f ? 7.5625f * t * t : t < 2.f / 2.75f ? 7.5625f * (t -= 1.5f / 2.75f) * t + 0.75f : t < 2.5f / 2.75f ? 7.5625f * (t -= 2.25f / 2.75f) * t + 0.9375f : 7.5625f * (t -= 2.625f / 2.75f) * t + 0.984375f;
}

static float bounce(float t) {
  return 1 - bounceOut(1 - t);
}

static float shake(float t) {
  return sin(t * M_PI * 4.f);
}

#if 0
static float wobble(float t) {
  return -cos(t * M_PI * (9 * t)) / 2 + 0.5f;
}
#endif

static float slowIn(float t) {
  return t * t * t * t;
}

static float slowOut(float t) {
  float f = (t - 1.0f);
  return -f * f * f * f + 1.0f;
}

typedef float (*easing_func)(float);
static void ng_log(const char *format, ...);

static easing_func to_easing(ng_motor_easing easing) {
  switch(easing) {
    case NG_MOTOR_EASING_LINEAR: return linear;
    case NG_MOTOR_EASING_IN: return easeIn;
    case NG_MOTOR_EASING_OUT: return easeOut;
    case NG_MOTOR_EASING_INOUT: return easeInOut;
    case NG_MOTOR_EASING_BOUNCE: return bounce;
    case NG_MOTOR_EASING_HALF_SIN: return halfSine;
    case NG_MOTOR_EASING_FULL_SIN: return fullSine;
    case NG_MOTOR_EASING_SHAKE: return shake;
    case NG_MOTOR_EASING_SLOWIN: return slowIn;
    case NG_MOTOR_EASING_SLOWOUT: return slowOut;
    default: 
    ng_log("Invalid easing: %u\n", easing);
    return linear;
  }
}

static void ng_motor_update(ng_motor* motor, float elapsed) {
  if(!motor->enabled) return;
  motor->elapsed += elapsed;
  if(motor->elapsed > motor->duration) {
    motor->elapsed = motor->duration;
    motor->enabled = 0;
  }
  float f = motor->elapsed / motor->duration;
  f = to_easing(motor->easing)(f);
  switch(motor->type) {
    case NG_MOTOR_TYPE_FLOAT:
      motor->float_value = lerp_float(motor->from_float, motor->to_float, f);
      break;
    case NG_MOTOR_TYPE_POINT:
      motor->point_value = lerp_point(motor->from_point, motor->to_point, f);
      break;
    case NG_MOTOR_TYPE_WIGGLE_POINT: {
      if(f >= 1) {
          motor->point_value = (ng_point_t){0, 0};
      } else {
        float angle = motor->duration * M_PI * 2.0f;
        float posX = sinf(angle) * (motor->to_point.x - motor->from_point.x) + motor->from_point.x;
        float posY = sinf(angle * 2.0f) * (motor->to_point.y - motor->from_point.y) + motor->from_point.y;
        motor->point_value = (ng_point_t){posX, posY};
      }
      break;
    }
    case NG_MOTOR_TYPE_COLOR:
      motor->color_value = lerp_color(motor->from_color, motor->to_color, f);
      break;
  }
}

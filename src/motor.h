typedef enum ng_motor_type {
  NG_MOTOR_TYPE_FLOAT,
  NG_MOTOR_TYPE_POINT,
} ng_motor_type;

typedef enum ng_motor_easing {
  NG_MOTOR_EASING_LINEAR = 1,
  NG_MOTOR_EASING_SHAKE = 4,
  NG_MOTOR_EASING_OUT = 5,
  NG_MOTOR_EASING_IN = 6,
  NG_MOTOR_EASING_INOUT = 7,
  NG_MOTOR_EASING_SLOWOUT = 8,
  NG_MOTOR_EASING_SLOWIN = 9,
  NG_MOTOR_EASING_BOUNCE = 16,
  NG_MOTOR_EASING_HALF_SIN = 17,
  NG_MOTOR_EASING_FULL_SIN = 18,
} ng_motor_easing;

typedef struct ng_motor {
  float from_float;
  float to_float;
  float float_value;
  ng_point_t from_point;
  ng_point_t to_point;
  ng_point_t point_value;
  float duration;
  float elapsed;
  uint8_t enabled;
  ng_motor_type type;
  ng_motor_easing easing;
} ng_motor;

void ng_motor_from_to_float(ng_motor* motor, float from, float to, float duration, ng_motor_easing easing) {
  motor->type = NG_MOTOR_TYPE_FLOAT;
  motor->from_float = from;
  motor->to_float = to;
  motor->float_value = from;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->easing = easing;
  motor->enabled = 1;
}

void ng_motor_from_to_point(ng_motor* motor, ng_point_t from, ng_point_t to, float duration, ng_motor_easing easing) {
  motor->type = NG_MOTOR_TYPE_POINT;
  motor->from_point = from;
  motor->to_point = to;
  motor->point_value = from;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->easing = easing;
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

static float wobble(float t) {
  return -cos(t * M_PI * (9 * t)) / 2 + 0.5f;
}

static float slowIn(float t) {
  return t * t * t * t;
}

static float slowOut(float t) {
  float f = (t - 1.0f);
  return -f * f * f * f + 1.0f;
}

typedef float (*easing_func)(float);
static void ng_log(const char *format, ...);

easing_func to_easing(ng_motor_easing easing) {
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

void ng_motor_update(ng_motor* motor, float elapsed) {
  if(!motor->enabled) return;
  motor->elapsed+=elapsed;
  if(motor->elapsed>motor->duration) {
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
  }
}

/// @brief Linearly interpolate between two floats.
/// @param a The start value.
/// @param b The end value.
/// @param s The interpolation factor between 0 and 1.
/// @return The interpolated value.
static float ng_lerp_float(float a, float b, float s) { return a + (b - a) * s; }

static void ng_motor_from_to_float(ng_motor_t *motor, float from, float to, float duration, ng_motor_easing_t easing) {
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

static void ng_motor_from_to_closure(ng_motor_t *motor, float from, float to, float duration, ng_motor_easing_t easing, dink_func_closure_t* closure) {
	motor->type = NG_MOTOR_TYPE_CLOSURE;
	motor->from_float = from;
	motor->to_float = to;
	motor->float_value = from;
	motor->duration = duration;
	motor->elapsed = 0.0f;
	motor->easing = easing & 0xff;
	motor->looping = (easing & 0x100) ? 1 : 0;
	motor->closure = closure;
	motor->enabled = 1;
}

static void ng_motor_from_to_point(ng_motor_t *motor, ng_point_t from, ng_point_t to, float duration, ng_motor_easing_t easing) {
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

static void ng_motor_from_to_wiggle_point(ng_motor_t *motor, ng_point_t from, ng_point_t to, float duration, int loops) {
	motor->type = NG_MOTOR_TYPE_WIGGLE_POINT;
	motor->from_point = from;
	motor->to_point = to;
	motor->duration = duration;
	motor->elapsed = 0.0f;
	motor->loops = loops;
	motor->enabled = 1;
}

static void ng_motor_from_to_color(ng_motor_t *motor, color_t from, color_t to, float duration, ng_motor_easing_t easing) {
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

static float ease_linear(float dt, float a, float b) {
	if (dt <= 0.0f)
		return a;
	if (dt >= 1.0f)
		return b;
	return a + (b - a) * dt;
}

static float ease_in(float dt, float a, float b) {
	return a + (b - a) * (dt * dt);
}

static float ease_out(float dt, float a, float b) {
	float inv_dt = 1.0f - dt;
	return a + (b - a) * (1.0f - inv_dt * inv_dt);
}

static float ease_in_out(float dt, float a, float b) {
	if (dt < 0.5f)
		return a + dt * dt * dt * 4.0f * (b - a);
	float f = (1.0f - dt);
	return a + (1.0f - f * f * f * 4.0f) * (b - a);
}

static float ease_half_sine(float dt, float a, float b) {
	float angle = dt * M_PI;
	return a + sinf(angle) * (b - a);
}

static float ease_full_sine(float dt, float a, float b) {
	float angle = dt * 2.0f * M_PI;
	return a + sinf(angle) * (b - a);
}

static float ease_bounce(float dt, float a, float b) {
	if (dt <= 0.0f)
		return a;
	if (dt >= 1.0f)
		return b;
	float angle = (dt * 2.0f - 0.75f) * 2.0f * M_PI;
	float cos_val = cosf(angle);
	float exp_val = expf(angle * 1.5f);
	float damped = cos_val / exp_val;
	return a + fabsf(damped) * (b - a);
}

#if 0
static float wobble(float t) {
  return -cos(t * M_PI * (9 * t)) / 2 + 0.5f;
}
#endif

static float ease_slow_in(float dt, float a, float b) {
	float dt2 = dt * dt;
	float dt4 = dt2 * dt2;
	float dt8 = dt4 * dt4;
	return a + (dt8 * (b - a));
}

static float ease_slow_out(float dt, float a, float b) {
	float inv_dt = (1.0f - dt);
	return a + ((1.0f - inv_dt * inv_dt * inv_dt) * (b - a));
}

static float ease_elastic(float dt, float a, float b) {
	if (dt <= 0.0f || dt >= 1.0f)
		return a;
	if (dt >= 0.25f) {
		return b + (a - b) * (dt - 0.25f);
	}
	return a + (b - a) * dt * 4.0f;
}

static float ease_smooth_step(float dt, float a, float b) {
	if (dt <= 0.0f || dt >= 1.0f)
		return a;
	if (dt >= 0.5f) {
		return a + (b - a) * (1.0f - dt);
	}
	return a + (b - a) * dt;
}

static float ease_elastic_out(float dt, float a, float b) {
	if (dt >= 0.5f) {
		float t = (dt - 0.5f) * 2.0f;
		float inv_t = 1.0f - t;
		return a + (1.0f - inv_t * inv_t) * (b - a) * 1.25f;
	}
	float t = dt * 2.0f;
	float inv_t = 1.0f - t;
	return a + (1.0f - inv_t * inv_t) * (b - a) * 1.25f;
}

static float ease_bounce_variant(float dt, float a, float b) {
	if (dt < 0.5f) {
		float t = dt * 2.0f;
		float inv_t = 1.0f - t;
		return a + (1.0f - inv_t * inv_t) * (b - a) * 1.1f;
	}
	float t = (dt - 0.5f) * 2.0f;
	float inv_t = 1.0f - t;
	return a + (1.0f - inv_t * inv_t) * (b - a) * 1.1f;
}

typedef float (*easing_func)(float dt, float a, float b);
static void ng_log(const char *format, ...);

static easing_func to_easing(ng_motor_easing_t easing) {
	switch (easing) {
	case NG_MOTOR_EASING_LINEAR:
		return ease_linear;
	case NG_MOTOR_EASING_LINEAR2:
		return ease_linear;
	case NG_MOTOR_EASING_LINEAR3:
		return ease_linear;
	case NG_MOTOR_EASING_LINEAR12:
		return ease_linear;
	case NG_MOTOR_EASING_LINEAR13:
		return ease_linear;
	case NG_MOTOR_EASING_OUT:
		return ease_out;
	case NG_MOTOR_EASING_IN:
		return ease_in;
	case NG_MOTOR_EASING_INOUT:
		return ease_in_out;
	case NG_MOTOR_EASING_BOUNCE:
		return ease_bounce;
	case NG_MOTOR_EASING_HALF_SIN:
		return ease_half_sine;
	case NG_MOTOR_EASING_FULL_SIN:
		return ease_full_sine;
	case NG_MOTOR_EASING_SHAKE:
		return ease_linear;
	case NG_MOTOR_EASING_SLOWIN:
		return ease_slow_in;
	case NG_MOTOR_EASING_SLOWOUT:
		return ease_slow_out;
	case NG_MOTOR_EASING_ELASTIC:
		return ease_elastic;
	case NG_MOTOR_EASING_SMOOTH_STEP:
		return ease_smooth_step;
	case NG_MOTOR_EASING_ELASTIC_OUT:
		return ease_elastic_out;
	case NG_MOTOR_EASING_BOUNCE_VARIANT:
		return ease_bounce_variant;
	default:
		ng_log("Invalid easing: %u\n", easing);
		return ease_linear;
	}
}

static void ng_motor_update(ng_motor_t *motor, float elapsed) {
	if (!motor->enabled)
		return;
	motor->elapsed += elapsed;
	if (motor->elapsed > motor->duration) {
		if (motor->looping) {
			motor->elapsed = 0;
		} else {
			motor->elapsed = motor->duration;
			motor->enabled = 0;
		}
	}
	float f = motor->duration > 0.0f ? motor->elapsed / motor->duration : 1.0f;
	easing_func ef = to_easing(motor->easing);
	switch (motor->type) {
	case NG_MOTOR_TYPE_FLOAT:
		motor->float_value = ef(f, motor->from_float, motor->to_float);
		break;
	case NG_MOTOR_TYPE_POINT:
		motor->point_value = (ng_point_t){
			ef(f, motor->from_point.x, motor->to_point.x),
			ef(f, motor->from_point.y, motor->to_point.y)};
		break;
	case NG_MOTOR_TYPE_WIGGLE_POINT: {
		if (f >= 1) {
			motor->point_value = (ng_point_t){0, 0};
		} else {
			float angle = motor->elapsed * M_PI * 2.0f;
			float posX = sinf(angle) * (motor->to_point.x - motor->from_point.x) + motor->from_point.x;
			float posY = sinf(angle * 2.0f) * (motor->to_point.y - motor->from_point.y) + motor->from_point.y;
			motor->point_value = (ng_point_t){posX, posY};
		}
		break;
	}
	case NG_MOTOR_TYPE_COLOR:
		motor->color_value = (color_t){
			ef(f, motor->from_color.r, motor->to_color.r),
			ef(f, motor->from_color.g, motor->to_color.g),
			ef(f, motor->from_color.b, motor->to_color.b),
			ef(f, motor->from_color.a, motor->to_color.a)};
		break;
	case NG_MOTOR_TYPE_CLOSURE:
		motor->float_value = ef(f, motor->from_float, motor->to_float);
		vm_call_root_closure(motor->closure, 0, ng_float(motor->float_value));
	break;
	}
}

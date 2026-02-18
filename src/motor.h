typedef enum ng_motor_type {
  NG_MOTOR_TYPE_ALPHA,
  NG_MOTOR_TYPE_POS,
  NG_MOTOR_TYPE_OFFSET,
} ng_motor_type;

typedef struct ng_motor {
  float from_alpha;
  float to_alpha;
  float alpha;
  ng_point_t from_pos;
  ng_point_t to_pos;
  ng_point_t pos;
  ng_point_t from_offset;
  ng_point_t to_offset;
  ng_point_t offset;
  float duration;
  float elapsed;
  uint8_t enabled;
  ng_motor_type type;
} ng_motor;

void ng_motor_alpha_from_to(ng_motor* motor, float from_alpha, float to_alpha, float duration) {
  motor->from_alpha = from_alpha;
  motor->to_alpha = to_alpha;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->type = NG_MOTOR_TYPE_ALPHA;
  motor->enabled = 1;
}

void ng_motor_pos_from_to(ng_motor* motor, ng_point_t from, ng_point_t to, float duration) {
  motor->from_pos = from;
  motor->to_pos = to;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->type = NG_MOTOR_TYPE_POS;
  motor->enabled = 1;
}

void ng_motor_offset_from_to(ng_motor* motor, ng_point_t from, ng_point_t to, float duration) {
  motor->from_offset = from;
  motor->to_offset = to;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->type = NG_MOTOR_TYPE_OFFSET;
  motor->enabled = 1;
}

void ng_motor_update(ng_motor* motor, float elapsed) {
  if(!motor->enabled) return;
  motor->elapsed+=elapsed;
  if(motor->elapsed>motor->duration) {
    motor->elapsed = motor->duration;
    motor->enabled = 0;
  }
  float f = motor->elapsed / motor->duration;
  switch(motor->type) {
    case NG_MOTOR_TYPE_ALPHA:
      motor->alpha = lerp_float(motor->from_alpha, motor->to_alpha, f);
      break;
    case NG_MOTOR_TYPE_POS:
      motor->pos = lerp_point(motor->from_pos, motor->to_pos, f);
      break;
    case NG_MOTOR_TYPE_OFFSET:
      motor->offset = lerp_point(motor->from_offset, motor->to_offset, f);
      break;
  }
}

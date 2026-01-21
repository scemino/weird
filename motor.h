typedef struct ng_motor {
  float from_alpha;
  float to_alpha;
  float alpha;
  float duration;
  float elapsed;
  uint8_t enabled;
} ng_motor;

void ng_motor_alpha_from_to(ng_motor* motor, float from_alpha, float to_alpha, float duration) {
  motor->from_alpha = from_alpha;
  motor->to_alpha = to_alpha;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->enabled = 1;
}

void ng_motor_update(ng_motor* motor, float elapsed) {
  if(!motor->enabled) return;
  motor->elapsed+=elapsed;
  if(motor->elapsed>motor->duration) {
    motor->elapsed = motor->duration;
    motor->enabled = 0;
  }
  motor->alpha = lerp_float(motor->from_alpha, motor->to_alpha, motor->elapsed / motor->duration);
}

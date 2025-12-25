static float lerp(float min, float max, float t) {
  return min + t * (max - min);
}

void ng_motor_alpha_from_to(ng_motor* motor, float from_alpha, float to_alpha, float duration) {
  motor->from_alpha = from_alpha;
  motor->to_alpha = to_alpha;
  motor->duration = duration;
  motor->elapsed = 0.0f;
  motor->enabled = true;
}

void ng_motor_update(ng_motor* motor, float elapsed) {
  if(!motor->enabled) return;
  motor->elapsed+=elapsed;
  if(motor->elapsed>motor->duration) {
    motor->elapsed = motor->duration;
    motor->enabled = false;
  }
  motor->alpha = lerp(motor->from_alpha, motor->to_alpha, motor->elapsed / motor->duration);
}

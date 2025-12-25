typedef struct ng_motor {
  float from_alpha;
  float to_alpha;
  float alpha;
  float duration;
  float elapsed;
  bool enabled;
} ng_motor;

void ng_motor_alpha_from_to(ng_motor* motor, float from_alpha, float to_alpha, float duration);
void ng_motor_update(ng_motor* motor, float elapsed);

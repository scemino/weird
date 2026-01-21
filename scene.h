void scene_set_room(ng_room* room);
ng_room* scene_get_room(void);
void scene_add(ng_game_image* image);
uint8_t scene_is_image_valid(ng_game_image* image);
void scene_delete_image(ng_game_image* image);

typedef struct ng_button ng_button;
void scene_add_button(ng_button* button);
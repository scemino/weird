#include "../src/nglib.h"

int main(void) {
	state = calloc(1, sizeof(*state));
	assert(state);
	state->arena = arena_init(MB(1));
	state->vm.dink = calloc(1, sizeof(*state->vm.dink));
	assert(state->vm.dink);
	state->thread_id.end = 100;
	state->vm.root_table = ng_dictionary(state->arena);

	dink_t *dink = state->vm.dink;
	dink->consts[0] = ng_string(state->arena, (const uint8_t *)"abort_actor", 11);
	dink->insts[0] = OP_RETURN;
	dink->insts[1] = OP_PUSH_LOCAL | (1u << 23);
	dink->insts[2] = OP_STORE_ROOT;
	dink->insts[3] = OP_RETURN;

	dink_func_t walk_func = {.insts = {0, 1}, .param_count = 2, .local_count = 3};
	dink_func_t abort_func = {.insts = {1, 3}, .consts = {0, 1}, .param_count = 1, .local_count = 2};
	dink_func_closure_t walk_closure = {.func = &walk_func};
	dink_func_closure_t abort_closure = {.func = &abort_func};
	ng_dictionary_t *root = ng_dict(state->vm.root_table);
	ng_dict_set(state->arena, root, NG_STRING("_receiveActorWalkTo"), ng_function(&walk_closure));
	ng_dict_set(state->arena, root, NG_STRING("_receiveActorWalkToAbort"), ng_function(&abort_closure));
	ng_dict_set(state->arena, root, NG_STRING("abort_actor"), ng_integer(42));

	entity_t *actor = calloc(1, sizeof(*actor));
	ng_room *room = calloc(1, sizeof(*room));
	assert(actor && room);
	actor->table = ng_dictionary(state->arena);

	obj_walk_to(actor, (ng_point_t){10, 20}, 0);
	assert(ng_int(ng_dict_get(root, NG_STRING("abort_actor"))) == 42);

	actor->room = room;
	obj_walk_to(actor, (ng_point_t){10, 20}, 0);
	ng_value_t received = ng_dict_get(root, NG_STRING("abort_actor"));
	assert(received.type == NGDictionary);
	assert(ng_dict(received) == ng_dict(actor->table));

	actor->table = ng_dictionary(state->arena);
	obj_walk_to(actor, (ng_point_t){10, 20}, 0);
	received = ng_dict_get(root, NG_STRING("abort_actor"));
	assert(received.type == NGDictionary);
	assert(ng_dict(received) == ng_dict(actor->table));

	joined_walk_polygon_t *poly = &room->walkboxes.glued_walk_polys[0];
	room->walkboxes.glued_walk_polys_count = 1;
	poly->polygon.count = 4;
	poly->polygon.points[0] = (ng_point_t){0, 0};
	poly->polygon.points[1] = (ng_point_t){10, 0};
	poly->polygon.points[2] = (ng_point_t){10, 10};
	poly->polygon.points[3] = (ng_point_t){0, 10};
	actor->type = ENTITY_TYPE_ACTOR;
	actor->pos = (ng_point_t){1, 5};
	actor->walk_dest_final = (ng_point_t){9, 5};
	actor->walk_speed.x = 1;
	actor->facing_dir = DIR_RIGHT;
	actor->use_walkbox_set = 1;
	actor->walking_flag = 1;

	obj_rebuilt_walkboxes(actor);
	assert(actor->full_walk_path.count == 2);
	assert(actor->walk_path.count == 1);
	assert(actor->walk_path.points[0].x == 9 && actor->walk_path.points[0].y == 5);
	actor->pos = actor->walk_dest;
	_obj_arrived(actor);
	assert(actor->has_arrived);
	assert(!actor->walking_flag);
	assert(actor->pos.x == 9 && actor->pos.y == 5);

	free(room);
	free(actor);
	free(dink);
	free(state);
	return 0;
}

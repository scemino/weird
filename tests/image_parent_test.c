#include "../src/nglib.h"

static void set_parent(dink_thread_t *thread, ng_game_image *parent, ng_game_image *child) {
	thread->stack.count = 0;
	thread->stack.data[0] = parent ? ng_pointer(parent) : ng_integer(0);
	thread->stack.data[1] = ng_pointer(child);
	assert(cmdImageParentChild(thread, 2) == 0);
}

int main(void) {
	state = calloc(1, sizeof(*state));
	assert(state);
	dink_thread_t thread = {0};
	ng_game_image root = {0}, child = {0}, grandchild = {0}, sibling = {0};
	state->gfx.images.data[0] = &root;
	state->gfx.images.data[1] = &child;
	state->gfx.images.data[2] = &grandchild;
	state->gfx.images.data[3] = &sibling;
	state->gfx.images.count = 4;

	set_parent(&thread, &root, &child);
	set_parent(&thread, &child, &grandchild);
	set_parent(&thread, &root, &sibling);
	assert(child.parent == &root && child.child_order == 1);
	assert(grandchild.parent == &child);
	assert(sibling.parent == &root && sibling.child_order == 2);

	set_parent(&thread, &root, &root);
	assert(root.parent == NULL);
	set_parent(&thread, &grandchild, &root);
	assert(root.parent == NULL);
	assert(child.parent == &root && grandchild.parent == &child);

	set_parent(&thread, &sibling, &grandchild);
	assert(grandchild.parent == &sibling);
	set_parent(&thread, NULL, &grandchild);
	assert(grandchild.parent == NULL && grandchild.child_order == 0);

	child.parent = &sibling;
	sibling.parent = &child;
	set_parent(&thread, &child, &grandchild);
	assert(grandchild.parent == NULL);
	free(state);
	return 0;
}

#include "nglib.h"

int main(int argc, char **argv) {
	if (argc >= 2) {
		app_state_init();
		backend_keyboard_init();
		state->pack_path = NG_STRING(argv[1]);
		state->argc = argc;
		state->argv = argv;
		backend_run(argc, argv);
		return 0;
	}
	fprintf(stderr, "Usage: %s <packfile>\n", argv[0]);

	return 1;
}

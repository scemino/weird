#include "nglib.h"

typedef struct TValue {
  ng_string_t key;
  int value;
} TValue;

int main(int argc, char **argv) {
  if (argc == 2) {
    arena_t *arena = arena_init(MB(512));
    app_state_init(arena);
    keyboard_init();
    state->arena = arena;
    arena_t *audio_arena = arena_init(MB(1));
    state->audio.arena = audio_arena;
    state->pack_path = NG_STRING(argv[1]);
    sokol_main(argc, argv);
    sapp_desc desc = {
        // .high_dpi = true,
        .width = 978,
        .height = 664,
        .window_title = "Weird",
        .sample_count = 4,
        .init_cb = app_init,
        .frame_cb = app_frame,
        .event_cb = app_event,
        .cleanup_cb = app_cleanup,
        .logger.func = slog_func,
    };
    sapp_run(&desc);
    return 0;
  }
  fprintf(stderr, "Usage: %s <packfile>\n", argv[0]);

  return 1;
}

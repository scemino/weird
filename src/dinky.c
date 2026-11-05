#include "nglib.h"
#include "packwriter.h"

// TODO: this file is a mess, needs to be cleaned up and organized better
#ifdef _WIN32
#include <windows.h>
void make_dir(const char* path) {
    CreateDirectoryA(path, NULL);
}
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/stat.h>
#include <sys/types.h>
void make_dir(const char* path) {
    mkdir(path, 0755);
}
#else
#error "Platform not supported"
#endif

static ng_pack_data ng_pack_data_from_file(ng_string_t path) {
    char c_path[256];
    snprintf(c_path, sizeof(c_path), "%.*s", (int)path.size, path.data);
    FILE* file = fopen(c_path, "rb");
    if (!file) {
        printf("Failed to open file: %.*s\n", (int)path.size, path.data);
        return (ng_pack_data){0};
    }
    fseek(file, 0, SEEK_END);
    size_t size = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t* data = malloc(size);
    fread(data, 1, size, file);
    fclose(file);
    return (ng_pack_data){ .data = data, .size = size };
}

/// @brief Write the bytecode of a compiler to a file
/// @param compiler The compiler containing the bytecode
/// @param path The path to the output file
static void write_bytecode_to_file(dk_compiler* compiler, const char* path) {
    FILE* file = fopen(path, "wb");
    ng_mem_stream_t context;
    uint64_t pos = arena_pos(compiler->arena);
    uint8_t* buf = ARENA_ALLOC_ARRAY(compiler->arena, uint8_t, MB(6));
    for (uint32_t i = 0; i < compiler->function_count; i++) {
        dk_func_t* func = compiler->functions[i];
        uint32_t func_marker = 0x3441789C;
        fwrite(&func_marker, sizeof(uint32_t), 1, file);
        ng_stream_writer writer = ng_mem_stream(&context, buf, MB(6));
        write_func_bytecode(&writer, func);
        uint32_t func_size = (uint32_t)writer.get_pos(&writer);
        fwrite(&func_size, sizeof(uint32_t), 1, file);
        fwrite(buf, 1, func_size, file);
    }
    fclose(file);
    arena_restore(compiler->arena, pos);
}

static char* to_c_string(ng_string_t str) {
  char* slot_key = ARENA_ALLOC_ARRAY(state->arena, char, str.size + 1);
  memcpy(slot_key, str.data, str.size);
  slot_key[str.size] = '\0';
  return slot_key;
}

static void compile_script(ng_string_t path) {
    ng_pack_data script = ng_pack_data_from_file(path);
    if (!script.size) {
        printf("Failed to parse script: %.*s\n", (int)path.size, path.data);
        return;
    }
    ng_string_t filename = get_filename(path);
    cmp_compile(state->arena, filename, script);

    ng_string_t dir = get_dir(path);

    for (uint32_t i = 0; i < cmp_state.compiler.import_count; i++) {
        ng_string_t import_filename = cmp_state.compiler.imports[i];
        ng_string_t import_path = str_format(state->arena, "%.*s/%.*s", (int)dir.size, dir.data, (int)import_filename.size, import_filename.data);
        printf("Importing module: %.*s\n", import_filename.size, import_filename.data);
        script = ng_pack_data_from_file(import_path);
        cmp_compile(state->arena, import_filename, script);
    }

    cmp_optimize_all();
}

static void usage() {
    printf("Usage: dinky [-c|-p|-u] \n");
    printf("  -c: compile .dinky script to .dink bytecode\n");
    printf("  -p: pack files in ./testdata into a .ggpack1a file\n");
    printf("  -u: unpack .ggpack1a files in ./packs into ./unpacked\n");
}

int main(int argc, char **argv) {
    typedef enum {
        MODE_PACK,
        MODE_UNPACK,
        MODE_COMPILE
    } Mode;
    struct {
        Mode mode;
    } args;
    if (argc == 2) {
        if (strcmp(argv[1], "-c") == 0) {
            args.mode = MODE_COMPILE;
        } else if (strcmp(argv[1], "-p") == 0) {
            args.mode = MODE_PACK;
        } else if (strcmp(argv[1], "-u") == 0) {
            args.mode = MODE_UNPACK;
        } else {
            usage();
            return 1;
        }
    } else {
        usage();
        return 1;
    }

    arena_t *arena = arena_init(MB(6));
    state->arena = arena;

    if(args.mode == MODE_PACK) {
        ng_pack_writer writer = ng_pack_writer_init(arena, "./Weird.ggpack1a");
        ng_pack_write_files_in_dir(&writer, "./testdata");
        ng_pack_writer_finalize(&writer);
        printf("Packed files in './testdata' into './Weird.ggpack1a'\n");
    } else if(args.mode == MODE_COMPILE) {
        compile_script(NG_STRING("./testdata/Boot.dinky"));
        dk_compiler* compiler = cmp_current_compiler();
        write_bytecode_to_file(compiler, "./testdata/Weird.dink");
    } else if(args.mode == MODE_UNPACK) {
        ng_packs_init(arena, NG_STRING("./packs"));
        ng_pack_iter iter = ng_packs_iter();
        ng_string_t entry;
        while((ng_packs_next(&iter, &entry))) {
            printf("Found entry: %.*s\n", entry.size, entry.data);
            ng_pack_data data = ng_packs_read(entry);
            make_dir("./unpacked");
            char output_path[1024];
            snprintf(output_path, 1024, "./unpacked/%.*s", (int)entry.size, entry.data);
            FILE* file = fopen(output_path, "wb");
            fwrite(data.data, 1, data.size, file);
            fclose(file);
        }
    }

    return 0;
}

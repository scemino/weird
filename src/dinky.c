#include "nglib.h"
#include "stream.h"
#include "packwriter.h"
#include "lexer.h"
#include "parser.h"
#include "compiler.h"
#include "decompiler.h"

static void usage() {
    printf("Usage: dinky [-c|-p|-u|-d] \n");
    printf("  -c: compile .dinky script to .dink bytecode\n");
    printf("  -p: pack files in ./testdata into a .ggpack1a file\n");
    printf("  -u: unpack .ggpack1a files in ./packs into ./unpacked\n");
    printf("  -d: decompile .dink bytecode to .dinky script\n");
}

int main(int argc, char **argv) {
    typedef enum {
        MODE_PACK,
        MODE_UNPACK,
        MODE_COMPILE,
        MODE_DECOMPILE,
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
        } else if (strcmp(argv[1], "-d") == 0) {
            args.mode = MODE_DECOMPILE;
        } else {
            usage();
            return 1;
        }

    } else {
        usage();
        return 1;
    }

    arena_t *arena = arena_init(MB(6));
    state.arena = arena;

    if(args.mode == MODE_PACK) {
        ng_pack_writer writer = ng_pack_writer_init(arena, "./Weird.ggpack1a");
        ng_pack_write_files_in_dir(&writer, "./testdata");
        ng_pack_writer_finalize(&writer);
        printf("Packed files in './testdata' into './Weird.ggpack1a'\n");
    } else if(args.mode == MODE_COMPILE) {
        compile_script("./testdata/Boot.dinky");
        dk_compiler* compiler = cmp_current_compiler();
        write_bytecode_to_file(compiler, "./testdata/Weird.dink");
    } else if(args.mode == MODE_UNPACK) {
        ng_packs_init(arena, "./packs");
        ng_pack_iter iter = ng_packs_iter();
        char* entry;
        while((entry = ng_packs_next(&iter))) {
            printf("Found entry: %s\n", entry);
            ng_pack_data data = ng_packs_read(entry);
            make_dir("./unpacked");
            char output_path[1024];
            snprintf(output_path, 1024, "./unpacked/%s", entry);
            FILE* file = fopen(output_path, "wb");
            fwrite(data.data, 1, data.size, file);
            fclose(file);
        }
    } else if(args.mode == MODE_DECOMPILE) {
        dcmp_decompile_to_dir("./testdata/Weird.dink", "./decompiled");
    }

    return 0;
}

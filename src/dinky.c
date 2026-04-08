#include "nglib.h"
#include "stream.h"
#include "packwriter.h"
#include "lexer.h"
#include "parser.h"
#include "compiler.h"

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

static ng_pack_data ng_pack_data_from_file(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        printf("Failed to open file: %s\n", path);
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

static void write_string(ng_stream_writer* writer, ng_string_t str) {
    writer->write(writer, str.data, str.size);
    uint8_t null = 0;
    writer->write(writer, &null, sizeof(null));
}

static void write_func_bytecode(ng_stream_writer* writer, dk_func_t* func) {
    // unkwnown section
    uint32_t unk_marker =  0x7F46a125;
    writer->write(writer, (uint8_t*)&unk_marker, sizeof(unk_marker));
    uint32_t unk = 0;
    writer->write(writer, (uint8_t*)&unk, sizeof(unk));
    uint32_t unk2 = 1;
    writer->write(writer, (uint8_t*)&unk2, sizeof(unk2));
    uint16_t unk3 = 1025;
    writer->write(writer, (uint8_t*)&unk3, sizeof(unk3));

    // function header section
    uint32_t func_marker = 0x16F94B62;
    uint32_t func_size = 0; // placeholder, to be updated later
    writer->write(writer, (uint8_t*)&func_marker, sizeof(func_marker));
    uint64_t pos = writer->get_pos(writer);
    writer->write(writer, (uint8_t*)&func_size, sizeof(func_size));
    write_string(writer, func->guid);
    write_string(writer, func->name);
    write_string(writer, func->filename);
    
    uint32_t flags = 0;
    if (func->uses_upvars) flags |= 1;
    flags |= (func->arg_count & 0xFF);
    flags |= ((func->param_defaults.count & 0xFF) << 8);
    flags |= ((func->local_count & 0xFF) << 16);
    writer->write(writer, (uint8_t*)&flags, sizeof(flags));
    writer->write(writer, (uint8_t*)&func->const_count, sizeof(func->const_count));
    for (uint32_t i = 0; i < func->param_defaults.count; i++) {
        writer->write(writer, (uint8_t*)&func->param_defaults.data[i], sizeof(uint32_t));
    }
    writer->write(writer, (uint8_t*)"\xFF", sizeof(uint8_t)); // marker for end of function header
    uint64_t end_pos = writer->get_pos(writer);
    writer->set_pos(writer, pos);
    func_size = (uint32_t)(end_pos - pos - 4);
    writer->write(writer, (uint8_t*)&func_size, sizeof(func_size)); // update size
    writer->set_pos(writer, end_pos);

    // strings section
    uint32_t str_marker = 0x983f1cfa;
    writer->write(writer, (uint8_t*)&str_marker, sizeof(str_marker));
    dk_compiler* compiler = cmp_current_compiler();
    ng_mem_stream_t context;
    pos = arena_pos(compiler->arena);
    uint8_t* buf = ARENA_ALLOC_ARRAY(compiler->arena, uint8_t, MB(6));
    ng_stream_writer mem_writer = ng_mem_stream(&context, buf, MB(6));
    uint32_t* string_offsets = ARENA_ALLOC_ARRAY(compiler->arena, uint32_t, func->const_count);
    uint32_t j = 0;
    uint32_t string_offset = 0;
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* expr = &func->consts[i];
        if(expr->type == DK_CONST_STRING) {
            mem_writer.write(&mem_writer, expr->string.data, expr->string.size);        
            mem_writer.write(&mem_writer, (uint8_t*)"\0", 1);
            string_offsets[j++] = string_offset;
            string_offset += expr->string.size + 1;
        }
    }
    
    uint32_t str_data_size = (uint32_t)mem_writer.get_pos(&mem_writer);
    writer->write(writer, (uint8_t*)&str_data_size, sizeof(str_data_size));
    writer->write(writer, buf, str_data_size);  

    // consts section
    uint32_t const_marker = 0xfd4bc33a;
    writer->write(writer, (uint8_t*)&const_marker, sizeof(const_marker));
    uint32_t const_data_size = 2 * sizeof(uint32_t) * func->const_count; // type + value for each const, only supporting string consts for now
    writer->write(writer, (uint8_t*)&const_data_size, sizeof(const_data_size));
    j = 0;
    for (uint32_t i = 0; i < func->const_count; i++) {
        dk_const_expr* expr = &func->consts[i];
        if(expr->type == DK_CONST_STRING) {
            uint32_t type = 0x204; // string
            writer->write(writer, (uint8_t*)&type, sizeof(type));
            writer->write(writer, (uint8_t*)&string_offsets[j++], sizeof(uint32_t)); // offset in strings section
        } else if(expr->type == DK_CONST_INT) {
            uint32_t type = 0x102; // int
            writer->write(writer, (uint8_t*)&type, sizeof(type));
            writer->write(writer, (uint8_t*)&expr->int_value, sizeof(expr->int_value));
        } else if(expr->type == DK_CONST_FLOAT) {
            uint32_t type = 0x103; // float
            writer->write(writer, (uint8_t*)&type, sizeof(type));
            writer->write(writer, (uint8_t*)&expr->float_value, sizeof(expr->float_value));
        } else {
            NG_ASSERT(0 && "Unsupported constant type");
        }
    }
    arena_restore(compiler->arena, pos);

    // instructions section
    uint32_t instr_marker =  0x55ed4d1d;
    uint32_t instr_data_size = func->opcodes.count * sizeof(uint32_t);
    writer->write(writer, (uint8_t*)&instr_marker, sizeof(instr_marker));
    writer->write(writer, (uint8_t*)&instr_data_size, sizeof(instr_data_size));
    for (uint32_t i = 0; i < func->opcodes.count; i++) {
        dink_opcode_t* opcode = &func->opcodes.opcodes[i];
        uint32_t opcode_data = cmp_opcode_data(opcode);
        writer->write(writer, (uint8_t*)&opcode_data, sizeof(opcode_data));
    }

    // line infos section
    uint32_t line_info_marker = 0x62D34042;
    writer->write(writer, (uint8_t*)&line_info_marker, sizeof(line_info_marker));
    uint64_t line_info_pos = writer->get_pos(writer);
    uint32_t line_info_data_size = 0;
    writer->write(writer, (uint8_t*)&line_info_data_size, sizeof(line_info_data_size));
    if(func->opcodes.count) {
        uint32_t line = func->opcodes.opcodes[0].line_number;
        uint32_t from = 0;
        uint32_t to = 0;
        for (uint32_t i = 0; i < func->opcodes.count; i++) {
            if(line != func->opcodes.opcodes[i].line_number) {
                to = i - 1;
                // write each line info
                writer->write(writer, (uint8_t*)&line, sizeof(line));
                writer->write(writer, (uint8_t*)&from, sizeof(from));
                writer->write(writer, (uint8_t*)&to, sizeof(to)); 
                line = func->opcodes.opcodes[i].line_number;
                from = i;
            }   
        }

        // write last line info
        to = func->opcodes.count - 1;
        writer->write(writer, (uint8_t*)&line, sizeof(line));
        writer->write(writer, (uint8_t*)&from, sizeof(from));
        writer->write(writer, (uint8_t*)&to, sizeof(to));

        // update line info size
        uint64_t end_line_info_pos = writer->get_pos(writer);
        writer->set_pos(writer, line_info_pos);
        line_info_data_size = (uint32_t)(end_line_info_pos - line_info_pos - 4);
        writer->write(writer, (uint8_t*)&line_info_data_size, sizeof(line_info_data_size)); // update size
        writer->set_pos(writer, end_line_info_pos);
    }
    
    // end marker
    uint32_t end_marker = 0x470DA31C;
    uint32_t end_size = 0;
    writer->write(writer, (uint8_t*)&end_marker, sizeof(end_marker));
    writer->write(writer, (uint8_t*)&end_size, sizeof(end_size));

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
  char* slot_key = ARENA_ALLOC_ARRAY(state.arena, char, str.size + 1);
  memcpy(slot_key, str.data, str.size);
  slot_key[str.size] = '\0';
  return slot_key;
}

static void compile_script(const char* path) {
    ng_pack_data script = ng_pack_data_from_file(path);
    if (!script.size) {
        printf("Failed to parse script: %s\n", path);
        return;
    }
    ng_string_t filename = NG_STRING(get_filename(path));
    cmp_compile(state.arena, filename, script);

    ng_string_t dir = get_dir(path);

    for (uint32_t i = 0; i < cmp_state.compiler.import_count; i++) {
        ng_string_t import_filename = cmp_state.compiler.imports[i];
        ng_string_t import_path = str_format(state.arena, "%.*s/%.*s", (int)dir.size, dir.data, (int)import_filename.size, import_filename.data);
        printf("Importing module: %.*s\n", import_filename.size, import_filename.data);
        script = ng_pack_data_from_file(to_c_string(import_path));
        cmp_compile(state.arena, import_filename, script);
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
    }

    return 0;
}

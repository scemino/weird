#include "nglib.h"
#include "stream.h"

#define NG_MAXFILES 2048
typedef struct ng_pack_writer {
    arena_t* arena;
    FILE* file;
    ng_string_t string_list[NG_MAX_STRINGS];
    uint16_t string_count;
    map_ng_pack_file_info_t files[NG_MAXFILES];
    uint32_t file_count;
} ng_pack_writer;

ng_pack_writer ng_pack_writer_init(arena_t* arena, const char* path) {
    ng_pack_writer writer;
    writer.arena = arena;
    writer.file = fopen(path, "wb");
    writer.file_count = 0;
    uint32_t header[2] = {0, 0};
    fwrite(header, sizeof(uint32_t), 2, writer.file);
    return writer;
}

void ng_pack_write(ng_pack_writer* writer, const char* entry, ng_pack_data data) {
    ng_pack_file_info info = {.offset = ftell(writer->file), .len = data.size};
    fwrite(data.data, sizeof(uint8_t), data.size, writer->file);
    writer->files[writer->file_count++] = (map_ng_pack_file_info_t){.key = strdup(entry), .value = info};
}

void ng_pack_write_file(ng_pack_writer* writer, const char* path) {
    const char *filename = get_filename(path);
    FILE* file = fopen(path, "rb"); // check if file exists and is readable
    fseek(file, 0, SEEK_END);
    size_t file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t *buffer = malloc(file_size);
    fread(buffer, sizeof(uint8_t), file_size, file);
    fclose(file);
    printf("Packing file: %s (size: %zu bytes)\n", filename, file_size);
    ng_pack_xor(buffer, file_size);
    ng_pack_data buf_data = (ng_pack_data){.data = buffer, .size = file_size};
    ng_pack_write(writer, filename, buf_data);
    free(buffer);
}

void ng_pack_write_value(ng_pack_writer* writer, ng_stream_writer* stream, ng_value_t value) {
    switch(value.type) {
        case NGNull: {
            uint8_t type = NG_PACK_NONE;
            stream->write(stream, &type, sizeof(uint8_t));
            break;
        }
        case NGFloat: {
            uint8_t type = NG_PACK_FLOAT;
            stream->write(stream, &type, sizeof(uint8_t));
            writer->string_list[writer->string_count] = str_format(writer->arena, "%f", ng_flt(value));
            uint16_t index = writer->string_count;
            stream->write(stream, (uint8_t*)&index, sizeof(uint16_t));
            writer->string_count++;
            break;
        }
        case NGInteger: {
            uint8_t type = NG_PACK_INTEGER;
            stream->write(stream, &type, sizeof(uint8_t));
            writer->string_list[writer->string_count] = str_format(writer->arena, "%lld", ng_int(value));
            uint16_t index = writer->string_count;
            stream->write(stream, (uint8_t*)&index, sizeof(uint16_t));
            writer->string_count++;
            break;
        }
        case NGString: {
            uint8_t type = NG_PACK_STRING;
            stream->write(stream, &type, sizeof(uint8_t));
            writer->string_list[writer->string_count] = ng_str(value);
            uint16_t index = writer->string_count;
            stream->write(stream, (uint8_t*)&index, sizeof(uint16_t));
            writer->string_count++;
            break;
        }
        case NGArray: {
            uint8_t type = NG_PACK_ARRAY;
            stream->write(stream, &type, sizeof(uint8_t));
            // Handle array elements here
            ng_array_t* arr = ng_arr(value);
            uint32_t count = ng_arr_count(arr);
            stream->write(stream, (uint8_t*)&count, sizeof(uint32_t));
            for (uint32_t i = 0; i < count; i++) {
                ng_pack_write_value(writer, stream, ng_arr_v(arr, i));
            }
            stream->write(stream, &type, sizeof(uint8_t));
            break;
        }
        case NGDictionary: {
            uint8_t type = NG_PACK_DICTIONARY;
            stream->write(stream, &type, sizeof(uint8_t));
            uint32_t dict_count = ng_dict_count(ng_dict(value));
            stream->write(stream, (uint8_t*)&dict_count, sizeof(uint32_t));
            for (uint32_t i = 0; i < dict_count; i++) {
                char* key = value.value.dictionary->map[i].key;
                NG_ASSERT(writer->string_count < NG_MAX_STRINGS && "Exceeded maximum number of strings in pack");
                writer->string_list[writer->string_count] = NG_STRING(key);
                uint16_t index = writer->string_count;
                stream->write(stream, (uint8_t*)&index, sizeof(uint16_t));
                writer->string_count++;
                ng_pack_write_value(writer, stream, ng_dict_get(ng_dict(value), key));
            }
            stream->write(stream, &type, sizeof(uint8_t));
            break;
        }
        default:
            NG_ASSERT(0 && "Unsupported value type for packing");
    }
}

void ng_pack_write_dict(ng_pack_writer* writer, ng_stream_writer* stream, ng_value_t value) {
    // write dictionary header
    uint32_t offset = stream->get_pos(stream);
    const uint32_t signature = 0x04030201;
    stream->write(stream, (uint8_t*)&signature, sizeof(signature));
    uint32_t tmp = 1; // string list marker
    stream->write(stream, (uint8_t*)&tmp, sizeof(tmp));
    tmp = 0; // string list offset placeholder
    stream->write(stream, (uint8_t*)&tmp, sizeof(tmp));
    writer->string_count = 0;
    
    // write dictionary content
    ng_pack_write_value(writer, stream, value);

    // update string list offset
    uint32_t string_list_offset = stream->get_pos(stream) - offset;
    stream->set_pos(stream, offset + sizeof(uint32_t) * 2);
    stream->write(stream, (uint8_t*)&string_list_offset, sizeof(string_list_offset));

    // write string offsets
    stream->set_pos(stream, string_list_offset + offset);
    const uint8_t string_list_offset_marker = NG_PACK_OFFSETS;
    stream->write(stream, &string_list_offset_marker, sizeof(uint8_t)); // placeholder for string list offset
    uint32_t str_offset = string_list_offset + 1 + 4 * writer->string_count + 4 + 1; // +1 for the NG_PACK_OFFSETS marker + 4 bytes for each string offset + 4 for the string list end marker
    for(uint32_t i = 0; i < writer->string_count; i++) {
        stream->write(stream, (uint8_t*)&str_offset, sizeof(str_offset));
        str_offset += writer->string_list[i].size + 1; // +1 for null terminator
    }
    const uint32_t string_list_end_marker = 0xFFFFFFFF;
    stream->write(stream, (uint8_t*)&string_list_end_marker, sizeof(uint32_t));
    const uint8_t data_marker = NG_PACK_DATA_MARKER;
    stream->write(stream, &data_marker, sizeof(data_marker));
    for(uint32_t i = 0; i < writer->string_count; i++) {
        stream->write(stream, writer->string_list[i].data, writer->string_list[i].size);
        uint8_t null_terminator = '\0';
        stream->write(stream, &null_terminator, 1); // null terminator
    }
}

void ng_pack_writer_finalize(ng_pack_writer* writer) {
    uint64_t pos = arena_pos(writer->arena);

    // create file entries table
    uint32_t offset = ftell(writer->file);
    ng_value_t arr_value = ng_array(writer->arena);
    for (uint32_t i = 0; i < writer->file_count; i++) {
        map_ng_pack_file_info_t file_info = writer->files[i];
        ng_value_t dict_file_info = ng_dictionary(writer->arena);
        ng_dict_set(writer->arena, ng_dict(dict_file_info), "filename", NG_STR(writer->arena, file_info.key));
        ng_dict_set(writer->arena, ng_dict(dict_file_info), "offset", ng_integer(file_info.value.offset));
        ng_dict_set(writer->arena, ng_dict(dict_file_info), "size", ng_integer(file_info.value.len));
        ng_arr_append(writer->arena, ng_arr(arr_value), dict_file_info);
    }

    ng_value_t dict = ng_dictionary(writer->arena);
    ng_dict_set(writer->arena, ng_dict(dict), "files", arr_value);

    // write dictionary into a buffer
    const uint32_t buffer_size = 128000;
    uint8_t* buffer = ARENA_ALLOC_ARRAY(writer->arena, uint8_t, buffer_size);
    ng_mem_stream_t mem_stream_ctx;
    ng_stream_writer mem_stream = ng_mem_stream(&mem_stream_ctx, buffer, buffer_size);
    
    ng_pack_write_dict(writer, &mem_stream, dict);
    ng_pack_xor(buffer, mem_stream_ctx.offset);

    // write data from buffer to file
    fwrite(buffer, 1, mem_stream_ctx.offset, writer->file);
    mem_stream.close(&mem_stream);

    // restore arena state to before writingthe pack, so that any temporary strings allocated during packing are discarded
    arena_restore(writer->arena, pos);

    // write table offset
    uint32_t offset_end = ftell(writer->file);
    uint32_t header[2] = {offset, offset_end - offset};
    fseek(writer->file, 0, SEEK_SET);
    fwrite(header, sizeof(uint32_t), 2, writer->file);
    fclose(writer->file);
}

int main(int argc, char **argv) {
    // if (argc == 2) {
    //     state.pack_path = argv[1];
    // } else {
    //     printf("Usage: unpack <pack_path>\n");
    //     return 1;
    // }

    arena_t *arena = arena_init(MB(6));
    state.arena = arena;

    // ng_packs_init(arena, state.pack_path);
    // ng_pack_data d =  ng_packs_read("BOYBRUSH_30002_de.lip");
    // ng_pack_iter iter = ng_packs_iter();
    // char* entry;
    // while((entry = ng_packs_next(&iter))) {
    //     printf("Found entry: %s\n", entry);
    //     ng_pack_data data = ng_packs_read(entry);
    //     FILE* file = fopen(entry, "wb");
    //     fwrite(data.data, 1, data.size, file);
    //     fclose(file);
    // }

    // ng_pack_writer writer = ng_pack_writer_init(arena, "../Weird.ggpack1a");
    // dir_t *dir = dir_open(".");
    // dir_entry_t *entry;
    // while ((entry = dir_read(dir))) {
    //     if (dir_is_file(entry)) {
    //         const char *dir_n = dir_name(entry);
    //         ng_pack_write_file(&writer, dir_n);
    //     }
    // }
    // dir_close(dir);
    // ng_pack_writer_finalize(&writer);

    ng_packs_init(arena, "..");
    ng_pack_iter iter = ng_packs_iter();
    char* entry;
    while((entry = ng_packs_next(&iter))) {
        printf("Found entry: %s\n", entry);
        ng_pack_data data = ng_packs_read(entry);
        FILE* file = fopen(entry, "wb");
        fwrite(data.data, 1, data.size, file);
        fclose(file);
    }

    return 0;
}

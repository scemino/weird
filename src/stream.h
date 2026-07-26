typedef struct ng_stream_writer {
    void (*write)(struct ng_stream_writer* stream, const uint8_t* data, size_t size);
    void (*close)(struct ng_stream_writer* stream); // TODO: to remove, should be handled by caller
    uint64_t (*get_pos)(struct ng_stream_writer* stream);
    void (*set_pos)(struct ng_stream_writer* stream, uint64_t pos);
    void* context;
} ng_stream_writer;

typedef struct ng_mem_stream_t {
    uint8_t* data;
    size_t offset;
    size_t size;
} ng_mem_stream_t;

static void ng_file_close(ng_stream_writer* stream) {
    FILE* file = (FILE*)stream->context;
    fclose(file);
}

static void ng_file_write(ng_stream_writer* stream, const uint8_t* data, size_t size) {
    FILE* file = (FILE*)stream->context;
    fwrite(data, 1, size, file);
}

static uint64_t ng_file_get_pos(ng_stream_writer* stream) {
    FILE* file = (FILE*)stream->context;
    return ftell(file);
}

static void ng_file_set_pos(ng_stream_writer* stream, uint64_t pos) {
    FILE* file = (FILE*)stream->context;
    fseek(file, pos, SEEK_SET);
}

ng_stream_writer ng_file_stream(arena_t* arena, const char* path) {
    ng_stream_writer stream;
    stream.context = fopen(path, "wb");
    stream.write = ng_file_write;
    stream.close = ng_file_close;
    stream.get_pos = ng_file_get_pos;
    stream.set_pos = ng_file_set_pos;
    return stream;
}

static void ng_mem_write(ng_stream_writer* stream, const uint8_t* data, size_t size) {
    ng_mem_stream_t* context = (ng_mem_stream_t*)stream->context;
    NG_ASSERT((context->offset + size) <= context->size && "Buffer overflow in memory stream");
    memcpy(context->data + context->offset, data, size);
    context->offset += size;
}

static void ng_mem_close(ng_stream_writer* stream) {
    // No resources to free for memory stream
}

static uint64_t ng_mem_get_pos(ng_stream_writer* stream) {
    ng_mem_stream_t* context = (ng_mem_stream_t*)stream->context;
    return context->offset;
}

static void ng_mem_set_pos(ng_stream_writer* stream, uint64_t pos) {
    ng_mem_stream_t* context = (ng_mem_stream_t*)stream->context;
    NG_ASSERT(pos <= context->size && "Position out of bounds in memory stream");
    context->offset = pos;
}

ng_stream_writer ng_mem_stream(ng_mem_stream_t* context, uint8_t* buffer, size_t size) {
    context->data = buffer;
    context->size = size;
    context->offset = 0;
    ng_stream_writer stream;
    stream.context = context;
    stream.write = ng_mem_write;
    stream.close = ng_mem_close;
    stream.get_pos = ng_mem_get_pos;
    stream.set_pos = ng_mem_set_pos;
    return stream;
}

static void write_uint8(ng_stream_writer* writer, uint8_t value) {
    writer->write(writer, &value, sizeof(value));
}

static void write_uint16(ng_stream_writer* writer, uint16_t value) {
    writer->write(writer, (uint8_t*)&value, sizeof(value));
}

static void write_uint32(ng_stream_writer* writer, uint32_t value) {
    writer->write(writer, (uint8_t*)&value, sizeof(value));
}

static void write_f32(ng_stream_writer* writer, float value) {
    writer->write(writer, (uint8_t*)&value, sizeof(value));
}

static void write_cstring(ng_stream_writer* writer, ng_string_t str) {
    writer->write(writer, str.data, str.size);
    uint8_t null = 0;
    writer->write(writer, &null, sizeof(null));
}
typedef struct ng_stream_writer_t {
	void (*write)(struct ng_stream_writer_t *stream, const uint8_t *data, size_t size);
	void (*close)(struct ng_stream_writer_t *stream); // TODO: to remove, should be handled by caller
	uint64_t (*get_pos)(struct ng_stream_writer_t *stream);
	void (*set_pos)(struct ng_stream_writer_t *stream, uint64_t pos);
	void *context;
} ng_stream_writer_t;

typedef struct ng_mem_stream_t {
	uint8_t *data;
	size_t offset;
	size_t size;
} ng_mem_stream_t;

static void ng_file_close(ng_stream_writer_t *stream) {
	FILE *file = (FILE *)stream->context;
	if (file) {
		fclose(file);
	}
	stream->context = NULL;
}

static void ng_file_write(ng_stream_writer_t *stream, const uint8_t *data, size_t size) {
	FILE *file = (FILE *)stream->context;
	if (!file) {
		return;
	}
	if (size > 0 && fwrite(data, 1, size, file) != size) {
		fprintf(stderr, "Failed to write %zu bytes to stream\n", size);
	}
}

static uint64_t ng_file_get_pos(ng_stream_writer_t *stream) {
	FILE *file = (FILE *)stream->context;
	if (!file) {
		return 0;
	}
	long pos = ftell(file);
	return pos < 0 ? 0 : (uint64_t)pos;
}

static void ng_file_set_pos(ng_stream_writer_t *stream, uint64_t pos) {
	FILE *file = (FILE *)stream->context;
	if (!file) {
		return;
	}
	if (fseek(file, (long)pos, SEEK_SET) != 0) {
		fprintf(stderr, "Failed to seek stream to %llu\n", (unsigned long long)pos);
	}
}

ng_stream_writer_t ng_file_stream(arena_t *arena, const char *path) {
	ng_stream_writer_t stream;
	stream.context = fopen(path, "wb");
	if (!stream.context) {
		fprintf(stderr, "Failed to open file for writing: %s\n", path);
	}
	stream.write = ng_file_write;
	stream.close = ng_file_close;
	stream.get_pos = ng_file_get_pos;
	stream.set_pos = ng_file_set_pos;
	return stream;
}

static void ng_mem_write(ng_stream_writer_t *stream, const uint8_t *data, size_t size) {
	ng_mem_stream_t *context = (ng_mem_stream_t *)stream->context;
	NG_ASSERT((context->offset + size) <= context->size && "Buffer overflow in memory stream");
	memcpy(context->data + context->offset, data, size);
	context->offset += size;
}

static void ng_mem_close(ng_stream_writer_t *stream) {
	// No resources to free for memory stream
}

static uint64_t ng_mem_get_pos(ng_stream_writer_t *stream) {
	ng_mem_stream_t *context = (ng_mem_stream_t *)stream->context;
	return context->offset;
}

static void ng_mem_set_pos(ng_stream_writer_t *stream, uint64_t pos) {
	ng_mem_stream_t *context = (ng_mem_stream_t *)stream->context;
	NG_ASSERT(pos <= context->size && "Position out of bounds in memory stream");
	context->offset = pos;
}

ng_stream_writer_t ng_mem_stream(ng_mem_stream_t *context, uint8_t *buffer, size_t size) {
	context->data = buffer;
	context->size = size;
	context->offset = 0;
	ng_stream_writer_t stream;
	stream.context = context;
	stream.write = ng_mem_write;
	stream.close = ng_mem_close;
	stream.get_pos = ng_mem_get_pos;
	stream.set_pos = ng_mem_set_pos;
	return stream;
}

static void write_uint8(ng_stream_writer_t *writer, uint8_t value) {
	writer->write(writer, &value, sizeof(value));
}

static void write_uint16(ng_stream_writer_t *writer, uint16_t value) {
	writer->write(writer, (uint8_t *)&value, sizeof(value));
}

static void write_uint32(ng_stream_writer_t *writer, uint32_t value) {
	writer->write(writer, (uint8_t *)&value, sizeof(value));
}

static void write_f32(ng_stream_writer_t *writer, float value) {
	writer->write(writer, (uint8_t *)&value, sizeof(value));
}

static void write_cstring(ng_stream_writer_t *writer, ng_string_t str) {
	writer->write(writer, str.data, str.size);
	uint8_t null = 0;
	writer->write(writer, &null, sizeof(null));
}

static stream_t stream_init(ng_pack_data_t data) {
	return (stream_t){.data = data, .pos = 0};
}

static void stream_seek(stream_t *s, int pos) { s->pos = pos; }

static uint8_t read_uint8(stream_t *s) {
	NG_ASSERT(s->pos < s->data.size);
	uint8_t result = *(uint8_t *)(s->data.data + s->pos);
	s->pos++;
	return result;
}

static uint16_t read_uint16(stream_t *s) {
	NG_ASSERT(s->pos + 2 <= s->data.size);
	uint16_t result;
	memcpy(&result, s->data.data + s->pos, sizeof result);
	s->pos += 2;
	return result;
}

static uint32_t read_uint32(stream_t *s) {
	NG_ASSERT(s->pos + 4 <= s->data.size);
	uint32_t result;
	memcpy(&result, s->data.data + s->pos, sizeof result);
	s->pos += 4;
	return result;
}

static int32_t read_int32(stream_t *s) {
	NG_ASSERT(s->pos + 4 <= s->data.size);
	int32_t result;
	memcpy(&result, s->data.data + s->pos, sizeof result);
	s->pos += 4;
	return result;
}

static const char *read_string(stream_t *s) {
	NG_ASSERT(s->pos < s->data.size);
	uint8_t *ptr = s->data.data + s->pos;
	uint32_t len = (uint32_t)strlen((const char *)ptr);
	s->pos += len + 1;
	return (const char *)ptr;
}
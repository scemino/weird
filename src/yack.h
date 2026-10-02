
static void stream_seek(stream_t *s, int pos) { s->pos = pos; }

static int32_t read_int32(stream_t *s) {
  NG_ASSERT(s->pos < s->data.size);
  int32_t result = *(int32_t *)(s->data.data + s->pos);
  s->pos += 4;
  return result;
}

static uint8_t read_uint8(stream_t *s) {
  NG_ASSERT(s->pos < s->data.size);
  uint8_t result = *(uint8_t *)(s->data.data + s->pos);
  s->pos++;
  return result;
}

static const char *yack_get_str(const yack_t *yack, int index) {
  NG_ASSERT((index < yack->num_strings) && (index >= 0));
  return yack->strings[index];
}


static void yack_parse(ng_pack_data data, yack_t *yack) {
  stream_t s = stream_init(data);
  if (read_uint32(&s) != 0xdce67800)
    return;
  uint32_t str_table_offset = read_uint32(&s);
  stream_seek(&s, str_table_offset);
  uint32_t str_table_marker =read_uint32(&s);
  if (str_table_marker != 0x42c3b4e9) {
    fprintf(stderr, "Invalid string table marker: 0x%08x\n", str_table_marker);
    exit(EXIT_FAILURE);
  }
  uint32_t count = read_uint32(&s);
  NG_ASSERT(count < NG_MAX_STRINGS);
  for (uint32_t i = 0; i < count; i++) {
    NG_ASSERT(yack->num_strings < YACK_MAX_STRINGS);
    yack->strings[yack->num_strings] = read_string(&s);
    yack->num_strings++;
  }
  stream_seek(&s, 8);
  while (1) {
    enum yack_opcode_t opcode = (enum yack_opcode_t)read_uint8(&s);
    if (!opcode)
      break;
    uint32_t line = read_uint32(&s);
    uint32_t flags = read_uint32(&s);
    uint8_t num_conditions = read_uint8(&s);
    NG_ASSERT(yack->num_statements < YACK_MAX_STATEMENTS);
    yack_statement_t* statement = &yack->statements[yack->num_statements];
    *statement = (yack_statement_t){.opcode = opcode,
                                    .line = line,
                                    .flags = flags,
                                    .num_conditions = num_conditions};
    for (int i = 0; i < num_conditions; i++) {
      uint32_t str_index = read_int32(&s);
      NG_ASSERT(str_index < (int32_t)yack->num_strings);
      statement->conditions[i] = str_index != -1 ? NG_STRING(yack->strings[str_index]) : (ng_string_t){0};
    }
    int32_t str_index = read_int32(&s);
    NG_ASSERT(str_index < (int32_t)yack->num_strings);
    statement->param1 = str_index != -1 ? NG_STRING(yack->strings[str_index]) : (ng_string_t){0};
    str_index = read_int32(&s);
    NG_ASSERT(str_index < (int32_t)yack->num_strings);
    statement->param2 = str_index != -1 ? NG_STRING(yack->strings[str_index]) : (ng_string_t){0};
    yack->num_statements++;
  }
}

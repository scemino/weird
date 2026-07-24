static const char *get_filename_ext(const char *filename) {
    const char *dot = strrchr(filename, '.');
    if(!dot || dot == filename) return "";
    return dot;
}

const char *get_filename(const char *filename) {
    const char *slash = strrchr(filename, '/');
    if(!slash) return filename;
    return slash + 1;
}

ng_string_t get_dir(const char *filename) {
    const char *slash = strrchr(filename, '/');
    if(!slash) return (ng_string_t){ .data = (uint8_t*)filename, .size = strlen(filename) };
    return (ng_string_t){ .data = (uint8_t*)filename, .size = (size_t)(slash - filename) };
}

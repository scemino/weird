static ng_string_t get_filename_ext(ng_string_t filename) {
    str_find_result_t dot = str_findr(filename, '.');
    if(!dot.found) return (ng_string_t){0, 0};
    return (ng_string_t){filename.data + dot.index, filename.size - dot.index};
}

const ng_string_t get_filename(ng_string_t filename) {
    str_find_result_t slash = str_findr(filename, '/');
    if(!slash.found) return (ng_string_t){0, 0};
    return (ng_string_t){filename.data + slash.index + 1, filename.size - slash.index - 1};
}

ng_string_t get_dir(ng_string_t filename) {
    str_find_result_t slash = str_findr(filename, '/');
    if(!slash.found) return (ng_string_t){0, 0};
    return (ng_string_t){ .data = filename.data, .size = slash.index };
}

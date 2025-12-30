static int32_t cmdDeleteImage(dink_thread_t *thread, uint32_t num_params) {
  // TODO:
  vm_push_null(thread);
  return 1;
}

void imagelib_init() {
    vm_add_native_func("deleteImage", 1, 1, cmdDeleteImage);
}
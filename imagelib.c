static int32_t cmdDeleteImage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdDeleteImage
  vm_push_null(thread);
  return 1;
}

static int32_t cmdIsImageValid(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdIsImageValid
  vm_push(thread, ng_integer(thread->vm->arena, 1));
  return 1;
}

static int32_t cmdCreateImage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdCreateImage
  ng_string_t sheet = ng_str(vm_get(thread, 0));
  ng_string_t image = ng_str(vm_get(thread, 1));
  ng_value_t* point = vm_get(thread, 2);
  vm_push_null(thread);
  return 1;
}

static int32_t cmdImageColor(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageColor
  return 0;
}

static int32_t cmdImageSort(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageSort
  return 0;
}

static int32_t cmdCreateButton(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdCreateButton
  vm_push_null(thread);
  return 1;
}

static int32_t cmdImageAlpha(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageAlpha
  return 0;
}

void imagelib_init(void) {
    vm_add_native_func("deleteImage", 1, 1, cmdDeleteImage);
    vm_add_native_func("isImageValid", 1, 1, cmdIsImageValid);
    vm_add_native_func("createImage", 0, 4, cmdCreateImage);
    vm_add_native_func("imageColor", 2, 2, cmdImageColor);
    vm_add_native_func("imageSort", 1, 2, cmdImageSort);
    vm_add_native_func("imageAlpha", 2, 2, cmdImageAlpha);
    vm_add_native_func("createButton", 4, 4, cmdCreateButton);
}

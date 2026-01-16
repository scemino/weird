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
  // ng_string_t sheet = ng_str(vm_get(thread, 0));
  // ng_string_t image = ng_str(vm_get(thread, 1));
  // ng_value_t* point = vm_get(thread, 2);
  vm_push_null(thread);
  return 1;
}

static int32_t cmdImageAt(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageAt
  if(num_params==1){
    vm_push(thread, ng_point(thread->vm->arena, 0, 0));
    return 1;
  } else {
    return 0;
  }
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

static int32_t cmdCreateTextImage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdCreateTextImage
  vm_push_null(thread);
  return 1;
}

static int32_t cmdImageAlpha(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageAlpha
  return 0;
}

static int32_t cmdImageParentChild(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageParentChild
  return 0;
}

static int32_t cmdImageAlphaFromTo(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageAlphaFromTo
  return 0;
}

static int32_t cmdIsSavegame(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdIsSavegame
  return 0;
}

static int32_t cmdImageScale(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageScale
  return 0;
}

static int32_t cmdImageRotate(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageRotate
  return 0;
}

static int32_t cmdImageHide(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageHide
  return 0;
}

static int32_t cmdImagePushPopFrozen(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImagePushPopFrozen
  return 0;
}

static int32_t cmdImagePushPopHidden(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImagePushPopHidden
  return 0;
}

static int32_t cmdImageSize(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdImageSize
  vm_push(thread, ng_point(thread->vm->arena, 1, 1));
  return 1;
}

static int32_t cmdCreateRectImage(dink_thread_t *thread, uint32_t num_params) {
  // TODO: cmdCreateRectImage
  vm_push_null(thread);
  return 1;
}

void imagelib_init(void) {
    vm_add_native_func("deleteImage", 1, 1, cmdDeleteImage);
    vm_add_native_func("isImageValid", 1, 1, cmdIsImageValid);
    vm_add_native_func("createImage", 0, 4, cmdCreateImage);
    vm_add_native_func("imageAt", 1, 3, cmdImageAt);
    vm_add_native_func("imageColor", 2, 2, cmdImageColor);
    vm_add_native_func("imageSort", 1, 2, cmdImageSort);
    vm_add_native_func("imageAlpha", 2, 2, cmdImageAlpha);
    vm_add_native_func("createButton", 4, 4, cmdCreateButton);
    vm_add_native_func("createTextImage", 3, 3, cmdCreateTextImage);
    vm_add_native_func("createRectImage", 3, 4, cmdCreateRectImage);
    vm_add_native_func("imageParentChild", 2, 2, cmdImageParentChild);
    vm_add_native_func("imageAlphaFromTo", 5, 5, cmdImageAlphaFromTo);
    vm_add_native_func("imageScale", 2, 3, cmdImageScale);
    vm_add_native_func("isSavegame", 1, 1, cmdIsSavegame);
    vm_add_native_func("imageRotate", 2, 2, cmdImageRotate);
    vm_add_native_func("imageHide", 2, 3, cmdImageHide);
    vm_add_native_func("imagePushPopFrozen", 1, 1, cmdImagePushPopFrozen);
    vm_add_native_func("imagePushPopHidden", 1, 1, cmdImagePushPopHidden);
    vm_add_native_func("imageSize", 1, 1, cmdImageSize);
}

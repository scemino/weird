static void dbg_init(void) {
}

static void dbg_draw(void) {
  igText("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / igGetIO()->Framerate, igGetIO()->Framerate);

  if (igBeginTable("Threads", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg)) {
    igTableSetupColumnEx("Type", 0, 40, 0);
    igTableSetupColumnEx("Id", 0, 100, 0);
    igTableSetupColumnEx("Name", 0, 200, 0);
    igTableSetupColumnEx("Filename", 0, 200, 0);
    igTableHeadersRow();
    for (size_t i = 0; i < state_vm.vm->threads.count; i++) {
        dink_thread_t* thread = &state_vm.vm->threads.data[i];
        if(thread->state == DEAD) continue;
        igTableNextRow();
        igTableNextColumn();
        igText("%s", thread->global ? "global" : "local");
        igTableNextColumn();
        igText("%5u", thread->id);
        igTableNextColumn();
        igText("%s", thread->func->func->name);
        igTableNextColumn();
        igText("%s:%u", thread->func->func->script_name, thread->func->pc);
    }
    igEndTable();
  }
}

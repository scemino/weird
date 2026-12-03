#ifdef __cplusplus
extern "C" {
#endif

bool backend_sdl3_imgui_init(SDL_Window *window, SDL_GPUDevice *device,
							 SDL_GPUTextureFormat format, SDL_GPUSampleCount samples);
bool backend_sdl3_imgui_event(const SDL_Event *event);
void backend_sdl3_imgui_frame(void);
void backend_sdl3_imgui_prepare(SDL_GPUCommandBuffer *commands);
void backend_sdl3_imgui_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass);
void backend_sdl3_imgui_shutdown(void);

#ifdef __cplusplus
}
#endif

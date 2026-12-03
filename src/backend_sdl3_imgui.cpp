#include <SDL3/SDL.h>
#include "imgui.h"
#include "../libs/imgui-sdl3/imgui_impl_sdl3.h"
#include "../libs/imgui-sdl3/imgui_impl_sdlgpu3.h"
#include "backend_sdl3_imgui.h"

extern "C" bool backend_sdl3_imgui_init(SDL_Window *window, SDL_GPUDevice *device,
										SDL_GPUTextureFormat format, SDL_GPUSampleCount samples) {
	ImGui::CreateContext();
	ImGui::GetIO().IniFilename = "imgui.ini";
	if (!ImGui_ImplSDL3_InitForSDLGPU(window))
		return false;
	ImGui_ImplSDLGPU3_InitInfo info = {};
	info.Device = device;
	info.ColorTargetFormat = format;
	info.MSAASamples = samples;
	return ImGui_ImplSDLGPU3_Init(&info);
}

extern "C" bool backend_sdl3_imgui_event(const SDL_Event *event) {
	ImGui_ImplSDL3_ProcessEvent(event);
	const ImGuiIO &io = ImGui::GetIO();
	return io.WantCaptureMouse || io.WantCaptureKeyboard;
}

extern "C" void backend_sdl3_imgui_frame(void) {
	ImGui_ImplSDLGPU3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();
}

extern "C" void backend_sdl3_imgui_prepare(SDL_GPUCommandBuffer *commands) {
	ImGui::Render();
	ImGui_ImplSDLGPU3_PrepareDrawData(ImGui::GetDrawData(), commands);
}

extern "C" void backend_sdl3_imgui_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass) {
	ImGui_ImplSDLGPU3_RenderDrawData(ImGui::GetDrawData(), commands, pass);
}

extern "C" void backend_sdl3_imgui_shutdown(void) {
	ImGui_ImplSDLGPU3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();
}

#pragma once
// chams.h — Main chams feature entry point for SunSet.

#include <cstdint>

class Memory;

// Initialize the GPU chams renderer and load all GLB mesh files.
// Must be called once after g_device / g_device_context are ready.
void Chams_Initialize();

// Shutdown and release all D3D resources.
void Chams_Shutdown();

// Render full 3D chams pass for all enemy players onto the active D3D11 render target.
// Must be called directly after ClearRenderTargetView and before ImGui_ImplDX11_RenderDrawData.
void Chams_RenderFrame(Memory& mem, uintptr_t client);

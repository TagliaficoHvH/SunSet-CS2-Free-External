#pragma once

#include "../../ImGui/imgui.h"

struct ID3D11Device;

void EspPreview_Initialize(ID3D11Device* device);
void EspPreview_Shutdown();
void DrawEspPreviewPopup(bool is_active, const ImVec2& menu_pos, const ImVec2& menu_size);

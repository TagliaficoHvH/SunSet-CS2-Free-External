#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d11.h>
#include <string>
#include <vector>
#include "../ImGui/imgui.h"
#include "types.h"

extern HWND g_gui_window;
extern ID3D11Device* g_device;
extern ID3D11DeviceContext* g_device_context;
extern IDXGISwapChain* g_swap_chain;
extern ID3D11RenderTargetView* g_render_target;
extern UINT g_pending_width;
extern UINT g_pending_height;
extern bool g_swap_chain_occluded;
extern float g_ui_scale;
extern ImVec2 g_menu_position;
extern int g_title_effect;
extern ImVec4 g_title_effect_color;
extern bool g_fatality_mouse_effect;
extern bool g_disable_animations;
extern bool g_sound_effects;
extern bool g_menu_effects[2];
extern float g_title_glow_intensity;
extern ImVec4 g_menu_accent;
extern ImVec4 g_menu_background_color;
extern ImVec4 g_sidebar_background_color;
extern ImVec4 g_child_background_color;
extern ImVec4 g_control_background_color;
extern ImVec4 g_popup_background_color;
extern ImVec4 g_line_color;
extern ImVec4 g_icon_color;
extern ImVec4 g_inactive_color;
extern ImVec4 g_normal_color;
extern ImVec4 g_checkbox_background_color;
extern ImVec4 g_checkbox_active_color;
extern ImVec4 g_checkbox_knob_color;
extern ImVec4 g_checkbox_disabled_particle_color;
extern ImVec4 g_slider_background_color;
extern ImVec4 g_slider_active_color;
extern ImVec4 g_slider_knob_color;
extern ImVec4 g_particle_color;
extern std::string g_watermark_username;
extern RECT g_child_scrollbar_rects[6];
extern bool g_child_scrollbar_visible[6];
extern RECT g_sidebar_scrollbar_rect;
extern bool g_sidebar_scrollbar_visible;
extern std::vector<ConfigEntry> g_configs;
extern int g_config_counter;
extern int g_renaming_config;
extern char g_rename_buf[64];
extern int g_icon_picker_config;

#include "SpectatorList.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../../../ImGui/imgui.h"
#include "../../../ImGui/imgui_internal.h"
#include "../../../cs/offsets/offsets.h"

struct SpectatorEntry {
    std::string name;
    int mode;
};

static bool g_dragging = false;
static float g_dragOffX = 0.0f, g_dragOffY = 0.0f;

static uintptr_t ResolveHandle(Memory& mem, uintptr_t entityList, uint32_t handle) {
    if (!entityList || !handle || handle == 0xFFFFFFFF) return 0;
    uintptr_t listEntry = mem.Read<uintptr_t>(entityList + 8LL * ((handle & 0x7FFF) >> 9) + 16);
    if (!listEntry) return 0;
    return mem.Read<uintptr_t>(listEntry + 0x70 * (handle & 0x1FF));
}

static uintptr_t ReadObserverServices(Memory& mem, uintptr_t pawn) {
    if (!pawn || !offset::m_pObserverServices) return 0;
    return mem.Read<uintptr_t>(pawn + offset::m_pObserverServices);
}

void RenderSpectatorList(Memory& mem, std::uintptr_t client) {
    if (!g_Settings.spectatorList.enabled) return;

    uintptr_t localPawn = mem.Read<uintptr_t>(client + offset::dwLocalPlayerPawn);
    uintptr_t localController = mem.Read<uintptr_t>(client + offset::dwLocalPlayerController);
    uintptr_t entityList = mem.Read<uintptr_t>(client + offset::dwEntityList);
    if (!entityList) return;

    uintptr_t localPlayerPawn = 0;
    if (localController && offset::m_hPlayerPawn) {
        uint32_t hp = mem.Read<uint32_t>(localController + offset::m_hPlayerPawn);
        localPlayerPawn = ResolveHandle(mem, entityList, hp);
    }

    std::vector<SpectatorEntry> spectators;

    for (int i = 1; i <= 64; i++) {
        uintptr_t listEntry = mem.Read<uintptr_t>(entityList + 8LL * ((i & 0x7FFF) >> 9) + 16);
        if (!listEntry) continue;

        uintptr_t controller = mem.Read<uintptr_t>(listEntry + 0x70 * (i & 0x1FF));
        if (!controller || controller == localController) continue;

        uintptr_t observerServices = 0;

        if (offset::m_hPawn) {
            uint32_t pawnHandle = mem.Read<uint32_t>(controller + offset::m_hPawn);
            observerServices = ReadObserverServices(mem, ResolveHandle(mem, entityList, pawnHandle));
        }
        if (!observerServices && offset::m_hPlayerPawn) {
            uint32_t pawnHandle = mem.Read<uint32_t>(controller + offset::m_hPlayerPawn);
            observerServices = ReadObserverServices(mem, ResolveHandle(mem, entityList, pawnHandle));
        }
        if (!observerServices && offset::m_hObserverPawn) {
            uint32_t obsHandle = mem.Read<uint32_t>(controller + offset::m_hObserverPawn);
            observerServices = ReadObserverServices(mem, ResolveHandle(mem, entityList, obsHandle));
        }
        if (!observerServices) continue;

        int observerMode = offset::m_iObserverMode
            ? mem.Read<int>(observerServices + offset::m_iObserverMode)
            : 0;
        if (observerMode <= 0) continue;

        uint32_t targetHandle = offset::m_hObserverTarget
            ? mem.Read<uint32_t>(observerServices + offset::m_hObserverTarget)
            : 0;
        uintptr_t targetPawn = ResolveHandle(mem, entityList, targetHandle);
        if (!targetPawn) continue;

        bool watchingUs = (localPawn && targetPawn == localPawn)
            || (localPlayerPawn && targetPawn == localPlayerPawn);
        if (!watchingUs) continue;

        uintptr_t namePtr = mem.Read<uintptr_t>(controller + offset::m_sSanitizedPlayerName);
        char nameBuf[128] = { 0 };
        if (namePtr)
            mem.ReadArray(namePtr, nameBuf, sizeof(nameBuf) - 1);
        if (nameBuf[0] == '\0')
            snprintf(nameBuf, sizeof(nameBuf), "Player %d", i);

        spectators.push_back({ nameBuf, observerMode });
    }

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (!dl) return;

    ImFont* font = ImGui::GetFont();
    if (!font) return;

    float dpi = ImGui::GetIO().DisplayFramebufferScale.x;
    if (dpi < 0.5f) dpi = 1.0f;

    float fontSize = 13.0f * dpi;
    float lineH = fontSize + 4.0f * dpi;
    float padX = 12.0f * dpi;
    float padY = 8.0f * dpi;
    float headerH = lineH + 4.0f * dpi;
    float r = 8.0f * dpi;

    float panelW = 180.0f * dpi;
    int rowCount = spectators.empty() ? 1 : (int)spectators.size();
    float panelH = padY + headerH + (float)rowCount * lineH + padY;

    float& posX = g_Settings.spectatorList.posX;
    float& posY = g_Settings.spectatorList.posY;
    if (posX <= 0.0f && posY <= 0.0f) {
        posX = 20.0f * dpi;
        posY = 200.0f * dpi;
    }

    ImVec2 pos(posX, posY);
    ImVec2 end(pos.x + panelW, pos.y + panelH);

    ImGuiIO& io = ImGui::GetIO();
    ImVec2 mouse = io.MousePos;
    bool hovered = (mouse.x >= pos.x && mouse.x <= end.x && mouse.y >= pos.y && mouse.y <= end.y);

    if (!g_dragging && hovered && io.MouseDown[0]) {
        g_dragging = true;
        g_dragOffX = mouse.x - pos.x;
        g_dragOffY = mouse.y - pos.y;
    }
    if (g_dragging) {
        if (io.MouseDown[0]) {
            posX = mouse.x - g_dragOffX;
            posY = mouse.y - g_dragOffY;
            pos = ImVec2(posX, posY);
            end = ImVec2(pos.x + panelW, pos.y + panelH);
        }
        else {
            g_dragging = false;
        }
    }

    ImU32 bgCol = IM_COL32(
        (int)(g_Settings.spectatorList.bgColor.x * 255),
        (int)(g_Settings.spectatorList.bgColor.y * 255),
        (int)(g_Settings.spectatorList.bgColor.z * 255),
        (int)(g_Settings.spectatorList.bgColor.w * 255)
    );
    ImU32 borderCol = IM_COL32(255, 255, 255, 20);
    ImU32 headerCol = IM_COL32(72, 235, 255, 200);
    ImU32 textCol = IM_COL32(
        (int)(g_Settings.spectatorList.textColor.r * 255),
        (int)(g_Settings.spectatorList.textColor.g * 255),
        (int)(g_Settings.spectatorList.textColor.b * 255),
        255
    );
    ImU32 dimTextCol = IM_COL32(150, 155, 165, 200);

    for (int i = 3; i >= 1; --i) {
        float off = i * 2.0f * dpi;
        dl->AddRectFilled(ImVec2(pos.x + off, pos.y + off), ImVec2(end.x + off, end.y + off),
            IM_COL32(0, 0, 0, (int)(15 * (1.0f - i * 0.2f))), r);
    }

    dl->AddRectFilled(pos, end, bgCol, r);
    dl->AddRect(pos, end, borderCol, r, ImDrawFlags_RoundCornersAll, 1.0f);

    float barX = pos.x + padX;
    float barTop = pos.y + padY;
    float barBot = pos.y + padY + headerH;
    dl->AddRectFilled(ImVec2(barX, barTop), ImVec2(barX + 2.5f * dpi, barBot), headerCol, 1.5f * dpi);

    char headerText[64];
    snprintf(headerText, sizeof(headerText), "SPECTATORS (%d)", (int)spectators.size());
    dl->AddText(font, fontSize, ImVec2(barX + 8.0f * dpi, barTop + 2.0f * dpi), headerCol, headerText);

    float entryY = pos.y + padY + headerH + 2.0f * dpi;
    if (spectators.empty()) {
        dl->AddText(font, fontSize, ImVec2(pos.x + padX + 8.0f * dpi, entryY), dimTextCol, "None");
        return;
    }

    for (size_t i = 0; i < spectators.size(); i++) {
        float entryX = pos.x + padX + 8.0f * dpi;

        dl->AddText(font, fontSize, ImVec2(entryX + 1.0f, entryY + 1.0f), IM_COL32(0, 0, 0, 80), spectators[i].name.c_str());
        dl->AddText(font, fontSize, ImVec2(entryX, entryY), textCol, spectators[i].name.c_str());

        if (g_Settings.spectatorList.showMode) {
            const char* modeStr = "";
            switch (spectators[i].mode) {
            case 1: modeStr = "[1st]"; break;
            case 2: modeStr = "[3rd]"; break;
            case 4: modeStr = "[Free]"; break;
            case 5: modeStr = "[Chase]"; break;
            case 6: modeStr = "[PoV]"; break;
            default: modeStr = ""; break;
            }
            if (modeStr[0] != '\0') {
                ImVec2 nameSz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, spectators[i].name.c_str());
                dl->AddText(font, fontSize * 0.85f, ImVec2(entryX + nameSz.x + 6.0f * dpi, entryY + 1.0f), dimTextCol, modeStr);
            }
        }

        entryY += lineH;
    }
}

#include "misc_page.h"
#include "../app_context.h"
#include "../draw_helpers.h"
#include "../ui_widgets.h"
#include "page_helpers.h"
#include "../../cs/settings/Settings.h"
#include "../../legit/misc/HitSound/HitSound.h"
#include "../spotify/SpotifyOverlay.h"
#include "../spotify/SpotifyService.h"
#include <algorithm>
#include <cstdio>

void DrawMiscPage()
{
    static int selected_subtab = 0;
    constexpr const char* subtabs[] = { "General", "Movement", "Display", "Social", "Audio", "Spotify" };
    ui::SubTabs("Misc subtabs", &selected_subtab, subtabs, IM_ARRAYSIZE(subtabs), g_menu_accent);

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(10.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, g_child_background_color);

    if (ImGui::BeginTable("##misc_columns", 2,
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings,
        ImVec2(0.0f, 0.0f)))
    {
        const float col_height = ImGui::GetContentRegionAvail().y - 6.0f;

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);

        if (selected_subtab == 0)
        {
            BeginCard("##misc_general", "General", SidebarIcon::Miscellaneous, ImVec2(0.0f, col_height));
            ui::Checkbox("No flash", &g_Settings.misc.noFlash, g_menu_accent);
            ui::Checkbox("No smoke", &g_Settings.misc.noSmoke, g_menu_accent);
            ui::Checkbox("Fake angles", &g_Settings.misc.fakeAngles, g_menu_accent);
            ui::Checkbox("Auto accept", &g_Settings.misc.autoAccept, g_menu_accent);
            ui::Checkbox("Stream proof", &g_Settings.streamProof.enabled, g_menu_accent);
            ui::SliderFloat("Target FPS", &g_Settings.misc.targetFPS, 30.0f, 500.0f, g_menu_accent, "%.0f");
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##misc_smartweapons", "Smart Weapons", SidebarIcon::Combat, ImVec2(0.0f, 0.0f));
            {
                int qs_key = static_cast<int>(g_Settings.smartWeapons.quickSwitch.key);
                ui::Checkbox("Quick Switch", &g_Settings.smartWeapons.quickSwitch.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &qs_key, nullptr, "Quick Switch");
                g_Settings.smartWeapons.quickSwitch.key = static_cast<ImGuiKey>(qs_key);
            }
            {
                int fr_key = static_cast<int>(g_Settings.smartWeapons.fastReload.key);
                ui::Checkbox("Fast Reload", &g_Settings.smartWeapons.fastReload.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &fr_key, nullptr, "Fast Reload");
                g_Settings.smartWeapons.fastReload.key = static_cast<ImGuiKey>(fr_key);
            }
            if (ui::Button("Configure binds", ImVec2(0.0f, 28.0f), g_menu_accent))
                ImGui::OpenPopup("##smartweapons_bind_config");

            ImVec2 center = ImGui::GetMainViewport()->GetCenter();
            ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(320.0f, 0.0f));
            if (ImGui::BeginPopupModal("##smartweapons_bind_config", nullptr,
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar))
            {
                ImGui::TextColored(g_menu_accent, "Weapon Binds");
                ImGui::TextDisabled("Match your in-game slots");
                ImGui::Spacing();

                int mode_dummy = 0;
                ui::Keybind("Knife key", &g_Settings.smartWeapons.knifeKey, &mode_dummy, g_menu_accent);
                ui::Keybind("Primary key", &g_Settings.smartWeapons.primaryKey, &mode_dummy, g_menu_accent);
                ui::Keybind("Secondary key", &g_Settings.smartWeapons.secondaryKey, &mode_dummy, g_menu_accent);

                ImGui::Spacing();
                if (ui::Button("Done", ImVec2(0.0f, 28.0f), g_menu_accent))
                    ImGui::CloseCurrentPopup();

                ImGui::EndPopup();
            }

            ImGui::TextDisabled("Match your in-game weapon binds");
            EndCard(1);

            BeginCard("##misc_antiafk", "Anti-AFK Kick", SidebarIcon::Miscellaneous, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable", &g_Settings.antiAfk.enabled, g_menu_accent);
            ui::SliderInt("Interval (sec)", &g_Settings.antiAfk.intervalSeconds, 2, 60, g_menu_accent);
            ui::Checkbox("In-game only", &g_Settings.antiAfk.inGameOnly, g_menu_accent);
            EndCard(2);
        }
        else if (selected_subtab == 1)
        {
            BeginCard("##misc_movement", "Movement", SidebarIcon::Movement, ImVec2(0.0f, 0.0f));
            ui::JumpKeySelector("Jump key", &g_Settings.misc.movementJumpKey, g_menu_accent);
            ImGui::TextDisabled("Match your in-game jump bind");
            EndCard(0);

            BeginCard("##misc_bhop", "Bunny Hop", SidebarIcon::Movement, ImVec2(0.0f, 0.0f));
            {
                int bhop_key = static_cast<int>(g_Settings.bhop.key);
                ui::Checkbox("Enable", &g_Settings.bhop.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &bhop_key, nullptr, "BunnyHop");
                g_Settings.bhop.key = static_cast<ImGuiKey>(bhop_key);
            }
            ui::SliderInt("Delay (ms)", &g_Settings.bhop.delayMs, 0, 50, g_menu_accent);
            EndCard(1);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##jumpthrow", "Jump Throw", SidebarIcon::Movement, ImVec2(0.0f, 0.0f));
            {
                int jt_key = static_cast<int>(g_Settings.misc.jumpThrowKey);
                ui::Checkbox("Enable", &g_Settings.misc.jumpThrow, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &jt_key, nullptr, "JumpThrow");
                g_Settings.misc.jumpThrowKey = static_cast<ImGuiKey>(jt_key);
            }
            EndCard(2);

            BeginCard("##edgejump", "Edge Jump", SidebarIcon::Movement, ImVec2(0.0f, 0.0f));
            {
                int ej_key = static_cast<int>(g_Settings.edgeJump.key);
                int ej_mode = std::clamp(g_Settings.edgeJump.mode, 0, 2);
                ui::Checkbox("Enable", &g_Settings.edgeJump.enabled, g_menu_accent,
                    ui::CheckboxIcon::None, nullptr, &ej_key, &ej_mode, "EdgeJump");
                g_Settings.edgeJump.key = static_cast<ImGuiKey>(ej_key);
                g_Settings.edgeJump.mode = ej_mode;
            }
            ui::Checkbox("Duck in air", &g_Settings.edgeJump.duckInAir, g_menu_accent);
            if (g_Settings.edgeJump.duckInAir) {
                ui::JumpKeySelector("Duck key", &g_Settings.edgeJump.duckKey, g_menu_accent);
                ImGui::TextDisabled("Match your in-game duck bind");
            }
            EndCard(3);
        }
        else if (selected_subtab == 2)
        {
            BeginCard("##watermark", "Watermark", SidebarIcon::Miscellaneous, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &g_Settings.misc.watermark, g_menu_accent);
            ui::Checkbox("Show FPS", &g_Settings.misc.watermarkShowFPS, g_menu_accent);
            ui::Checkbox("Show ping", &g_Settings.misc.watermarkShowPing, g_menu_accent);
            ui::Checkbox("Show time", &g_Settings.misc.watermarkShowTime, g_menu_accent);
            ui::Checkbox("Show username", &g_Settings.misc.watermarkShowUsername, g_menu_accent);
            ui::SliderFloat("Transparency", &g_Settings.misc.watermarkTransparency, 0.0f, 1.0f, g_menu_accent, "%.2f");
            ImVec4 bg = g_Settings.watermarkTheme.background;
            if (ui::ColorPicker("Background", &bg, g_menu_accent))
                g_Settings.watermarkTheme.background = bg;
            ImVec4 accent = g_Settings.watermarkTheme.accent;
            if (ui::ColorPicker("Accent", &accent, g_menu_accent))
                g_Settings.watermarkTheme.accent = accent;
            ui::SliderFloat("Position X", &g_Settings.watermarkPos.x, 0.0f, g_Settings.screen.width, g_menu_accent, "%.0f");
            ui::SliderFloat("Position Y", &g_Settings.watermarkPos.y, 0.0f, g_Settings.screen.height, g_menu_accent, "%.0f");
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##keybind_indicator", "Keybind Indicator", SidebarIcon::Miscellaneous, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &g_Settings.misc.keybindIndicator, g_menu_accent);
            ImVec4 kbg = g_Settings.keybindTheme.background;
            if (ui::ColorPicker("Background", &kbg, g_menu_accent))
                g_Settings.keybindTheme.background = kbg;
            ImVec4 kag = g_Settings.keybindTheme.accent;
            if (ui::ColorPicker("Accent", &kag, g_menu_accent))
                g_Settings.keybindTheme.accent = kag;
            ui::SliderFloat("Position X", &g_Settings.keybindPos.x, 0.0f, g_Settings.screen.width, g_menu_accent, "%.0f");
            ui::SliderFloat("Position Y", &g_Settings.keybindPos.y, 0.0f, g_Settings.screen.height, g_menu_accent, "%.0f");
            EndCard(1);
        }
        else if (selected_subtab == 3)
        {
            BeginCard("##discord", "Discord RPC", SidebarIcon::Miscellaneous, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &g_Settings.discord.enabled, g_menu_accent);
            ImGui::TextDisabled("Requires a valid Discord Application Client ID (18+ digits).");
            ui::Checkbox("Show elapsed", &g_Settings.discord.showElapsed, g_menu_accent);
            ui::Checkbox("Show state", &g_Settings.discord.showState, g_menu_accent);
            ui::InputText("Client ID", g_Settings.discord.clientId, sizeof(g_Settings.discord.clientId), g_menu_accent);
            ui::InputText("Details", g_Settings.discord.details, sizeof(g_Settings.discord.details), g_menu_accent);
            ui::InputText("State", g_Settings.discord.state, sizeof(g_Settings.discord.state), g_menu_accent);
            ui::InputText("Large image", g_Settings.discord.largeImage, sizeof(g_Settings.discord.largeImage), g_menu_accent);
            ui::InputText("Large text", g_Settings.discord.largeText, sizeof(g_Settings.discord.largeText), g_menu_accent);
            ui::InputText("Small image", g_Settings.discord.smallImage, sizeof(g_Settings.discord.smallImage), g_menu_accent);
            ui::InputText("Small text", g_Settings.discord.smallText, sizeof(g_Settings.discord.smallText), g_menu_accent);
            EndCard(0);
        }
        else if (selected_subtab == 4)
        {
            BeginCard("##hitsound", "Hit Sound", SidebarIcon::Miscellaneous, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable hit sound", &g_Settings.hitSound.hitSoundEnabled, g_menu_accent);
            ui::Combo("Hit sound", &g_Settings.hitSound.hitSoundIndex, kHitSoundNames, kHitSoundCount, g_menu_accent);
            if (ui::Button("Preview hit sound", ImVec2(0.0f, 28.0f), g_menu_accent))
                PlayHitSound(g_Settings.hitSound.hitSoundIndex);
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            BeginCard("##killsound", "Kill Sound", SidebarIcon::Miscellaneous, ImVec2(0.0f, 0.0f));
            ui::Checkbox("Enable kill sound", &g_Settings.hitSound.killSoundEnabled, g_menu_accent);
            ui::Combo("Kill sound", &g_Settings.hitSound.killSoundIndex, kHitSoundNames, kHitSoundCount, g_menu_accent);
            if (ui::Button("Preview kill sound", ImVec2(0.0f, 28.0f), g_menu_accent))
                PlayKillSound(g_Settings.hitSound.killSoundIndex);
            EndCard(1);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            BeginCard("##sound_volume", "Volume", SidebarIcon::Miscellaneous, ImVec2(0.0f, 0.0f));
            ui::SliderFloat("Volume", &g_Settings.hitSound.volume, 0.0f, 1.0f, g_menu_accent, "%.2f");
            EndCard(2);
        }
        else if (selected_subtab == 5)
        {
            const float half_height = (col_height - 10.0f) * 0.5f;

            BeginCard("##spotify_overlay", "Spotify Overlay", SidebarIcon::Miscellaneous, ImVec2(0.0f, col_height));
            ui::Checkbox("Enable", &SpotifyOverlay::g_enabled, g_menu_accent);
            ui::Checkbox("Show in menu", &SpotifyOverlay::g_showInMenu, g_menu_accent);
            ui::Checkbox("Only when playing", &SpotifyOverlay::g_showOnlyWhenPlaying, g_menu_accent);
            ui::Checkbox("Show album art", &SpotifyOverlay::g_showAlbumArt, g_menu_accent);
            ui::Checkbox("Protruding art", &SpotifyOverlay::g_protrudingArt, g_menu_accent);
            ui::Checkbox("Show controls", &SpotifyOverlay::g_showControls, g_menu_accent);
            ui::Checkbox("Show lyrics", &SpotifyOverlay::g_showLyrics, g_menu_accent);
            ui::Checkbox("Karaoke effect", &SpotifyOverlay::g_karaokeEffect, g_menu_accent);
            ui::Checkbox("Smooth scroll", &SpotifyOverlay::g_smoothScroll, g_menu_accent);
            EndCard(0);

            ImGui::TableSetColumnIndex(1);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::BeginChild("##spotify_column", ImVec2(0.0f, col_height), ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();

            BeginCard("##spotify_settings", "Spotify Settings", SidebarIcon::Miscellaneous, ImVec2(0.0f, half_height));
            ui::SliderFloat("Scale", &SpotifyOverlay::g_scale, 0.70f, 1.50f, g_menu_accent, "%.2fx");
            ui::SliderFloat("Lyric offset", &SpotifyOverlay::g_lyricOffsetMs, -5000.0f, 5000.0f, g_menu_accent, "%.0f ms");
            if (ui::Button("Reset position", ImVec2(0.0f, 28.0f), g_menu_accent))
                SpotifyOverlay::ResetPosition();
            EndCard(1);

            BeginCard("##spotify_status", "Playback Status", SidebarIcon::Miscellaneous, ImVec2(0.0f, half_height));
            auto state = SpotifyService::GetState();
            if (state.has_media)
            {
                ImGui::Text("Now Playing:");
                ImGui::SameLine();
                float wrap_x = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
                ImGui::PushTextWrapPos(wrap_x);
                ImGui::TextColored(g_menu_accent, "%s", state.title.c_str());
                ImGui::PopTextWrapPos();

                ImGui::Text("Artist:");
                ImGui::SameLine();
                wrap_x = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
                ImGui::PushTextWrapPos(wrap_x);
                ImGui::TextColored(g_inactive_color, "%s", state.artist.c_str());
                ImGui::PopTextWrapPos();
            }
            else
            {
                ImGui::TextColored(g_inactive_color, "No active Spotify media");
            }
            EndCard(2);

            ImGui::EndChild();
        }

        ImGui::EndTable();
    }

    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleVar();
}

#include "configs_page.h"
#include "../app_context.h"
#include "../draw_helpers.h"
#include "../icon_table.h"
#include "../ui_widgets.h"
#include "../../cs/configmanager/ConfigManager.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <shellapi.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

struct IconOption { SidebarIcon icon; const char* name; };
static constexpr IconOption icon_options[] = {
    { SidebarIcon::Home, "Home" },
    { SidebarIcon::Settings, "Settings" },
    { SidebarIcon::User, "User" },
    { SidebarIcon::Combat, "Combat" },
    { SidebarIcon::Visuals, "Visuals" },
    { SidebarIcon::Movement, "Movement" },
    { SidebarIcon::Players, "Players" },
    { SidebarIcon::World, "World" },
    { SidebarIcon::Miscellaneous, "Miscellaneous" },
    { SidebarIcon::Configs, "Configs" },
    { SidebarIcon::Lua, "Code" },
    { SidebarIcon::Bell, "Bell" },
    { SidebarIcon::Shield, "Shield" },
    { SidebarIcon::Star, "Star" },
    { SidebarIcon::Bolt, "Bolt" },
};

static std::string StripExtension(const std::string& name)
{
    std::size_t pos = name.rfind('.');
    if (pos != std::string::npos)
        return name.substr(0, pos);
    return name;
}

static void RefreshConfigsFromDisk()
{
    g_ConfigManager.RefreshConfigList();
    const auto& files = g_ConfigManager.GetConfigFiles();
    g_configs.clear();
    int index = 0;
    for (const auto& file : files)
    {
        ConfigEntry entry{};
        std::snprintf(entry.name, sizeof(entry.name), "%s", StripExtension(file).c_str());
        entry.icon = SidebarIcon::Configs;
        entry.loaded = false;

        std::error_code ec;
        auto write_time = fs::last_write_time(
            fs::path(g_ConfigManager.GetConfigDirectory()) / file, ec);
        if (!ec)
        {
            auto sctp = write_time - std::filesystem::file_time_type::clock::now()
                + std::chrono::system_clock::now();
            std::time_t tt = std::chrono::system_clock::to_time_t(sctp);
            std::tm local_tm{};
            localtime_s(&local_tm, &tt);
            std::snprintf(entry.date, sizeof(entry.date), "%02d/%02d/%04d",
                local_tm.tm_mday, local_tm.tm_mon + 1, local_tm.tm_year + 1900);
        }

        g_configs.push_back(entry);
        ++index;
    }
    g_config_counter = static_cast<int>(files.size());
}

static std::string ConfigNameToPath(const char* name)
{
    return g_ConfigManager.GetConfigDirectory() + "\\" + StripExtension(name) + ".json";
}

static void CopyToClipboard(const std::string& text)
{
    if (text.empty())
        return;
    if (!OpenClipboard(nullptr))
        return;
    EmptyClipboard();
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (hMem)
    {
        char* pMem = static_cast<char*>(GlobalLock(hMem));
        if (pMem)
        {
            std::memcpy(pMem, text.data(), text.size());
            pMem[text.size()] = '\0';
            GlobalUnlock(hMem);
            SetClipboardData(CF_TEXT, hMem);
        }
    }
    CloseClipboard();
}

void DrawConfigsPage()
{
    static bool initialized = false;
    if (!initialized)
    {
        RefreshConfigsFromDisk();
        initialized = true;
    }

    static int pending_delete = -1;
    static bool open_delete_modal = false;
    static std::string pending_delete_name;
    static std::string deleted_config_name;
    static double notification_started = -10.0;
    static int loading_config = -1;
    static double config_load_started = 0.0;

    if (loading_config >= 0 &&
        (g_disable_animations || ImGui::GetTime() - config_load_started >= 0.85))
    {
        if (loading_config < static_cast<int>(g_configs.size()))
        {
            for (ConfigEntry& config : g_configs)
                config.loaded = false;
            g_configs[loading_config].loaded = true;
        }
        loading_config = -1;
    }

    const ImVec2 page_position = ImGui::GetWindowPos();
    const ImVec2 page_size = ImGui::GetWindowSize();
    const float title_line_h = ImGui::GetTextLineHeight();
    const ImVec2 title_pos = ImGui::GetCursorScreenPos();
    DrawIcon(ImGui::GetWindowDrawList(), SidebarIcon::Configs,
        ImVec2(title_pos.x + 7.0f, title_pos.y + title_line_h * 0.5f), 14.0f,
        ImGui::ColorConvertFloat4ToU32(g_icon_color));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 22.0f);
    ImGui::TextUnformatted("Configs");
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - 80.0f);
    if (ui::Button("Create", ImVec2(80.0f, 26.0f), g_menu_accent,
        ui::ButtonStyle::Primary))
    {
        g_config_counter++;
        ConfigEntry entry{};
        std::snprintf(entry.name, sizeof(entry.name), "Config %d", g_config_counter);
        SYSTEMTIME local_time{};
        GetLocalTime(&local_time);
        std::snprintf(entry.date, sizeof(entry.date), "%02u/%02u/%04u",
            static_cast<unsigned>(local_time.wDay),
            static_cast<unsigned>(local_time.wMonth),
            static_cast<unsigned>(local_time.wYear));
        entry.icon = SidebarIcon::Configs;
        entry.loaded = false;
        g_configs.push_back(entry);
        g_ConfigManager.SaveConfig(ConfigNameToPath(entry.name));
    }

    ImGui::Dummy(ImVec2(0.0f, 10.0f));

    for (int i = 0; i < static_cast<int>(g_configs.size()); ++i)
    {
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7.0f);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, g_child_background_color);
        ImGui::BeginChild(
            ("##config_" + std::to_string(i)).c_str(),
            ImVec2(0.0f, 60.0f), ImGuiChildFlags_AlwaysUseWindowPadding,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        const ImVec2 child_pos = ImGui::GetWindowPos();
        const ImVec2 child_size = ImGui::GetWindowSize();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float center_y = child_pos.y + child_size.y * 0.5f;

        ImVec2 icon_center(child_pos.x + 25.0f, center_y);
        ImVec2 icon_min(icon_center.x - 12.0f, icon_center.y - 12.0f);
        ImVec2 icon_max(icon_center.x + 12.0f, icon_center.y + 12.0f);
        ImGui::SetCursorScreenPos(icon_min);
        ImGui::InvisibleButton(("##icon" + std::to_string(i)).c_str(),
            ImVec2(icon_max.x - icon_min.x, icon_max.y - icon_min.y));
        bool icon_clicked = ImGui::IsItemClicked();
        DrawIcon(dl, g_configs[i].icon,
            icon_center, 14.0f, ImGui::ColorConvertFloat4ToU32(g_icon_color));

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 8.0f));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

        if (icon_clicked && g_icon_picker_config != i)
        {
            g_icon_picker_config = i;
            ImGui::SetNextWindowPos(ImVec2(child_pos.x, child_pos.y + child_size.y + 4.0f));
            ImGui::OpenPopup("##icon_picker");
        }
        else if (icon_clicked && g_icon_picker_config == i)
        {
            g_icon_picker_config = -1;
        }

        ImGui::PushID(i);
        if (ImGui::BeginPopup("##icon_picker"))
        {
            const float cell = 30.0f;
            const int cols = 5;
            for (int j = 0; j < IM_ARRAYSIZE(icon_options); ++j)
            {
                int col = j % cols;
                if (col > 0)
                    ImGui::SameLine(0.0f, 4.0f);

                bool selected = (g_configs[i].icon == icon_options[j].icon);
                ImVec4 bg = selected
                    ? ImVec4(0.0f, 0.616f, 1.0f, 0.3f)
                    : ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
                ImVec4 bg_h = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);

                ImGui::PushStyleColor(ImGuiCol_Button, bg);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, bg_h);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, bg);

                std::string uid = "##ic" + std::to_string(i) + "_" + std::to_string(j);
                if (ImGui::Button(uid.c_str(), ImVec2(cell, cell)))
                {
                    g_configs[i].icon = icon_options[j].icon;
                    g_icon_picker_config = -1;
                }

                ImVec2 p = ImGui::GetItemRectMin();
                ImVec2 s = ImGui::GetItemRectSize();
                DrawIcon(ImGui::GetWindowDrawList(), icon_options[j].icon,
                    ImVec2(p.x + s.x * 0.5f, p.y + s.y * 0.5f),
                    14.0f, ImGui::ColorConvertFloat4ToU32(g_icon_color));

                ImGui::PopStyleColor(3);
            }
            ImGui::EndPopup();
        }
        else if (g_icon_picker_config == i)
        {
            g_icon_picker_config = -1;
        }
        ImGui::PopID();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);

        if (g_renaming_config == i)
        {
            if (g_rename_buf[0] == '\0')
            {
                std::snprintf(g_rename_buf, sizeof(g_rename_buf), "%s", g_configs[i].name);
                ImGui::SetKeyboardFocusHere();
            }
            ImGui::SetCursorScreenPos(ImVec2(child_pos.x + 40.0f, center_y - 12.0f));
            ui::InputText("##rename", g_rename_buf, sizeof(g_rename_buf), g_menu_accent,
                200.0f, ImGuiInputTextFlags_EnterReturnsTrue);

            if (ImGui::IsItemDeactivated() || ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                if (g_rename_buf[0] != '\0')
                {
                    std::string old_name = g_configs[i].name;
                    std::snprintf(g_configs[i].name, sizeof(g_configs[i].name), "%s", g_rename_buf);
                    g_ConfigManager.DeleteConfig(old_name);
                    g_ConfigManager.SaveConfig(ConfigNameToPath(g_configs[i].name));
                }
                g_renaming_config = -1;
            }
        }
        else
        {
            const char* name = g_configs[i].name;
            ImVec2 name_size = ImGui::CalcTextSize(name);
            ImVec2 name_min(child_pos.x + 40.0f, center_y - name_size.y * 0.5f);
            ImVec2 name_max(name_min.x + name_size.x, name_min.y + name_size.y);
            ImGui::SetCursorScreenPos(name_min);
            ImGui::InvisibleButton(("##name" + std::to_string(i)).c_str(),
                ImVec2(name_max.x - name_min.x, name_max.y - name_min.y));
            if (ImGui::IsItemClicked())
            {
                g_renaming_config = i;
                g_rename_buf[0] = '\0';
            }
            dl->AddText(name_min, IM_COL32_WHITE, name);

            ImVec2 date_size = ImGui::CalcTextSize(g_configs[i].date);
            dl->AddText(ImVec2(name_max.x + 12.0f, center_y - date_size.y * 0.5f),
                ImGui::ColorConvertFloat4ToU32(g_inactive_color), g_configs[i].date);
        }

        const ImVec2 btn_size(26.0f, 26.0f);
        ImFont* icon_font = ImGui::GetFont();
        const float icon_sz = 12.0f;
        const float buttons_total_w = 4 * 26.0f + 3 * 4.0f + 6.0f + 70.0f;
        float btn_x = child_pos.x + child_size.x - buttons_total_w - 16.0f;

        auto draw_button_icon = [&](const char* glyph, ImVec4 normal, ImVec4 hover, ImVec4 active, const char* id)
        {
            ImGui::SetCursorScreenPos(ImVec2(btn_x, center_y - btn_size.y * 0.5f));
            ImGui::PushStyleColor(ImGuiCol_Button, normal);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, active);
            bool clicked = ImGui::Button(id, btn_size);
            ImVec2 p = ImGui::GetItemRectMin();
            ImVec2 s = ImGui::GetItemRectSize();
            ImVec2 glyph_size = icon_font->CalcTextSizeA(icon_sz, 1000.0f, 0.0f, glyph);
            ImGui::GetWindowDrawList()->AddText(icon_font, icon_sz,
                ImVec2(p.x + (s.x - glyph_size.x) * 0.5f, p.y + (s.y - glyph_size.y) * 0.5f),
                ImGui::ColorConvertFloat4ToU32(g_icon_color), glyph);
            ImGui::PopStyleColor(3);
            btn_x += btn_size.x + 4.0f;
            return clicked;
        };

        ImVec4 gray(0.18f, 0.18f, 0.18f, 1.0f);
        ImVec4 gray_h(0.25f, 0.25f, 0.25f, 1.0f);
        ImVec4 gray_a(0.15f, 0.15f, 0.15f, 1.0f);
        ImVec4 red(0.35f, 0.1f, 0.1f, 1.0f);
        ImVec4 red_h(0.5f, 0.12f, 0.12f, 1.0f);
        ImVec4 red_a(0.3f, 0.08f, 0.08f, 1.0f);

        std::string sid = "##s" + std::to_string(i);
        std::string shid = "##sh" + std::to_string(i);
        std::string oid = "##o" + std::to_string(i);
        std::string did = "##d" + std::to_string(i);

        if (draw_button_icon("\xef\x83\x87", gray, gray_h, gray_a, sid.c_str()))
            g_ConfigManager.SaveConfig(ConfigNameToPath(g_configs[i].name));
        if (draw_button_icon("\xef\x82\x8e", gray, gray_h, gray_a, shid.c_str()))
            CopyToClipboard(ConfigNameToPath(g_configs[i].name));
        if (draw_button_icon("\xef\x81\xbc", gray, gray_h, gray_a, oid.c_str()))
            ShellExecuteA(nullptr, "open", g_ConfigManager.GetConfigDirectory().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (draw_button_icon("\xef\x8b\xad", red, red_h, red_a, did.c_str()))
        {
            pending_delete = i;
            pending_delete_name = g_configs[i].name;
            open_delete_modal = true;
        }

        btn_x += 6.0f;
        const ImVec2 load_size(70.0f, 26.0f);
        ImGui::SetCursorScreenPos(ImVec2(btn_x, center_y - load_size.y * 0.5f));
        std::string load_id = "##load_c" + std::to_string(i);
        const bool config_is_loading = loading_config == i;
        const bool config_is_loaded = g_configs[i].loaded;
        ImGui::BeginDisabled(loading_config >= 0 || config_is_loaded);
        const bool load_clicked = ui::Button(
            load_id.c_str(), load_size, g_menu_accent, ui::ButtonStyle::Primary);
        ImGui::EndDisabled();
        if (load_clicked)
        {
            g_ConfigManager.LoadConfig(ConfigNameToPath(g_configs[i].name));
            loading_config = i;
            config_load_started = ImGui::GetTime();
        }
        ImVec2 lp = ImGui::GetItemRectMin();
        ImVec2 ls = ImGui::GetItemRectSize();
        if (loading_config == i)
        {
            DrawLoadingButtonContents(ImGui::GetWindowDrawList(), lp,
                ImVec2(lp.x + ls.x, lp.y + ls.y), "Loading",
                ImGui::ColorConvertFloat4ToU32(g_menu_accent));
        }
        else if (config_is_loaded)
        {
            const char* check_glyph = "\xef\x80\x8c";
            ImVec2 glyph_size = ImGui::CalcTextSize(check_glyph);
            ImVec2 text_size = ImGui::CalcTextSize("Loaded");
            const float gap = 4.0f;
            const float total_width = text_size.x + gap + glyph_size.x;
            const float x = lp.x + (ls.x - total_width) * 0.5f;
            const float y = lp.y + (ls.y - ImGui::GetFontSize()) * 0.5f;
            ImGui::GetWindowDrawList()->AddText(ImVec2(x, y), IM_COL32_WHITE, "Loaded");
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(x + text_size.x + gap, y), IM_COL32_WHITE, check_glyph);
        }
        else
        {
            const char* play_glyph = "\xef\x81\x8b";
            ImVec2 pg_size = ImGui::CalcTextSize(play_glyph);
            ImVec2 lt_size = ImGui::CalcTextSize("Load");
            float gap = 5.0f;
            float total_w = lt_size.x + gap + pg_size.x;
            float lx = lp.x + (ls.x - total_w) * 0.5f;
            float ly = lp.y + (ls.y - ImGui::GetFontSize()) * 0.5f;
            ImGui::GetWindowDrawList()->AddText(ImVec2(lx, ly), IM_COL32_WHITE, "Load");
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(lx + lt_size.x + gap, ly), IM_COL32_WHITE, play_glyph);
        }

        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        ImGui::Dummy(ImVec2(0.0f, 6.0f));
    }

    if (open_delete_modal)
    {
        ImGui::OpenPopup("##delete_config_confirmation");
        open_delete_modal = false;
    }

    ImGui::SetNextWindowPos(
        ImVec2(page_position.x + page_size.x * 0.5f,
            page_position.y + page_size.y * 0.5f),
        ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(326.0f, 0.0f), ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 16.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, g_popup_background_color);
    ImGui::PushStyleColor(ImGuiCol_Border, g_line_color);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    if (ImGui::BeginPopupModal("##delete_config_confirmation", nullptr,
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoSavedSettings))
    {
        const char* warning_icon = FindIconGlyph("triangle-exclamation");
        if (warning_icon != nullptr)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.72f, 0.20f, 1.0f));
            ImGui::TextUnformatted(warning_icon);
            ImGui::PopStyleColor();
            ImGui::SameLine(0.0f, 8.0f);
        }
        ImGui::TextColored(g_normal_color, "Delete config?");
        ImGui::Dummy(ImVec2(0.0f, 5.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, g_inactive_color);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 285.0f);
        ImGui::Text("This will permanently remove \"%s\".", pending_delete_name.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0.0f, 12.0f));

        if (ui::Button("Cancel", ImVec2(137.0f, 30.0f), g_menu_accent))
        {
            pending_delete = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine(0.0f, 8.0f);
        if (ui::Button("Delete", ImVec2(137.0f, 30.0f), g_menu_accent,
            ui::ButtonStyle::Danger))
        {
            if (pending_delete >= 0 && pending_delete < static_cast<int>(g_configs.size()))
            {
                deleted_config_name = g_configs[pending_delete].name;
                g_ConfigManager.DeleteConfig(g_configs[pending_delete].name);
                g_configs.erase(g_configs.begin() + pending_delete);

                if (loading_config == pending_delete)
                    loading_config = -1;
                else if (loading_config > pending_delete)
                    --loading_config;

                if (g_renaming_config == pending_delete)
                    g_renaming_config = -1;
                else if (g_renaming_config > pending_delete)
                    --g_renaming_config;
                if (g_icon_picker_config == pending_delete)
                    g_icon_picker_config = -1;
                else if (g_icon_picker_config > pending_delete)
                    --g_icon_picker_config;

                notification_started = ImGui::GetTime();
            }
            pending_delete = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);

    const float notification_age =
        static_cast<float>(ImGui::GetTime() - notification_started);
    if (notification_age >= 0.0f && notification_age < 3.2f)
    {
        const float fade_in = std::clamp(notification_age / 0.18f, 0.0f, 1.0f);
        const float fade_out = std::clamp((3.2f - notification_age) / 0.35f, 0.0f, 1.0f);
        const float alpha = std::min(fade_in, fade_out);
        const float eased = 1.0f - std::pow(1.0f - fade_in, 3.0f);
        constexpr float width = 250.0f;
        constexpr float height = 58.0f;
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        RECT work_area{};
        const bool has_work_area =
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0) != FALSE;
        const float screen_right = has_work_area
            ? static_cast<float>(work_area.right)
            : viewport->WorkPos.x + viewport->WorkSize.x;
        const float screen_bottom = has_work_area
            ? static_cast<float>(work_area.bottom)
            : viewport->WorkPos.y + viewport->WorkSize.y;
        const ImVec2 toast_min(
            screen_right - width - 18.0f + (1.0f - eased) * 22.0f,
            screen_bottom - height - 18.0f);
        const ImVec2 toast_max(toast_min.x + width, toast_min.y + height);
        ImDrawList* foreground = ImGui::GetForegroundDrawList();

        ImVec4 panel = g_popup_background_color;
        panel.w *= 0.96f * alpha;
        ImVec4 border = g_menu_accent;
        border.w *= 0.50f * alpha;
        foreground->AddRectFilled(toast_min, toast_max,
            ImGui::ColorConvertFloat4ToU32(panel), 7.0f);
        foreground->AddRect(toast_min, toast_max,
            ImGui::ColorConvertFloat4ToU32(border), 7.0f, ImDrawFlags_None, 1.0f);
        foreground->AddRectFilled(toast_min,
            ImVec2(toast_min.x + 3.0f, toast_max.y),
            ImGui::ColorConvertFloat4ToU32(ImVec4(
                g_menu_accent.x, g_menu_accent.y, g_menu_accent.z, alpha)), 7.0f,
            ImDrawFlags_RoundCornersLeft);

        const char* check_icon = FindIconGlyph("check");
        if (check_icon != nullptr)
            foreground->AddText(ImVec2(toast_min.x + 14.0f, toast_min.y + 20.0f),
                ImGui::ColorConvertFloat4ToU32(ImVec4(
                    g_menu_accent.x, g_menu_accent.y, g_menu_accent.z, alpha)), check_icon);
        foreground->AddText(ImVec2(toast_min.x + 38.0f, toast_min.y + 10.0f),
            ImGui::ColorConvertFloat4ToU32(ImVec4(
                g_normal_color.x, g_normal_color.y, g_normal_color.z,
                g_normal_color.w * alpha)), "Config deleted");
        foreground->AddText(ImVec2(toast_min.x + 38.0f, toast_min.y + 31.0f),
            ImGui::ColorConvertFloat4ToU32(ImVec4(
                g_inactive_color.x, g_inactive_color.y, g_inactive_color.z,
                g_inactive_color.w * alpha)), deleted_config_name.c_str());
    }
}

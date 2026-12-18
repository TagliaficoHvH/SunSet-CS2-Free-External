//
// Created by n08i40k on 02.07.2024.
//

#include "tabs.h"
#include "menu/imgui_menu.h"
#include "menu/tab_table.h"

void
register_tabs(
	const std::shared_ptr<plugin_systems::imgui_menu>& p_menu) {
	p_menu->emplace("Start", "SunSet loader", tabs::auth);
	g_tabs->emplace(TAB_ID_PRODUCT, p_menu->emplace("Products", "Products tab", tabs::products));
	g_tabs->emplace(TAB_ID_INJECT, p_menu->emplace("Launch", "Launch tab", tabs::inject));
	//p_menu->emplace("Product", "Example tab", tabs::example());
}

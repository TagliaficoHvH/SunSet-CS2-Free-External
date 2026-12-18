//
// Created by n08i40k on 02.07.2024.
//

#ifndef TABS_H
#define TABS_H
#include <memory>

namespace plugin_systems {
class imgui_menu;
}

void register_tabs( const std::shared_ptr<plugin_systems::imgui_menu>& p_menu);

namespace tabs {
void keygen();
void auth();
void products();
void inject();
}


#endif //TABS_H

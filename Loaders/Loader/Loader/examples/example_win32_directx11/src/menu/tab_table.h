//
// Created by n08i40k on 02.07.2024.
//

#ifndef TAB_TABLE_H
#define TAB_TABLE_H
#include <unordered_map>

enum TabId {
	TAB_ID_AUTH,
	TAB_ID_PRODUCT,
	TAB_ID_INJECT
};

extern std::unordered_map<TabId, size_t>* g_tabs;

#endif //TAB_TABLE_H

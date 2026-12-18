//
// Created by n08i40k on 18.01.2024.
//

#ifndef IMGUIMENU_H
#define IMGUIMENU_H

#include <cassert>
#include <functional>
#include <imgui.h>
#include <map>
#include <memory>
#include <string>

#include "math/vector2.h"

enum imgui_menu_flags : uint8_t {
	IMGUI_MENU_FLAGS_NONE = 0,
	IMGUI_MENU_FLAGS_NO_LIST = 0x02
};

namespace plugin_systems {
class imgui_menu {
public:
	struct menu_tab {
		std::string title;
		std::string description;
		std::function<void()> render_callback;
	};

private:
	static std::shared_ptr<imgui_menu> p_instance;

	bool             show{true};
	imgui_menu_flags flags;

	size_t current_tab_idx{};
	size_t next_tab_idx{};

	size_t pending_tab_idx{};


	size_t next_map_id{};

	vector2f cursor_position;

	std::map<size_t, menu_tab> tabs;

public:
	explicit
	imgui_menu(
		imgui_menu_flags flags);

	/* Render */

	void
	render_tab_list_button(
		size_t                   tab_idx,
		const ImVec2&            tab_size,
	                       float invisible_border_size);
	void
	render_tab_list();
	void
	render();

	/* Tabs manipulate */

	size_t
	emplace(std::string&& title,
	        std::string&& description,
	        const std::function<void()>& render_callback);

	void
	set_current_tab(size_t tab_id);

	/* View manipulate */

	bool
	toggle();

	[[nodiscard]] bool
	is_show() const;

	/* Instance */

	static std::weak_ptr<imgui_menu>
	get_instance() {
		assert(p_instance != nullptr);

		return p_instance;
	}

	static std::weak_ptr<imgui_menu>
	create_instance(
		imgui_menu_flags flags = IMGUI_MENU_FLAGS_NONE);
	static void
	delete_instance();
};
}

#endif //IMGUIMENU_H

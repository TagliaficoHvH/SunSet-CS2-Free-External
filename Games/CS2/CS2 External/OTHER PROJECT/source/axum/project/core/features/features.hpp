#pragma once

namespace features::chams {

	class renderer
	{
	public:
		void on_render( zdraw::draw_list& draw_list );
	};

	inline renderer g_renderer{};

} // namespace features::chams

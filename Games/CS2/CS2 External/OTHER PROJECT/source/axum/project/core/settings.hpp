#pragma once

namespace settings {

	struct chams
	{
		enum class visibility_type : std::uint8_t
		{
			global = 0,
		};

		enum class mesh_render_type : std::uint8_t
		{
			gpu = 0,
			cpu = 1,
		};

		bool enabled{ true };
		mesh_render_type mesh_render{ mesh_render_type::gpu };
		float mesh_detail{ 1.0f };
		bool wireframe{ false };
		float wireframe_density{ 1.0f };
		bool debug_model_overlay{ false };

		zdraw::rgba visible_color{ 0, 220, 80, 255 };
		zdraw::rgba occluded_color{ 220, 50, 50, 255 };
	};

	struct app
	{
		bool limit_fps{ false };
		int fps_limit{ 144 };
		bool chams_only_when_cs2_focused{ true };
	};

	inline chams g_chams{};
	inline app g_app{};

} // namespace settings

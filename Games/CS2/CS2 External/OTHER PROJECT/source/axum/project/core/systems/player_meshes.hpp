#pragma once

#include <core/systems/mesh_gpu.hpp>

namespace systems {

	class player_meshes

	{

	public:

		static constexpr std::size_t k_max_debug_segments{ 64 };

		static constexpr std::size_t k_max_segment_draw_stats{ 64 };

		struct mesh_segment

		{

			std::size_t node_index{};

			std::string node_name{};

			bool skinned{ true };

			std::uint16_t rigid_joint{};

			std::uint32_t skin_joint_count{};

			std::size_t vertex_offset{};

			std::size_t vertex_count{};

			std::size_t tri_index_offset{};

			std::size_t triangle_count{};

			math::vector3 bind_min{};

			math::vector3 bind_max{};

			std::uint8_t role{};

		};

		struct segment_draw_stat

		{

			std::size_t segment_index{};

			std::size_t tris_total{};

			std::size_t tris_drawn{};

		};

		struct draw_debug_stats

		{

			std::string asset_key{};

			std::string model_path{};

			std::size_t tris_total{};

			std::size_t tris_drawn{};

			std::size_t reject_oob{};

			std::size_t reject_invalid_vert{};

			std::size_t reject_distance{};

			std::size_t reject_degenerate{};

			std::size_t reject_projection{};

			std::array<segment_draw_stat, k_max_segment_draw_stats> segment_stats{};

			std::size_t segment_stat_count{};

		};

		struct skinned_part

		{

			std::vector<math::vector3> bind_positions{};

			std::vector<std::uint32_t> indices_source{};

			std::vector<std::uint32_t> indices{};

			std::vector<std::array<std::uint16_t, 4>> joints{};

			std::vector<std::array<float, 4>> weights{};

			std::vector<std::uint32_t> game_bones{};

			std::vector<std::int32_t> joint_parents{};

			std::vector<math::matrix3x4> rel_bind{};

			std::vector<bool> direct_game_bone{};

			std::vector<math::matrix3x4> inverse_bind{};

			std::vector<mesh_segment> segments{};

			std::vector<std::uint32_t> vertex_segment_ids{};

		};

		struct asset

		{

			std::string key{};

			skinned_part body{};

			mesh_gpu_asset gpu{};

		};

		bool initialize( );

		void shutdown( );

		[[nodiscard]] bool ready( ) const noexcept { return this->m_ready; }

		[[nodiscard]] std::size_t loaded_count( ) const noexcept;

		void ensure_ready( ) const;

		void begin_frame( ) const;

		void begin_chams_pass( ) const;

		void end_chams_pass( ) const;

		[[nodiscard]] bool draw_chams(
			zdraw::draw_list& draw_list,
			const collector::player& player,
			const settings::chams& cfg,
			bool is_visible ) const;

		void draw_model_debug_overlay( zdraw::draw_list& draw_list, const settings::chams& cfg ) const;

		[[nodiscard]] static std::string model_key_from_path( std::string_view path );

		[[nodiscard]] const draw_debug_stats& last_draw_stats( ) const noexcept { return this->m_last_draw_stats; }

		[[nodiscard]] const asset* find_asset( std::string_view model_key ) const { return this->find_exact( model_key ); }

	private:

		[[nodiscard]] const asset* find_exact( std::string_view model_key ) const;

		[[nodiscard]] bool load_glb_file( const std::filesystem::path& path );

		void ensure_gpu_pipeline( );

		void apply_mesh_detail( );

		[[nodiscard]] const asset* resolve_asset( const collector::player& player ) const;

		[[nodiscard]] std::size_t draw_asset(

			zdraw::draw_list& draw_list,

			const asset& asset_data,

			const bones::data& bones,

			const collector::player& player,

			const hitboxes::set& hitboxes,

			const settings::chams& cfg,

			bool is_visible,

			const bounds::data& bounds ) const;

		[[nodiscard]] std::size_t draw_asset_gpu(

			const asset& asset_data,

			const bones::data& bones,

			const collector::player& player,

			const hitboxes::set& hitboxes,

			const settings::chams& cfg,

			bool is_visible ) const;

		[[nodiscard]] std::size_t draw_asset_cpu(

			zdraw::draw_list& draw_list,

			const asset& asset_data,

			const bones::data& bones,

			const collector::player& player,

			const hitboxes::set& hitboxes,

			const settings::chams& cfg,

			bool is_visible ) const;

		void prepare_chams_visibility(

			const skinned_part& part,

			const bones::data& bones,

			const hitboxes::set& hitboxes,

			const settings::chams& cfg,

			bool global_visible,

			float draw_distance ) const;

		void draw_debug_overlay(

			zdraw::draw_list& draw_list,

			const asset& asset_data,

			const bones::data& bones,

			const settings::chams& cfg ) const;

	public:
		struct pending_tri
		{
			// Layout matches batch_triangle for first 7 fields (x0,y0,x1,y1,x2,y2,color)
			float sx0{};
			float sy0{};
			float sx1{};
			float sy1{};
			float sx2{};
			float sy2{};
			zdraw::rgba color{};
			float depth{};  // depth at end for sorting, not part of batch_triangle
		};

	private:
		std::unordered_map<std::string, asset> m_assets{};

		bool m_ready{ false };

		float m_applied_mesh_detail{ -1.0f };

		mutable std::vector<math::matrix3x4> m_palette{};

		mutable std::vector<math::matrix3x4> m_anim_global{};

		mutable std::vector<bool> m_resolved{};

		mutable std::vector<math::vector3> m_skinned_verts{};

		mutable std::vector<math::vector2> m_screen_verts{};

		mutable std::vector<std::uint8_t> m_vert_flags{};

		mutable std::vector<std::uint8_t> m_segment_visible{};
		mutable std::vector<std::uint8_t> m_triangle_visible{};
		mutable math::vector3 m_frame_eye{};

		mutable math::matrix4x4 m_chams_view{};

		mutable math::vector3 m_chams_origin{};

		mutable bool m_chams_pass_active{ false };

		void sync_chams_snapshot( ) const;

		mutable std::vector<pending_tri> m_pending_tris{};

		mutable std::vector<pending_tri> m_sort_temp{};

		mutable std::vector<zdraw::draw_list::batch_triangle> m_batch_tris{};

		mutable std::vector<std::size_t> m_segment_tris_drawn{};

		mutable draw_debug_stats m_last_draw_stats{};

		mutable std::vector<std::string> m_debug_model_overlay_lines{};

		mutable std::uintptr_t m_debug_log_pawn{};

		mutable float m_debug_log_time{};

	};

	[[nodiscard]] std::string read_player_model_path( std::uintptr_t pawn );

	inline player_meshes g_player_meshes{};

} // namespace systems

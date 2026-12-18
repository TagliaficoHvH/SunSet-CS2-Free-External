#pragma once

// D3D11 skinned mesh renderer for player chams (see chams_shaders.hpp + player_meshes).

#include <core/settings.hpp>

namespace systems {

	inline constexpr std::size_t k_mesh_gpu_game_bones{ 128 };

	inline constexpr std::size_t k_mesh_gpu_max_segments{ 64 };

	inline constexpr std::uint32_t k_mesh_gpu_max_triangles{ 65536 };

	struct mesh_gpu_vertex

	{

		float position[ 3 ]{};

		std::uint32_t joints[ 4 ]{};

		float weights[ 4 ]{};

		std::uint32_t segment_id{};

		std::uint32_t triangle_id{};

	};

	struct mesh_gpu_asset

	{

		Microsoft::WRL::ComPtr<ID3D11Buffer> vertex_buffer{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> index_buffer{};

		std::uint32_t vertex_count{};

		std::uint32_t index_count{};

		std::uint32_t joint_count{};

		std::uint32_t segment_count{};

		std::vector<std::uint32_t> joint_game_bones{};

	};

	class mesh_gpu_renderer

	{

	public:

		bool initialize( ID3D11Device* device, ID3D11DeviceContext* context );

		void shutdown( );

		[[nodiscard]] bool ready( ) const noexcept { return this->m_ready; }

		[[nodiscard]] bool create_asset_buffers(

			ID3D11Device* device,

			const std::vector<math::vector3>& bind_positions,

			const std::vector<std::array<std::uint16_t, 4>>& joints,

			const std::vector<std::array<float, 4>>& weights,

			const std::vector<std::uint32_t>& joint_game_bones,

			const std::vector<std::uint32_t>& indices,

			const std::vector<std::uint32_t>& vertex_segment_ids,

			mesh_gpu_asset& out );

		void begin_frame( );

		void queue_draw(

			const mesh_gpu_asset& mesh,

			const std::vector<math::matrix3x4>& palette,

			std::span<const std::uint8_t> segment_visible,

			std::span<const std::uint8_t> triangle_visible,

			settings::chams::visibility_type visibility,

			const zdraw::rgba& vis_color,

			const zdraw::rgba& occ_color,

			bool global_visible,

			float sort_depth );

		void flush( const math::matrix4x4& view_proj );

		void begin_pass( );
		void draw_immediate(
			const mesh_gpu_asset& mesh,
			const std::vector<math::matrix3x4>& palette,
			std::span<const std::uint8_t> segment_visible,
			std::span<const std::uint8_t> triangle_visible,
			settings::chams::visibility_type visibility,
			const zdraw::rgba& vis_color,
			const zdraw::rgba& occ_color,
			bool global_visible,
			const math::matrix4x4& view_proj,
			bool wireframe = false,
			float wireframe_density = 1.0f );
		void end_pass( );

		[[nodiscard]] bool pass_active( ) const noexcept { return this->m_pass_active; }

	private:

		struct queued_draw

		{

			const mesh_gpu_asset* mesh{};

			std::vector<math::matrix3x4> palette{};

			std::array<std::uint8_t, k_mesh_gpu_max_segments> segment_visible{};

			std::uint32_t segment_visible_count{};

			std::vector<std::uint8_t> triangle_visible{};

			settings::chams::visibility_type visibility{};

			zdraw::rgba vis_color{};

			zdraw::rgba occ_color{};

			bool global_visible{};

			float sort_depth{};

			bool wireframe{};

			float wireframe_density{ 1.0f };

		};

		struct alignas( 16 ) frame_cb_data

		{

			float view_proj[ 4 ][ 4 ]{};

			float vis_color[ 4 ]{};

			float occ_color[ 4 ]{};

			std::uint32_t vis_mode{};

			std::uint32_t global_vis{};

			std::uint32_t wireframe{};

			float wireframe_density{ 1.0f };

		};

		struct alignas( 16 ) segment_vis_cb_data

		{

			float segment_vis[ k_mesh_gpu_max_segments ]{};

		};

		bool create_pipeline( );

		void save_state( );

		void restore_state( );

		void draw_instance( const queued_draw& draw, const math::matrix4x4& view_proj );
		void bind_pipeline( );

		ID3D11Device* m_device{};

		ID3D11DeviceContext* m_context{};

		Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs{};

		Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps{};

		Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_frame_cb{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_bones_cb{};

		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_bones_srv{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_segment_vis_cb{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_triangle_vis_cb{};

		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_triangle_vis_srv{};

		Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_raster{};
		Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_raster_wireframe{};

		Microsoft::WRL::ComPtr<ID3D11BlendState> m_blend{};

		Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depth_off{};

		Microsoft::WRL::ComPtr<ID3D11VertexShader> m_saved_vs{};

		Microsoft::WRL::ComPtr<ID3D11PixelShader> m_saved_ps{};

		Microsoft::WRL::ComPtr<ID3D11InputLayout> m_saved_layout{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_saved_vs_cb[ 4 ]{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_saved_ps_cb[ 4 ]{};

		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_saved_bones_srv{};

		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_saved_triangle_vis_srv{};

		Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_saved_raster{};

		Microsoft::WRL::ComPtr<ID3D11BlendState> m_saved_blend{};

		FLOAT m_saved_blend_factor[ 4 ]{};

		UINT m_saved_blend_mask{};

		Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_saved_depth{};

		UINT m_saved_stencil_ref{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_saved_vb{};

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_saved_ib{};

		UINT m_saved_vb_stride{};

		UINT m_saved_vb_offset{};

		DXGI_FORMAT m_saved_ib_format{};

		UINT m_saved_ib_offset{};

		D3D11_PRIMITIVE_TOPOLOGY m_saved_topology{};

		std::vector<queued_draw> m_queue{};

		std::vector<float> m_triangle_vis_upload{};

		bool m_ready{ false };

		bool m_state_saved{ false };

		bool m_pass_active{ false };

	};

	inline mesh_gpu_renderer g_mesh_gpu{};

} // namespace systems

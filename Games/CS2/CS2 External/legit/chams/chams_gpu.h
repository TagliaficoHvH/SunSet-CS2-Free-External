#pragma once

// D3D11 skinned mesh renderer for player chams.
// Ported from axum mesh_gpu.hpp into SunSet's chams:: namespace.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <d3dcompiler.h>
#pragma comment(lib, "d3dcompiler.lib")

#include <vector>
#include <array>
#include <span>
#include <cstdint>

namespace chams {

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------

struct Vec3 {
	float x{}, y{}, z{};
	Vec3 operator+(const Vec3& o) const noexcept { return { x + o.x, y + o.y, z + o.z }; }
	Vec3 operator-(const Vec3& o) const noexcept { return { x - o.x, y - o.y, z - o.z }; }
	Vec3 operator*(float s) const noexcept { return { x * s, y * s, z * s }; }
	Vec3& operator+=(const Vec3& o) noexcept { x += o.x; y += o.y; z += o.z; return *this; }
	float length_sqr() const noexcept { return x * x + y * y + z * z; }
};

// Row-major 3x4 affine transform: mat[row][col], col 0..3 (3 = translation)
struct Matrix3x4 {
	float mat[3][4]{};
};

// Row-major 4x4 view-projection matrix
struct Matrix4x4 {
	float mat[4][4]{};
};

struct ChamsColor {
	uint8_t r{}, g{}, b{}, a{ 255 };
};

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

inline constexpr std::size_t k_mesh_gpu_max_segments{ 64 };
inline constexpr uint32_t    k_mesh_gpu_max_triangles{ 65536 };

// ---------------------------------------------------------------------------
// Visibility mode (maps to axum settings::chams::visibility_type::global)
// ---------------------------------------------------------------------------
enum class VisibilityType : uint32_t {
	Global = 0,
	Segment = 1,
	Triangle = 2,
};

// ---------------------------------------------------------------------------
// GPU vertex layout
// ---------------------------------------------------------------------------
struct ChamsMeshGpuVertex {
	float       position[3]{};
	uint32_t    joints[4]{};
	float       weights[4]{};
	uint32_t    segment_id{};
	uint32_t    triangle_id{};
};

// ---------------------------------------------------------------------------
// GPU asset (per-GLB loaded buffers)
// ---------------------------------------------------------------------------
struct ChamsMeshGpuAsset {
	Microsoft::WRL::ComPtr<ID3D11Buffer> vertex_buffer{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> index_buffer{};
	uint32_t vertex_count{};
	uint32_t index_count{};
	uint32_t joint_count{};
	uint32_t segment_count{};
	std::vector<uint32_t> joint_game_bones{};
};

// ---------------------------------------------------------------------------
// ChamsMeshGpuRenderer  (was mesh_gpu_renderer in axum)
// ---------------------------------------------------------------------------
class ChamsMeshGpuRenderer {
public:
	bool initialize(ID3D11Device* device, ID3D11DeviceContext* context);
	void shutdown();

	[[nodiscard]] bool ready() const noexcept { return m_ready; }
	[[nodiscard]] bool pass_active() const noexcept { return m_pass_active; }

	[[nodiscard]] bool create_asset_buffers(
		ID3D11Device* device,
		const std::vector<Vec3>&                          bind_positions,
		const std::vector<std::array<uint16_t, 4>>&       joints,
		const std::vector<std::array<float, 4>>&          weights,
		const std::vector<uint32_t>&                      joint_game_bones,
		const std::vector<uint32_t>&                      indices,
		const std::vector<uint32_t>&                      vertex_segment_ids,
		ChamsMeshGpuAsset& out);

	void begin_frame();

	void queue_draw(
		const ChamsMeshGpuAsset& mesh,
		const std::vector<Matrix3x4>& palette,
		std::span<const uint8_t>   segment_visible,
		std::span<const uint8_t>   triangle_visible,
		VisibilityType             visibility,
		const ChamsColor& vis_color,
		const ChamsColor& occ_color,
		float              global_visible,
		float              sort_depth);

	void flush(const Matrix4x4& view_proj);

	void begin_pass();
	void end_pass();

	void draw_immediate(
		const ChamsMeshGpuAsset& mesh,
		const std::vector<Matrix3x4>& palette,
		std::span<const uint8_t>   segment_visible,
		std::span<const uint8_t>   triangle_visible,
		VisibilityType             visibility,
		const ChamsColor& vis_color,
		const ChamsColor& occ_color,
		float              global_visible,
		const Matrix4x4& view_proj,
		bool               wireframe = false,
		float              wireframe_density = 1.0f);

private:
	// ---- inner types ----
	struct queued_draw {
		const ChamsMeshGpuAsset*            mesh{};
		std::vector<Matrix3x4>              palette{};
		std::array<uint8_t, k_mesh_gpu_max_segments> segment_visible{};
		uint32_t                            segment_visible_count{};
		std::vector<uint8_t>                triangle_visible{};
		VisibilityType                      visibility{};
		ChamsColor                          vis_color{};
		ChamsColor                          occ_color{};
		float                               global_visible{};
		float                               sort_depth{};
		bool                                wireframe{};
		float                               wireframe_density{ 1.0f };
	};

	struct alignas(16) frame_cb_data {
		float    view_proj[4][4]{};
		float    vis_color[4]{};
		float    occ_color[4]{};
		uint32_t vis_mode{};
		float    global_vis{};
		uint32_t wireframe{};
		float    wireframe_density{ 1.0f };
	};

	struct alignas(16) segment_vis_cb_data {
		float segment_vis[k_mesh_gpu_max_segments]{};
	};

	bool create_pipeline();
	void save_state();
	void restore_state();
	void bind_pipeline();
	void draw_instance(const queued_draw& draw, const Matrix4x4& view_proj);

	// ---- D3D objects ----
	ID3D11Device*        m_device{};
	ID3D11DeviceContext* m_context{};

	Microsoft::WRL::ComPtr<ID3D11VertexShader>       m_vs{};
	Microsoft::WRL::ComPtr<ID3D11PixelShader>        m_ps{};
	Microsoft::WRL::ComPtr<ID3D11InputLayout>        m_layout{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_frame_cb{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_bones_cb{};
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_bones_srv{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_segment_vis_cb{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_triangle_vis_cb{};
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_triangle_vis_srv{};
	Microsoft::WRL::ComPtr<ID3D11RasterizerState>    m_raster{};
	Microsoft::WRL::ComPtr<ID3D11RasterizerState>    m_raster_wireframe{};
	Microsoft::WRL::ComPtr<ID3D11BlendState>         m_blend{};
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState>  m_depth_off{};

	// ---- saved D3D state (save/restore) ----
	Microsoft::WRL::ComPtr<ID3D11VertexShader>       m_saved_vs{};
	Microsoft::WRL::ComPtr<ID3D11PixelShader>        m_saved_ps{};
	Microsoft::WRL::ComPtr<ID3D11InputLayout>        m_saved_layout{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_saved_vs_cb[4]{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_saved_ps_cb[4]{};
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_saved_bones_srv{};
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_saved_triangle_vis_srv{};
	Microsoft::WRL::ComPtr<ID3D11RasterizerState>    m_saved_raster{};
	Microsoft::WRL::ComPtr<ID3D11BlendState>         m_saved_blend{};
	FLOAT m_saved_blend_factor[4]{};
	UINT  m_saved_blend_mask{};
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState>  m_saved_depth{};
	UINT  m_saved_stencil_ref{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_saved_vb{};
	Microsoft::WRL::ComPtr<ID3D11Buffer>             m_saved_ib{};
	UINT        m_saved_vb_stride{};
	UINT        m_saved_vb_offset{};
	DXGI_FORMAT m_saved_ib_format{};
	UINT        m_saved_ib_offset{};
	D3D11_PRIMITIVE_TOPOLOGY m_saved_topology{};

	std::vector<queued_draw> m_queue{};
	std::vector<float>       m_triangle_vis_upload{};

	bool m_ready{ false };
	bool m_state_saved{ false };
	bool m_pass_active{ false };
};

// Global instance
inline ChamsMeshGpuRenderer g_chams_gpu{};

} // namespace chams

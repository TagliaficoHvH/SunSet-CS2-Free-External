#pragma once
// chams_meshes.h — GLB mesh asset manager for GPU chams.
// Ported from axum systems/player_meshes.hpp into SunSet's chams:: namespace.

#include "chams_gpu.h"

#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <filesystem>
#include <cstdint>

namespace chams {

// ============================================================
// mesh_segment — metadata about one glTF mesh node
// ============================================================
struct MeshSegment {
	std::size_t  node_index{};
	std::string  node_name{};
	bool         skinned{ true };
	uint16_t     rigid_joint{};
	uint32_t     skin_joint_count{};
	std::size_t  vertex_offset{};
	std::size_t  vertex_count{};
	std::size_t  tri_index_offset{};
	std::size_t  triangle_count{};
	Vec3         bind_min{};
	Vec3         bind_max{};
	uint8_t      role{};
};

// ============================================================
// SkinnedPart — CPU-side skinning data for one asset body
// ============================================================
struct SkinnedPart {
	std::vector<Vec3>                            bind_positions{};
	std::vector<uint32_t>                        indices_source{};
	std::vector<uint32_t>                        indices{};
	std::vector<std::array<uint16_t, 4>>         joints{};
	std::vector<std::array<float, 4>>            weights{};
	std::vector<uint32_t>                        game_bones{};
	std::vector<int32_t>                         joint_parents{};
	std::vector<Matrix3x4>                       rel_bind{};
	std::vector<bool>                            direct_game_bone{};
	std::vector<Matrix3x4>                       inverse_bind{};
	std::vector<MeshSegment>                     segments{};
	std::vector<uint32_t>                        vertex_segment_ids{};
};

// ============================================================
// ChamsAsset — one loaded GLB file (key + CPU + GPU data)
// ============================================================
struct ChamsAsset {
	std::string        key{};      // lowercase stem of the GLB filename
	SkinnedPart        body{};
	ChamsMeshGpuAsset  gpu{};
};

// ============================================================
// ChamsPlayerMeshes — singleton that loads and draws all GLBs
// ============================================================
class ChamsPlayerMeshes {
public:
	static constexpr std::size_t k_max_debug_segments{ 64 };

	bool initialize(ID3D11Device* device, ID3D11DeviceContext* context);
	void shutdown();

	[[nodiscard]] bool        ready()        const noexcept { return m_ready; }
	[[nodiscard]] std::size_t loaded_count() const noexcept { return m_assets.size(); }

	// Returns the asset matching the given model path and team, or nullptr.
	[[nodiscard]] const ChamsAsset* resolve_asset(
		const std::string& model_path, int team) const;

	// One-shot draw for a player: reads bones from memory, builds palette, submits GPU draw.
	// pCSPlayerPawn: game pointer, team: 2=T 3=CT, is_visible: spotted check.
	// view_proj: current frame view-projection matrix from memory.
	void draw_player(
		uintptr_t         pCSPlayerPawn,
		int               team,
		float             vis_factor,
		const Matrix4x4&  view_proj,
		const ChamsColor& vis_color,
		const ChamsColor& occ_color,
		bool              wireframe,
		float             wireframe_alpha);

	// Key extraction (static helper)
	[[nodiscard]] static std::string model_key_from_path(std::string_view path);

	// Find exact by lowercase key (or stripped _variant)
	[[nodiscard]] const ChamsAsset* find_asset(std::string_view model_key) const;

private:
	bool load_glb_file(const std::filesystem::path& path, ID3D11Device* device);
	void ensure_gpu_pipeline(ID3D11Device* device);

	[[nodiscard]] const ChamsAsset* find_exact(std::string_view model_key) const;

	std::unordered_map<std::string, ChamsAsset> m_assets{};
	bool                                         m_ready{ false };

	// Per-frame skinning scratch
	mutable std::vector<Matrix3x4> m_palette{};
	mutable std::vector<Matrix3x4> m_anim_global{};
	mutable std::vector<bool>      m_resolved{};
};

// ---------------------------------------------------------------------------
// Global instance
// ---------------------------------------------------------------------------
inline ChamsPlayerMeshes g_chams_meshes{};

} // namespace chams

// chams_meshes.cpp — GLB mesh loader and GPU draw for player chams.
// Ported from axum systems/impl/player_meshes.cpp into SunSet's chams:: namespace.
//
// Key differences from axum:
//  - Memory reads via extern mem (SunSet Memory class)
//  - No SCHEMA() macro: use offset::m_pGameSceneNode / offset::m_modelState directly
//  - No threading model: called per-player from main render loop
//  - Bone format: pos (float3 at +0), scale (float at +12), quat (float4 at +16), 32 bytes total
//  - Settings: g_Settings.chams.* from cs/settings/Settings.h

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#pragma warning(push)
#pragma warning(disable: 4996)
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#pragma warning(pop)

#include "chams_meshes.h"

// SunSet includes
#include "../../cs/memory/memory.h"
#include "../../cs/offsets/offsets.h"
#include "../../cs/settings/Settings.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <string>
#include <unordered_set>

extern Memory mem;

namespace chams {

// ============================================================
// Bone reading from CS2 memory
// ============================================================

namespace {

struct RawBoneEntry {
	float position[3]; // +0
	float scale;       // +12
	float quat[4];     // +16
	// total: 32 bytes
};
static_assert(sizeof(RawBoneEntry) == 32, "bone entry must be 32 bytes");

constexpr uint32_t k_max_bones     = 128;
constexpr float    k_min_weight    = 1e-6f;

// ============================================================
// Quaternion -> Matrix3x4
// ============================================================

[[nodiscard]] Matrix3x4 matrix_from_bone(
	const float pos[3], const float q[4]) noexcept
{
	const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
	const float xx = qx * qx, yy = qy * qy, zz = qz * qz;
	const float xy = qx * qy, xz = qx * qz, yz = qy * qz;
	const float wx = qw * qx, wy = qw * qy, wz = qw * qz;

	Matrix3x4 out{};
	out.mat[0][0] = 1.0f - 2.0f * (yy + zz);
	out.mat[1][0] = 2.0f * (xy + wz);
	out.mat[2][0] = 2.0f * (xz - wy);
	out.mat[0][1] = 2.0f * (xy - wz);
	out.mat[1][1] = 1.0f - 2.0f * (xx + zz);
	out.mat[2][1] = 2.0f * (yz + wx);
	out.mat[0][2] = 2.0f * (xz + wy);
	out.mat[1][2] = 2.0f * (yz - wx);
	out.mat[2][2] = 1.0f - 2.0f * (xx + yy);
	out.mat[0][3] = pos[0];
	out.mat[1][3] = pos[1];
	out.mat[2][3] = pos[2];
	return out;
}

// Storage for bones read from CS2 memory
struct BoneData {
	struct Bone {
		float position[3]{};
		float quat[4]{};
	};
	std::array<Bone, k_max_bones> bones{};
	bool valid{ false };
};

BoneData read_bone_data(uintptr_t bone_cache)
{
	BoneData result{};
	if (!bone_cache) return result;

	RawBoneEntry raw[k_max_bones]{};
	if (!mem.ReadRaw(bone_cache, raw, sizeof(raw))) return result;

	for (std::size_t i = 0; i < k_max_bones; ++i) {
		result.bones[i].position[0] = raw[i].position[0];
		result.bones[i].position[1] = raw[i].position[1];
		result.bones[i].position[2] = raw[i].position[2];
		result.bones[i].quat[0] = raw[i].quat[0];
		result.bones[i].quat[1] = raw[i].quat[1];
		result.bones[i].quat[2] = raw[i].quat[2];
		result.bones[i].quat[3] = raw[i].quat[3];
	}

	const auto& root = result.bones[0];
	result.valid = (root.position[0] != 0.0f || root.position[1] != 0.0f || root.position[2] != 0.0f);
	return result;
}

// ============================================================
// Matrix math helpers
// ============================================================

[[nodiscard]] Matrix3x4 matrix_mul(const Matrix3x4& a, const Matrix3x4& b) noexcept
{
	Matrix3x4 out{};
	for (int i = 0; i < 3; ++i) {
		out.mat[i][0] = a.mat[i][0]*b.mat[0][0] + a.mat[i][1]*b.mat[1][0] + a.mat[i][2]*b.mat[2][0];
		out.mat[i][1] = a.mat[i][0]*b.mat[0][1] + a.mat[i][1]*b.mat[1][1] + a.mat[i][2]*b.mat[2][1];
		out.mat[i][2] = a.mat[i][0]*b.mat[0][2] + a.mat[i][1]*b.mat[1][2] + a.mat[i][2]*b.mat[2][2];
		out.mat[i][3] = a.mat[i][0]*b.mat[0][3] + a.mat[i][1]*b.mat[1][3] + a.mat[i][2]*b.mat[2][3] + a.mat[i][3];
	}
	return out;
}

[[nodiscard]] Vec3 transform_point(const Matrix3x4& m, const Vec3& p) noexcept
{
	return {
		p.x*m.mat[0][0] + p.y*m.mat[0][1] + p.z*m.mat[0][2] + m.mat[0][3],
		p.x*m.mat[1][0] + p.y*m.mat[1][1] + p.z*m.mat[1][2] + m.mat[1][3],
		p.x*m.mat[2][0] + p.y*m.mat[2][1] + p.z*m.mat[2][2] + m.mat[2][3],
	};
}

[[nodiscard]] Matrix3x4 matrix_identity() noexcept
{
	Matrix3x4 out{};
	out.mat[0][0] = 1.0f;
	out.mat[1][1] = 1.0f;
	out.mat[2][2] = 1.0f;
	return out;
}

[[nodiscard]] Matrix3x4 matrix_inverse_affine(const Matrix3x4& m) noexcept
{
	Matrix3x4 inv{};
	inv.mat[0][0] = m.mat[0][0]; inv.mat[0][1] = m.mat[1][0]; inv.mat[0][2] = m.mat[2][0];
	inv.mat[1][0] = m.mat[0][1]; inv.mat[1][1] = m.mat[1][1]; inv.mat[1][2] = m.mat[2][1];
	inv.mat[2][0] = m.mat[0][2]; inv.mat[2][1] = m.mat[1][2]; inv.mat[2][2] = m.mat[2][2];

	const Vec3 neg_t{ -m.mat[0][3], -m.mat[1][3], -m.mat[2][3] };
	const auto inv_t = transform_point(inv, neg_t);
	inv.mat[0][3] = inv_t.x;
	inv.mat[1][3] = inv_t.y;
	inv.mat[2][3] = inv_t.z;
	return inv;
}

[[nodiscard]] Matrix3x4 matrix_from_gltf_col_major(const float* col_major) noexcept
{
	Matrix3x4 out{};
	for (int col = 0; col < 4; ++col)
		for (int row = 0; row < 3; ++row)
			out.mat[row][col] = col_major[row + col * 4];
	return out;
}

// ============================================================
// Bone name → game bone index
// ============================================================

constexpr std::size_t k_core_joint_count = 23;

[[nodiscard]] uint32_t map_bone_name_to_game(std::string_view name)
{
	if (name.empty()) return k_max_bones;

	std::string lowered(name);
	std::ranges::transform(lowered, lowered.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});

	static constexpr std::array<std::pair<const char*, uint32_t>, 22> k_named_bones{{
		{"pelvis",0},{"spine_0",1},{"spine_1",2},{"spine_2",3},{"spine_3",4},
		{"neck_0",5},{"neck",5},{"head_0",6},{"head",6},
		{"clavicle_l",8},{"arm_upper_l",9},{"arm_lower_l",10},{"hand_l",11},
		{"clavicle_r",12},{"arm_upper_r",13},{"arm_lower_r",14},{"hand_r",15},
		{"leg_upper_l",17},{"leg_lower_l",18},{"ankle_l",19},
		{"leg_upper_r",20},{"leg_lower_r",21},
	}};

	for (const auto& [bone_name, bone_index] : k_named_bones)
		if (lowered == bone_name) return bone_index;

	if (lowered.find("mask") != std::string::npos || lowered.find("facewear") != std::string::npos) return 7;
	if (lowered.find("hand_l") != std::string::npos || (lowered.ends_with("_l") && lowered.find("finger") != std::string::npos)) return 11;
	if (lowered.find("hand_r") != std::string::npos || (lowered.ends_with("_r") && lowered.find("finger") != std::string::npos)) return 15;
	if (lowered.find("toe") != std::string::npos || lowered.find("ball") != std::string::npos || lowered.find("foot") != std::string::npos)
		return lowered.find("_r") != std::string::npos ? 22 : 19;
	if (lowered == "ankle_l") return 19;
	if (lowered == "ankle_r") return 22;
	if (lowered.find("thigh") != std::string::npos || lowered.find("leg_upper") != std::string::npos)
		return lowered.find("_r") != std::string::npos ? 20 : 17;
	if (lowered.find("knee") != std::string::npos || lowered.find("leg_lower") != std::string::npos || lowered.find("calf") != std::string::npos)
		return lowered.find("_r") != std::string::npos ? 21 : 18;
	if (lowered.find("wrist") != std::string::npos || lowered.find("elbow") != std::string::npos)
		return lowered.find("_r") != std::string::npos ? 14 : 10;
	if (lowered.find("clavicle") != std::string::npos || lowered.find("shoulder") != std::string::npos)
		return lowered.find("_r") != std::string::npos ? 12 : 8;
	if (lowered.find("spine") != std::string::npos || lowered.find("chest") != std::string::npos
		|| lowered.find("gear") != std::string::npos || lowered.find("vest") != std::string::npos
		|| lowered.find("pouch") != std::string::npos || lowered.find("plate") != std::string::npos
		|| lowered.find("antenna") != std::string::npos || lowered.find("radio") != std::string::npos
		|| lowered.find("backpack") != std::string::npos || lowered.find("holster") != std::string::npos)
		return 4;

	return k_max_bones;
}

[[nodiscard]] uint32_t map_core_joint_to_game(std::size_t joint_index) noexcept
{
	static constexpr std::array<uint32_t, k_core_joint_count> k_ctm_core_map{{
		0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,4,17,18,19,20,21,22
	}};
	if (joint_index >= k_core_joint_count) return k_max_bones;
	return k_ctm_core_map[joint_index];
}

[[nodiscard]] int32_t core_flat_parent(std::size_t ji) noexcept
{
	static constexpr std::array<int32_t, k_core_joint_count> k_parents{{
		-1,0,1,2,3,4,5,6,4,8,9,10,4,12,13,14,4,0,17,18,0,20,21
	}};
	if (ji >= k_core_joint_count) return -1;
	return k_parents[ji];
}

[[nodiscard]] int32_t find_parent_joint_index(const cgltf_skin& skin, const cgltf_node* node) noexcept
{
	if (!skin.joints || !node || !node->parent) return -1;
	for (cgltf_size ji = 0; ji < skin.joints_count; ++ji)
		if (skin.joints[ji] == node->parent)
			return static_cast<int32_t>(ji);
	return find_parent_joint_index(skin, node->parent);
}

void resolve_unmapped_game_bones(const cgltf_skin& skin, std::vector<uint32_t>& mapped)
{
	if (!skin.joints || mapped.empty()) return;
	const auto joint_count = mapped.size();

	for (std::size_t ji = 0; ji < std::min(joint_count, k_core_joint_count); ++ji) {
		if (mapped[ji] < k_max_bones) continue;
		auto parent = core_flat_parent(ji);
		while (parent >= 0) {
			const auto pi = static_cast<std::size_t>(parent);
			if (pi < mapped.size() && mapped[pi] < k_max_bones) { mapped[ji] = mapped[pi]; break; }
			parent = core_flat_parent(pi);
		}
	}

	auto changed = true;
	while (changed) {
		changed = false;
		for (std::size_t ji = k_core_joint_count; ji < joint_count; ++ji) {
			if (mapped[ji] < k_max_bones) continue;
			const auto* node = skin.joints[ji];
			const auto parent = find_parent_joint_index(skin, node);
			if (parent < 0) continue;
			const auto pi = static_cast<std::size_t>(parent);
			if (pi < mapped.size() && mapped[pi] < k_max_bones) { mapped[ji] = mapped[pi]; changed = true; }
		}
	}

	for (std::size_t ji = k_core_joint_count; ji < joint_count; ++ji) {
		if (mapped[ji] < k_max_bones) continue;
		const auto* node = skin.joints[ji];
		if (node && node->name && node->name[0] != '\0') {
			const auto named = map_bone_name_to_game(node->name);
			if (named < k_max_bones) { mapped[ji] = named; continue; }
		}
		auto parent = find_parent_joint_index(skin, node);
		while (parent >= 0) {
			const auto pi = static_cast<std::size_t>(parent);
			if (pi < mapped.size() && mapped[pi] < k_max_bones) { mapped[ji] = mapped[pi]; break; }
			parent = find_parent_joint_index(skin, skin.joints[pi]);
		}
	}
}

[[nodiscard]] std::vector<uint32_t> build_joint_to_game_bone_map(
	const cgltf_skin& skin, const cgltf_data* data, std::vector<bool>& direct_game_bone)
{
	std::vector<uint32_t> mapped(skin.joints_count, k_max_bones);
	direct_game_bone.assign(skin.joints_count, false);
	if (!skin.joints || !data) return mapped;

	for (cgltf_size ji = 0; ji < skin.joints_count; ++ji) {
		const auto* jn = skin.joints[ji];
		if (!jn) continue;
		if (jn->name && jn->name[0] != '\0') {
			const auto named = map_bone_name_to_game(jn->name);
			if (named < k_max_bones) {
				mapped[ji] = named;
				direct_game_bone[ji] = true;
				continue;
			}
		}
		if (ji < k_core_joint_count) {
			const auto core = map_core_joint_to_game(ji);
			if (core < k_max_bones) {
				mapped[ji] = core;
				direct_game_bone[ji] = true;
			}
		}
	}

	resolve_unmapped_game_bones(skin, mapped);
	return mapped;
}

void build_joint_rel_bind(SkinnedPart& part)
{
	const auto joint_count = part.inverse_bind.size();
	if (joint_count == 0) return;

	part.rel_bind.resize(joint_count, matrix_identity());
	std::vector<Matrix3x4> bind_global(joint_count);
	for (std::size_t ji = 0; ji < joint_count; ++ji)
		bind_global[ji] = matrix_inverse_affine(part.inverse_bind[ji]);

	for (std::size_t ji = 0; ji < joint_count; ++ji) {
		const auto parent = ji < part.joint_parents.size() ? part.joint_parents[ji] : -1;
		if (parent < 0 || static_cast<std::size_t>(parent) >= joint_count) continue;
		const auto pi = static_cast<std::size_t>(parent);
		part.rel_bind[ji] = matrix_mul(
			matrix_inverse_affine(bind_global[pi]),
			bind_global[ji]);
	}
}

[[nodiscard]] bool load_skin_data(const cgltf_skin& skin, const cgltf_data* data, SkinnedPart& part)
{
	if (!skin.joints_count || !skin.joints || !data) return false;

	part.game_bones    = build_joint_to_game_bone_map(skin, data, part.direct_game_bone);
	part.joint_parents.resize(skin.joints_count, -1);
	part.inverse_bind.resize(skin.joints_count);

	for (cgltf_size ji = 0; ji < skin.joints_count; ++ji) {
		const auto* jn = skin.joints[ji];
		if (jn) part.joint_parents[ji] = find_parent_joint_index(skin, jn);

		float matrix[16]{};
		if (skin.inverse_bind_matrices)
			cgltf_accessor_read_float(skin.inverse_bind_matrices, ji, matrix, 16);
		else
			matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;

		part.inverse_bind[ji] = matrix_from_gltf_col_major(matrix);
	}

	build_joint_rel_bind(part);
	return true;
}

void read_joints(const cgltf_accessor* accessor, cgltf_size vertex, std::array<uint16_t, 4>& out)
{
	out = {0,0,0,0};
	if (!accessor) return;
	cgltf_uint values[4]{};
	if (cgltf_accessor_read_uint(accessor, vertex, values, 4))
		out = { static_cast<uint16_t>(values[0]), static_cast<uint16_t>(values[1]),
		        static_cast<uint16_t>(values[2]), static_cast<uint16_t>(values[3]) };
}

void read_weights(const cgltf_accessor* accessor, cgltf_size vertex, std::array<float, 4>& out)
{
	out = {1.0f,0.0f,0.0f,0.0f};
	if (!accessor) return;
	float values[4]{};
	cgltf_accessor_read_float(accessor, vertex, values, 4);
	out = { values[0], values[1], values[2], values[3] };
}

[[nodiscard]] bool load_primitive_data(
	const cgltf_primitive& prim, const cgltf_skin& skin,
	const cgltf_data* data, SkinnedPart& part)
{
	if (prim.type != cgltf_primitive_type_triangles) return false;

	const cgltf_accessor* pos_acc{};
	const cgltf_accessor* joints_acc{};
	const cgltf_accessor* weights_acc{};
	for (cgltf_size ai = 0; ai < prim.attributes_count; ++ai) {
		switch (prim.attributes[ai].type) {
		case cgltf_attribute_type_position: pos_acc = prim.attributes[ai].data; break;
		case cgltf_attribute_type_joints:   joints_acc = prim.attributes[ai].data; break;
		case cgltf_attribute_type_weights:  weights_acc = prim.attributes[ai].data; break;
		default: break;
		}
	}

	if (!pos_acc || !joints_acc || !weights_acc || pos_acc->count < 3) return false;

	if (part.inverse_bind.empty() && !load_skin_data(skin, data, part)) return false;

	part.bind_positions.resize(pos_acc->count);
	part.joints.resize(pos_acc->count);
	part.weights.resize(pos_acc->count);

	for (cgltf_size vi = 0; vi < pos_acc->count; ++vi) {
		float pos[3]{};
		cgltf_accessor_read_float(pos_acc, vi, pos, 3);
		part.bind_positions[vi] = { pos[0], pos[1], pos[2] };
		read_joints(joints_acc, vi, part.joints[vi]);
		read_weights(weights_acc, vi, part.weights[vi]);
	}

	if (prim.indices) {
		part.indices.resize(prim.indices->count);
		for (cgltf_size ii = 0; ii < prim.indices->count; ++ii)
			part.indices[ii] = static_cast<uint32_t>(cgltf_accessor_read_index(prim.indices, ii));
	} else {
		part.indices.resize(pos_acc->count);
		std::iota(part.indices.begin(), part.indices.end(), 0u);
	}

	return !part.indices.empty();
}

void append_primitive(const cgltf_primitive& prim, const cgltf_skin& skin, const cgltf_data* data, SkinnedPart& part)
{
	SkinnedPart chunk{};
	if (!load_primitive_data(prim, skin, data, chunk)) return;

	if (part.inverse_bind.empty()) {
		part.inverse_bind    = std::move(chunk.inverse_bind);
		part.game_bones      = std::move(chunk.game_bones);
		part.joint_parents   = std::move(chunk.joint_parents);
		part.rel_bind        = std::move(chunk.rel_bind);
		part.direct_game_bone = std::move(chunk.direct_game_bone);
	}

	const auto base_vertex = static_cast<uint32_t>(part.bind_positions.size());
	part.bind_positions.insert(part.bind_positions.end(), chunk.bind_positions.begin(), chunk.bind_positions.end());
	part.joints.insert(part.joints.end(), chunk.joints.begin(), chunk.joints.end());
	part.weights.insert(part.weights.end(), chunk.weights.begin(), chunk.weights.end());
	part.indices.reserve(part.indices.size() + chunk.indices.size());
	for (const auto idx : chunk.indices)
		part.indices.push_back(idx + base_vertex);
}

[[nodiscard]] std::vector<uint32_t> build_vertex_segment_ids(const SkinnedPart& part)
{
	std::vector<uint32_t> ids(part.bind_positions.size(), 0);
	for (std::size_t si = 0; si < part.segments.size(); ++si) {
		const auto& seg = part.segments[si];
		const auto end_v = std::min(seg.vertex_offset + seg.vertex_count, ids.size());
		for (std::size_t vi = seg.vertex_offset; vi < end_v; ++vi)
			ids[vi] = static_cast<uint32_t>(si);
	}
	return ids;
}

void finish_mesh_segment(SkinnedPart& part, MeshSegment& segment)
{
	segment.vertex_count    = part.bind_positions.size() - segment.vertex_offset;
	segment.triangle_count  = (part.indices.size() / 3) - segment.tri_index_offset;
	if (segment.vertex_count == 0) { segment.bind_min = segment.bind_max = {}; return; }

	segment.bind_min = segment.bind_max = part.bind_positions[segment.vertex_offset];
	const auto end_v = segment.vertex_offset + segment.vertex_count;
	for (std::size_t vi = segment.vertex_offset; vi < end_v; ++vi) {
		const auto& p = part.bind_positions[vi];
		segment.bind_min.x = std::min(segment.bind_min.x, p.x);
		segment.bind_min.y = std::min(segment.bind_min.y, p.y);
		segment.bind_min.z = std::min(segment.bind_min.z, p.z);
		segment.bind_max.x = std::max(segment.bind_max.x, p.x);
		segment.bind_max.y = std::max(segment.bind_max.y, p.y);
		segment.bind_max.z = std::max(segment.bind_max.z, p.z);
	}
}

void push_mesh_segment(SkinnedPart& part, MeshSegment segment)
{
	if (part.segments.size() >= ChamsPlayerMeshes::k_max_debug_segments) return;
	finish_mesh_segment(part, segment);
	part.segments.push_back(std::move(segment));
}

[[nodiscard]] bool should_load_mesh_for_chams(std::string_view mesh_name) noexcept
{
	if (mesh_name.empty()) return true;
	std::string lowered(mesh_name);
	std::ranges::transform(lowered, lowered.begin(), [](unsigned char ch) {
		return static_cast<char>(std::tolower(ch));
	});
	return lowered.find("firstperson_") == std::string::npos;
}

[[nodiscard]] uint16_t rigid_joint_for_node(const cgltf_node& node, cgltf_size node_index) noexcept
{
	if (node.name && node.name[0] != '\0') {
		std::string lowered(node.name);
		std::ranges::transform(lowered, lowered.begin(), [](unsigned char ch) {
			return static_cast<char>(std::tolower(ch));
		});
		if (lowered.find("hand") != std::string::npos && lowered.find("_r") != std::string::npos) return 15;
		if (lowered.find("hand") != std::string::npos) return 11;
		if (lowered.find("foot") != std::string::npos || lowered.find("toe") != std::string::npos)
			return lowered.find("_r") != std::string::npos ? 22 : 19;
		if (lowered.find("gear") != std::string::npos || lowered.find("antenna") != std::string::npos || lowered.find("radio") != std::string::npos)
			return 16;
	}
	if (node_index == 95) return 16;
	return 0;
}

// ============================================================
// Mesh roots (exe dir / meshes + meshes2)
// ============================================================

[[nodiscard]] std::vector<std::filesystem::path> mesh_roots()
{
	wchar_t module_path[MAX_PATH]{};
	GetModuleFileNameW(nullptr, module_path, MAX_PATH);
	const auto exe_dir = std::filesystem::path(module_path).parent_path();
	const auto p1 = exe_dir.parent_path();
	const auto p2 = p1.parent_path();

	return {
		exe_dir / "meshes",
		exe_dir / "meshes2",
		exe_dir / "OTHER PROJECT" / "meshes",
		exe_dir / "OTHER PROJECT" / "meshes2",
		p1 / "meshes",
		p1 / "meshes2",
		p1 / "OTHER PROJECT" / "meshes",
		p1 / "OTHER PROJECT" / "meshes2",
		p2 / "meshes",
		p2 / "meshes2",
		p2 / "OTHER PROJECT" / "meshes",
		p2 / "OTHER PROJECT" / "meshes2",
	};
}

// ============================================================
// Model path reading helpers
// ============================================================

[[nodiscard]] std::string to_lower_copy(std::string_view in)
{
	std::string out(in);
	std::ranges::transform(out, out.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	return out;
}

[[nodiscard]] bool looks_like_model_path_string(std::string_view s) noexcept
{
	if (s.size() < 16u || s.size() > 520u) return false;
	if (s.find('/') == std::string_view::npos && s.find('\\') == std::string_view::npos) return false;
	return s.find("vmdl") != std::string_view::npos
		|| s.find("models") != std::string_view::npos
		|| s.find("characters") != std::string_view::npos
		|| s.find("agents") != std::string_view::npos
		|| s.find("econ") != std::string_view::npos;
}

[[nodiscard]] bool is_candidate_model_path_string(std::string_view s) noexcept
{
	if (s.size() < 12u || s.size() > 520u) return false;
	if (s.find('/') == std::string_view::npos && s.find('\\') == std::string_view::npos) return false;
	if (looks_like_model_path_string(s)) return true;
	return s.find("ctm_") != std::string_view::npos
		|| s.find("tm_") != std::string_view::npos
		|| s.find("/econ/") != std::string_view::npos
		|| s.find("\\econ\\") != std::string_view::npos;
}

[[nodiscard]] std::string read_string_from_process(uintptr_t ptr, std::size_t max_len)
{
	if (!ptr) return {};
	std::string buf(max_len, '\0');
	if (!mem.ReadRaw(ptr, buf.data(), max_len)) return {};
	const auto null_pos = buf.find('\0');
	if (null_pos != std::string::npos) buf.resize(null_pos);
	return buf;
}

[[nodiscard]] bool try_read_cmodel_display_path(uintptr_t game_scene_node, std::string& out)
{
	const auto model_handle = mem.Read<uintptr_t>(game_scene_node + 0x210);
	if (!model_handle) return false;

	const auto cmodel = mem.Read<uintptr_t>(model_handle);
	if (!cmodel) return false;

	for (uintptr_t off = 0x8; off < 0x180; off += 8) {
		const auto p = mem.Read<uintptr_t>(cmodel + off);
		if (p < 0x10000ULL || p > 0x00007FFFFFFEFFFFULL) continue;

		auto s = read_string_from_process(p, 384);
		if (s.size() < 20u || s.size() > 420u) continue;

		const auto sl = to_lower_copy(s);
		if (!is_candidate_model_path_string(sl)) continue;

		out = std::move(s);
		return true;
	}
	return false;
}

[[nodiscard]] bool path_is_plausible_agent_model(std::string_view s) noexcept
{
	if (s.find("/weapons/") != std::string_view::npos || s.find("\\weapons\\") != std::string_view::npos) return false;
	if (s.find("weapon_") != std::string_view::npos || s.find("/w_") != std::string_view::npos) return false;
	if (s.find("glove") != std::string_view::npos || s.find("sticker") != std::string_view::npos) return false;
	if (s.find("ctm_") != std::string_view::npos || s.find("tm_") != std::string_view::npos) return true;
	if (s.find("agents/models/") != std::string_view::npos || s.find("agents\\models\\") != std::string_view::npos) return true;
	if (s.find("characters/models/") != std::string_view::npos || s.find("characters\\models\\") != std::string_view::npos) return true;
	return false;
}

// ============================================================
// Build joint palette from CS2 bone data
// ============================================================

[[nodiscard]] Matrix3x4 get_bone_matrix(const BoneData& bones, uint32_t game_bone) noexcept
{
	if (game_bone >= k_max_bones) return matrix_identity();
	const auto& b = bones.bones[game_bone];
	if (!std::isfinite(b.position[0]) || !std::isfinite(b.position[1]) || !std::isfinite(b.position[2]))
		return matrix_identity();
	return matrix_from_bone(b.position, b.quat);
}

void build_joint_palette(
	const SkinnedPart& part,
	const BoneData& bones,
	std::vector<Matrix3x4>& palette,
	std::vector<Matrix3x4>& anim_global,
	std::vector<bool>& resolved)
{
	const auto joint_count = part.inverse_bind.size();
	palette.resize(joint_count);
	anim_global.resize(joint_count);
	resolved.assign(joint_count, false);

	const auto root_matrix = get_bone_matrix(bones, 0);

	// Pass 1: direct game bone mappings
	for (std::size_t ji = 0; ji < joint_count; ++ji) {
		const auto game_bone = ji < part.game_bones.size() ? part.game_bones[ji] : k_max_bones;
		const bool direct    = ji < part.direct_game_bone.size() && part.direct_game_bone[ji];
		if (direct && game_bone < k_max_bones) {
			const auto m = get_bone_matrix(bones, game_bone);
			// check valid
			if (m.mat[0][3] != 0.0f || m.mat[1][3] != 0.0f || m.mat[2][3] != 0.0f || game_bone == 0) {
				anim_global[ji] = m;
				resolved[ji] = true;
			}
		}
	}

	// Pass 2: core joints (first k_core_joint_count)
	for (std::size_t ji = 0; ji < joint_count && ji < k_core_joint_count; ++ji) {
		if (resolved[ji]) continue;
		const auto game_bone = ji < part.game_bones.size() ? part.game_bones[ji] : k_max_bones;
		if (game_bone < k_max_bones) {
			anim_global[ji] = get_bone_matrix(bones, game_bone);
			resolved[ji] = true;
		}
	}

	// Pass 3: propagate through joint hierarchy
	auto changed = true;
	while (changed) {
		changed = false;
		for (std::size_t ji = 0; ji < joint_count; ++ji) {
			if (resolved[ji]) continue;
			const auto parent = ji < part.joint_parents.size() ? part.joint_parents[ji] : -1;
			if (parent < 0 || static_cast<std::size_t>(parent) >= joint_count || !resolved[static_cast<std::size_t>(parent)]) continue;
			const auto& rel = ji < part.rel_bind.size() ? part.rel_bind[ji] : matrix_identity();
			anim_global[ji] = matrix_mul(anim_global[static_cast<std::size_t>(parent)], rel);
			resolved[ji] = true;
			changed = true;
		}
	}

	// Pass 4: fallback to root or nearest resolved ancestor
	for (std::size_t ji = 0; ji < joint_count; ++ji) {
		if (!resolved[ji]) {
			auto parent = ji < part.joint_parents.size() ? part.joint_parents[ji] : -1;
			while (parent >= 0 && static_cast<std::size_t>(parent) < joint_count && !resolved[static_cast<std::size_t>(parent)])
				parent = part.joint_parents[static_cast<std::size_t>(parent)];

			if (parent >= 0 && static_cast<std::size_t>(parent) < joint_count && resolved[static_cast<std::size_t>(parent)]) {
				const auto& rel = ji < part.rel_bind.size() ? part.rel_bind[ji] : matrix_identity();
				anim_global[ji] = matrix_mul(anim_global[static_cast<std::size_t>(parent)], rel);
			} else {
				anim_global[ji] = root_matrix;
			}
		}

		palette[ji] = matrix_mul(anim_global[ji], part.inverse_bind[ji]);
	}
}

// ============================================================
// Asset path matching
// ============================================================

bool asset_key_is_boundary_aligned(std::string_view path, std::string_view key, std::size_t pos) noexcept
{
	if (key.empty() || pos > path.size() || path.size() - pos < key.size()) return false;
	if (path.compare(pos, key.size(), key) != 0) return false;
	if (pos > 0) {
		const auto prev_ch = path[pos - 1];
		if (std::isalnum(static_cast<unsigned char>(prev_ch))) return false;
		if (prev_ch == '_' && pos >= 2 && std::isalnum(static_cast<unsigned char>(path[pos - 2]))) return false;
	}
	const auto after = pos + key.size();
	if (after < path.size()) {
		const auto next_ch = static_cast<unsigned char>(path[after]);
		if (std::isalnum(next_ch)) return false;
		if (path[after] == '_' && after + 1 < path.size() && std::isalpha(static_cast<unsigned char>(path[after + 1]))) return false;
	}
	return true;
}

bool path_contains_asset_key_aligned(std::string_view path, std::string_view asset_key) noexcept
{
	for (std::size_t pos = 0; pos <= path.size();) {
		const auto hit = path.find(asset_key, pos);
		if (hit == std::string_view::npos) return false;
		if (asset_key_is_boundary_aligned(path, asset_key, hit)) return true;
		pos = hit + 1;
	}
	return false;
}

[[nodiscard]] const ChamsAsset* match_asset_key_in_path(
	const std::unordered_map<std::string, ChamsAsset>& assets,
	std::string_view path_lower,
	int team)
{
	const ChamsAsset* best{};
	std::size_t best_len{};
	std::string best_tie_key;

	for (const auto& [asset_key, asset] : assets) {
		if (asset_key.size() < 5u) continue;
		if (!path_contains_asset_key_aligned(path_lower, asset_key)) continue;

		const bool key_tm  = asset_key.starts_with("tm_");
		const bool key_ctm = asset_key.starts_with("ctm_");
		if (team == 2 && key_ctm) continue;
		if (team == 3 && key_tm)  continue;

		const bool better_len = asset_key.size() > best_len;
		const bool tie_break  = asset_key.size() == best_len && best && asset_key < best_tie_key;
		if (better_len || tie_break) {
			best_len     = asset_key.size();
			best_tie_key = asset_key;
			best         = &asset;
		}
	}

	return best;
}

} // anonymous namespace

// ============================================================
// ChamsPlayerMeshes — public API
// ============================================================

std::string ChamsPlayerMeshes::model_key_from_path(std::string_view path)
{
	if (path.empty()) return {};

	std::string lowered(path);
	std::ranges::transform(lowered, lowered.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});

	const auto normalize_key = [](std::string key) -> std::string {
		if (const auto vmdl = key.find(".vmdl"); vmdl != std::string::npos) key.resize(vmdl);
		else if (const auto dot = key.find('.'); dot != std::string::npos) key.resize(dot);
		return key;
	};

	const auto looks_like_agent_key = [](std::string_view key) noexcept {
		return key.starts_with("ctm_") || key.starts_with("tm_") || key.starts_with("ct_");
	};

	{
		std::string best_stem;
		std::size_t best_stem_len{};
		for (std::size_t i = 0; i < lowered.size(); ++i) {
			const bool ctm = lowered.size() - i >= 4u && lowered.compare(i, 4, "ctm_") == 0;
			const bool tm  = !ctm && lowered.size() - i >= 3u && lowered.compare(i, 3, "tm_") == 0;
			if (!ctm && !tm) continue;

			const auto start = i;
			auto end = start;
			while (end < lowered.size()) {
				const auto ch = static_cast<unsigned char>(lowered[end]);
				if (!std::isalnum(ch) && lowered[end] != '_') break;
				++end;
			}

			auto stem = normalize_key(lowered.substr(start, end - start));
			if (looks_like_agent_key(stem) && stem.size() >= 5u && stem.size() > best_stem_len) {
				best_stem_len = stem.size();
				best_stem     = std::move(stem);
			}
			i = end > start ? end - 1 : end;
		}
		if (!best_stem.empty()) return best_stem;
	}

	static constexpr std::array<std::string_view, 5> k_markers{{
		"agents/models/","agents/","characters/models/","characters/","models/"
	}};

	for (const auto marker : k_markers) {
		const auto mpos = lowered.find(marker);
		if (mpos == std::string::npos) continue;
		auto rest = lowered.substr(mpos + marker.size());
		const auto slash = rest.find_last_of("/\\");
		auto candidate = slash != std::string::npos ? rest.substr(slash + 1) : rest;
		candidate = normalize_key(std::move(candidate));
		if (looks_like_agent_key(candidate)) return candidate;
	}

	auto end = lowered.size();
	while (end > 0 && (lowered[end-1] == '/' || lowered[end-1] == '\\')) --end;
	auto start = end;
	while (start > 0 && lowered[start-1] != '/' && lowered[start-1] != '\\') --start;
	return normalize_key(lowered.substr(start, end - start));
}

const ChamsAsset* ChamsPlayerMeshes::find_exact(std::string_view model_key) const
{
	if (model_key.empty()) return nullptr;
	std::string key(model_key);
	std::ranges::transform(key, key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

	if (const auto it = m_assets.find(key); it != m_assets.end()) return &it->second;

	auto base = key;
	while (true) {
		const auto variant = base.find("_variant");
		if (variant == std::string::npos) break;
		base.resize(variant);
		if (const auto it = m_assets.find(base); it != m_assets.end()) return &it->second;
	}
	return nullptr;
}

const ChamsAsset* ChamsPlayerMeshes::find_asset(std::string_view model_key) const
{
	return find_exact(model_key);
}

const ChamsAsset* ChamsPlayerMeshes::resolve_asset(const std::string& model_path, int team) const
{
	if (!model_path.empty()) {
		const auto path_lower = to_lower_copy(model_path);
		if (path_is_plausible_agent_model(path_lower)) {
			// 1. Exact key match
			const auto key = model_key_from_path(model_path);
			if (!key.empty()) {
				if (const auto* a = find_exact(key)) return a;
				if (key.starts_with("ct_")) {
					const auto alt = std::string("ctm_").append(key.substr(3));
					if (const auto* a = find_exact(alt)) return a;
				}
			}

			// 2. Fuzzy key match
			if (const auto* a = match_asset_key_in_path(m_assets, path_lower, team)) return a;
		}
	}

	// 3. Fallback to default team models
	if (team == 3) {
		if (const auto* a = find_exact("ctm_sas")) return a;
		if (const auto* a = find_exact("ctm_fbi")) return a;
		if (const auto* a = find_exact("ctm_diver_varianta")) return a;
	} else if (team == 2) {
		if (const auto* a = find_exact("tm_phoenix")) return a;
		if (const auto* a = find_exact("tm_professional_varf")) return a;
	}

	// 4. Any loaded model as final fallback
	if (!m_assets.empty())
		return &m_assets.begin()->second;

	return nullptr;
}

bool ChamsPlayerMeshes::load_glb_file(const std::filesystem::path& path, ID3D11Device* device)
{
	std::ifstream file{ path, std::ios::binary | std::ios::ate };
	if (!file) return false;

	const auto size = file.tellg();
	if (size <= 0) return false;

	std::vector<uint8_t> buffer(static_cast<std::size_t>(size));
	file.seekg(0);
	file.read(reinterpret_cast<char*>(buffer.data()), size);

	cgltf_options options{};
	cgltf_data* data{};
	if (cgltf_parse(&options, buffer.data(), buffer.size(), &data) != cgltf_result_success)
		return false;

	const auto path_utf8 = path.string();
	if (cgltf_load_buffers(&options, data, path_utf8.c_str()) != cgltf_result_success) {
		cgltf_free(data);
		return false;
	}

	ChamsAsset asset_data{};
	asset_data.key = path.stem().string();
	std::ranges::transform(asset_data.key, asset_data.key.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});

	SkinnedPart merged{};

	if (data->skins_count == 0) {
		cgltf_free(data);
		return false;
	}

	const cgltf_skin* primary_skin{};
	for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
		const auto& node = data->nodes[ni];
		if (!node.mesh) continue;

		if (node.skin) {
			if (!primary_skin) primary_skin = node.skin;

			std::string mesh_name;
			if (node.name && node.name[0] != '\0')       mesh_name = node.name;
			else if (node.mesh->name && node.mesh->name[0] != '\0') mesh_name = node.mesh->name;

			if (!should_load_mesh_for_chams(mesh_name)) continue;

			MeshSegment segment{};
			segment.node_index       = static_cast<std::size_t>(ni);
			segment.node_name        = std::move(mesh_name);
			segment.skinned          = true;
			segment.skin_joint_count = static_cast<uint32_t>(node.skin->joints_count);
			segment.vertex_offset    = merged.bind_positions.size();
			segment.tri_index_offset = merged.indices.size() / 3;

			for (cgltf_size pi = 0; pi < node.mesh->primitives_count; ++pi)
				append_primitive(node.mesh->primitives[pi], *node.skin, data, merged);

			push_mesh_segment(merged, std::move(segment));
		}
	}

	if (primary_skin && merged.inverse_bind.empty())
		load_skin_data(*primary_skin, data, merged);

	for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
		const auto& node = data->nodes[ni];
		if (!node.mesh || node.skin || merged.inverse_bind.empty()) continue;

		const auto rigid_joint = rigid_joint_for_node(node, ni);

		MeshSegment segment{};
		segment.node_index       = static_cast<std::size_t>(ni);
		segment.node_name        = node.name ? node.name : "";
		segment.skinned          = false;
		segment.rigid_joint      = rigid_joint;
		segment.vertex_offset    = merged.bind_positions.size();
		segment.tri_index_offset = merged.indices.size() / 3;

		// Treat as rigid: append with single joint weight
		if (node.mesh) {
			for (cgltf_size pi = 0; pi < node.mesh->primitives_count; ++pi) {
				const auto& prim = node.mesh->primitives[pi];
				if (prim.type != cgltf_primitive_type_triangles || merged.inverse_bind.empty()) continue;
				if (rigid_joint >= merged.inverse_bind.size()) continue;

				const cgltf_accessor* pos_acc{};
				for (cgltf_size ai = 0; ai < prim.attributes_count; ++ai)
					if (prim.attributes[ai].type == cgltf_attribute_type_position)
						{ pos_acc = prim.attributes[ai].data; break; }

				if (!pos_acc || pos_acc->count < 3) continue;

				float node_world[16]{};
				cgltf_node_transform_world(&node, node_world);
				const auto node_matrix = matrix_from_gltf_col_major(node_world);

				const auto base_vertex = static_cast<uint32_t>(merged.bind_positions.size());
				merged.bind_positions.resize(base_vertex + pos_acc->count);
				merged.joints.resize(base_vertex + pos_acc->count);
				merged.weights.resize(base_vertex + pos_acc->count);

				for (cgltf_size vi = 0; vi < pos_acc->count; ++vi) {
					float pos[3]{};
					cgltf_accessor_read_float(pos_acc, vi, pos, 3);
					const Vec3 local{ pos[0], pos[1], pos[2] };
					merged.bind_positions[base_vertex + vi] = transform_point(node_matrix, local);
					merged.joints[base_vertex + vi]  = { rigid_joint, rigid_joint, rigid_joint, rigid_joint };
					merged.weights[base_vertex + vi] = { 1.0f, 0.0f, 0.0f, 0.0f };
				}

				if (prim.indices) {
					merged.indices.reserve(merged.indices.size() + prim.indices->count);
					for (cgltf_size ii = 0; ii < prim.indices->count; ++ii)
						merged.indices.push_back(static_cast<uint32_t>(cgltf_accessor_read_index(prim.indices, ii)) + base_vertex);
				} else {
					for (uint32_t ii = 0; ii < static_cast<uint32_t>(pos_acc->count); ++ii)
						merged.indices.push_back(base_vertex + ii);
				}
			}
		}

		push_mesh_segment(merged, std::move(segment));
	}

	if (!primary_skin) { cgltf_free(data); return false; }
	cgltf_free(data);

	if (merged.bind_positions.empty() || merged.inverse_bind.empty() || merged.indices.size() < 3)
		return false;

	merged.indices_source      = merged.indices;
	merged.vertex_segment_ids  = build_vertex_segment_ids(merged);

	asset_data.body = std::move(merged);

	// Upload GPU buffers if device is available
	if (device) {
		const auto& body = asset_data.body;
		if (!body.bind_positions.empty() && !body.indices.empty() && !body.game_bones.empty()) {
			if (!g_chams_gpu.create_asset_buffers(
				device,
				body.bind_positions,
				body.joints,
				body.weights,
				body.game_bones,
				body.indices,
				body.vertex_segment_ids,
				asset_data.gpu))
			{
				asset_data.gpu = {};
			}
		}
	}

	const auto asset_key = asset_data.key;
	m_assets.emplace(asset_key, std::move(asset_data));
	return true;
}

void ChamsPlayerMeshes::ensure_gpu_pipeline(ID3D11Device* device)
{
	if (g_chams_gpu.ready()) return;
	// This is a no-op if already called; initialize() sets up the context
}

bool ChamsPlayerMeshes::initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
	this->shutdown();

	if (!device || !context) return false;

	if (!g_chams_gpu.initialize(device, context)) return false;

	std::unordered_set<std::string> seen;
	std::size_t loaded = 0;

	try {
		for (const auto& root : mesh_roots()) {
			if (!std::filesystem::is_directory(root)) continue;
			for (const auto& entry : std::filesystem::recursive_directory_iterator(
				root, std::filesystem::directory_options::skip_permission_denied))
			{
				if (!entry.is_regular_file() || entry.path().extension() != ".glb") continue;
				const auto stem = entry.path().stem().string();
				if (stem.starts_with("weapon_") || stem == "chicken" || stem == "hostage" || stem == "defuser") continue;
				if (!seen.insert(stem).second) continue;
				try {
					if (load_glb_file(entry.path(), device)) ++loaded;
				} catch (...) {}
			}
		}
	} catch (...) {}

	m_ready = loaded > 0;
	return m_ready;
}

void ChamsPlayerMeshes::shutdown()
{
	g_chams_gpu.shutdown();
	m_assets.clear();
	m_ready = false;
}

// ============================================================
// draw_player — main entry point called from esp.cpp
// ============================================================

void ChamsPlayerMeshes::draw_player(
	uintptr_t         pCSPlayerPawn,
	int               team,
	float             vis_factor,
	const Matrix4x4&  view_proj,
	const ChamsColor& vis_color,
	const ChamsColor& occ_color,
	bool              wireframe,
	float             wireframe_alpha)
{
	if (!m_ready || !g_chams_gpu.ready()) return;
	if (!pCSPlayerPawn) return;

	// --- resolve model path ---
	const auto game_scene_node = mem.Read<uintptr_t>(pCSPlayerPawn + offset::m_pGameSceneNode);
	if (!game_scene_node) return;

	std::string model_path;
	try_read_cmodel_display_path(game_scene_node, model_path);

	if (model_path.empty()) {
		// Fallback: read from m_modelState
		const auto model_state = game_scene_node + offset::m_modelState;
		const auto symbol_ptr = mem.Read<uintptr_t>(model_state + 0xA8);
		if (symbol_ptr)
			model_path = read_string_from_process(symbol_ptr, 192);

		if (model_path.empty()) {
			for (uintptr_t off = 0x18; off < 0x380; off += 8) {
				const auto cand_ptr = mem.Read<uintptr_t>(model_state + off);
				if (cand_ptr < 0x10000ULL || cand_ptr > 0x00007FFFFFFEFFFFULL) continue;
				auto cand = read_string_from_process(cand_ptr, 320);
				if (cand.size() >= 12u && is_candidate_model_path_string(to_lower_copy(cand))) {
					model_path = std::move(cand);
					break;
				}
			}
		}
	}

	const auto* asset = resolve_asset(model_path, team);
	if (!asset || !asset->gpu.vertex_buffer) return;

	// --- read bones ---
	uintptr_t bone_cache = mem.Read<uintptr_t>(game_scene_node + offset::m_modelState + 0x80);
	if (!bone_cache) return;

	const auto bone_data = read_bone_data(bone_cache);
	if (!bone_data.valid) return;

	// --- build joint palette ---
	build_joint_palette(asset->body, bone_data, m_palette, m_anim_global, m_resolved);
	if (m_palette.empty()) return;

	// --- sort depth ---
	const auto& root = bone_data.bones[0];
	const Vec3 root_pos{ root.position[0], root.position[1], root.position[2] };
	const float sort_depth = root_pos.length_sqr();

	// --- submit to GPU ---
	const std::span<const uint8_t> empty_seg{};
	const std::span<const uint8_t> empty_tri{};

	ChamsColor final_occ = occ_color;
	final_occ.a = static_cast<uint8_t>(wireframe ? wireframe_alpha * 255.0f : occ_color.a);

	g_chams_gpu.draw_immediate(
		asset->gpu,
		m_palette,
		empty_seg,
		empty_tri,
		VisibilityType::Global,
		vis_color,
		final_occ,
		vis_factor,
		view_proj,
		wireframe,
		1.0f);
}

} // namespace chams

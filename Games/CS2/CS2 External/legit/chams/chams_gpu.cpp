// chams_gpu.cpp — D3D11 GPU pipeline for player chams.
// Ported from axum systems/impl/mesh_gpu.cpp into SunSet's chams:: namespace.

#include "chams_gpu.h"
#include "chams_shaders.h"

#include <algorithm>
#include <cstring>

namespace chams {

namespace {

	constexpr uint32_t k_max_shader_joints = 256;

	struct alignas(16) float4x4 {
		float m[4][4]{};
	};

	[[nodiscard]] float4x4 matrix3x4_to_hlsl(const Matrix3x4& in) noexcept
	{
		float4x4 out{};
		for (int row = 0; row < 3; ++row)
			for (int col = 0; col < 4; ++col)
				out.m[row][col] = in.mat[row][col];
		out.m[3][3] = 1.0f;
		return out;
	}

} // anonymous namespace

// ============================================================
// initialize / shutdown
// ============================================================

bool ChamsMeshGpuRenderer::initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
	this->shutdown();

	if (!device || !context)
		return false;

	m_device  = device;
	m_context = context;

	if (!this->create_pipeline()) {
		this->shutdown();
		return false;
	}

	m_ready = true;
	return true;
}

void ChamsMeshGpuRenderer::shutdown()
{
	m_queue.clear();
	m_ready      = false;
	m_state_saved = false;

	m_frame_cb.Reset();
	m_bones_cb.Reset();
	m_bones_srv.Reset();
	m_segment_vis_cb.Reset();
	m_triangle_vis_cb.Reset();
	m_triangle_vis_srv.Reset();
	m_vs.Reset();
	m_ps.Reset();
	m_layout.Reset();
	m_raster.Reset();
	m_raster_wireframe.Reset();
	m_blend.Reset();
	m_depth_off.Reset();

	m_device  = nullptr;
	m_context = nullptr;
}

// ============================================================
// create_pipeline
// ============================================================

bool ChamsMeshGpuRenderer::create_pipeline()
{
	Microsoft::WRL::ComPtr<ID3DBlob> vs_blob{};
	Microsoft::WRL::ComPtr<ID3DBlob> ps_blob{};
	Microsoft::WRL::ComPtr<ID3DBlob> error_blob{};

	auto hr = D3DCompile(
		chams_shaders::vertex_hlsl,
		std::strlen(chams_shaders::vertex_hlsl),
		nullptr, nullptr, nullptr,
		"main", "vs_5_0",
		D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
		&vs_blob, &error_blob);

	if (FAILED(hr))
		return false;

	hr = m_device->CreateVertexShader(vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), nullptr, &m_vs);
	if (FAILED(hr))
		return false;

	const D3D11_INPUT_ELEMENT_DESC layout[] = {
		{ "POSITION",     0, DXGI_FORMAT_R32G32B32_FLOAT,    0, offsetof(ChamsMeshGpuVertex, position),  D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "BLENDINDICES", 0, DXGI_FORMAT_R32G32B32A32_UINT,  0, offsetof(ChamsMeshGpuVertex, joints),    D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "BLENDWEIGHT",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(ChamsMeshGpuVertex, weights),   D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD",     0, DXGI_FORMAT_R32_UINT,           0, offsetof(ChamsMeshGpuVertex, segment_id),  D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD",     1, DXGI_FORMAT_R32_UINT,           0, offsetof(ChamsMeshGpuVertex, triangle_id), D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};

	hr = m_device->CreateInputLayout(layout, 5, vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), &m_layout);
	if (FAILED(hr))
		return false;

	error_blob.Reset();
	hr = D3DCompile(
		chams_shaders::pixel_hlsl,
		std::strlen(chams_shaders::pixel_hlsl),
		nullptr, nullptr, nullptr,
		"main", "ps_5_0",
		D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
		&ps_blob, &error_blob);

	if (FAILED(hr))
		return false;

	hr = m_device->CreatePixelShader(ps_blob->GetBufferPointer(), ps_blob->GetBufferSize(), nullptr, &m_ps);
	if (FAILED(hr))
		return false;

	// --- constant buffers ---
	D3D11_BUFFER_DESC cb_desc{};
	cb_desc.Usage          = D3D11_USAGE_DYNAMIC;
	cb_desc.BindFlags      = D3D11_BIND_CONSTANT_BUFFER;
	cb_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	cb_desc.ByteWidth = sizeof(frame_cb_data);
	hr = m_device->CreateBuffer(&cb_desc, nullptr, &m_frame_cb);
	if (FAILED(hr)) return false;

	// --- structured bone buffer (SRV) ---
	D3D11_BUFFER_DESC bones_desc{};
	bones_desc.ByteWidth          = k_max_shader_joints * sizeof(float4x4);
	bones_desc.Usage              = D3D11_USAGE_DYNAMIC;
	bones_desc.BindFlags          = D3D11_BIND_SHADER_RESOURCE;
	bones_desc.CPUAccessFlags     = D3D11_CPU_ACCESS_WRITE;
	bones_desc.MiscFlags          = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	bones_desc.StructureByteStride = sizeof(float4x4);

	hr = m_device->CreateBuffer(&bones_desc, nullptr, &m_bones_cb);
	if (FAILED(hr)) return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc{};
	srv_desc.Format              = DXGI_FORMAT_UNKNOWN;
	srv_desc.ViewDimension       = D3D11_SRV_DIMENSION_BUFFER;
	srv_desc.Buffer.NumElements  = k_max_shader_joints;

	hr = m_device->CreateShaderResourceView(m_bones_cb.Get(), &srv_desc, &m_bones_srv);
	if (FAILED(hr)) return false;

	// --- segment visibility CB ---
	cb_desc.ByteWidth = sizeof(segment_vis_cb_data);
	hr = m_device->CreateBuffer(&cb_desc, nullptr, &m_segment_vis_cb);
	if (FAILED(hr)) return false;

	// --- triangle visibility SRV ---
	D3D11_BUFFER_DESC tri_vis_desc{};
	tri_vis_desc.ByteWidth           = k_mesh_gpu_max_triangles * sizeof(float);
	tri_vis_desc.Usage               = D3D11_USAGE_DYNAMIC;
	tri_vis_desc.BindFlags           = D3D11_BIND_SHADER_RESOURCE;
	tri_vis_desc.CPUAccessFlags      = D3D11_CPU_ACCESS_WRITE;
	tri_vis_desc.MiscFlags           = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	tri_vis_desc.StructureByteStride = sizeof(float);

	hr = m_device->CreateBuffer(&tri_vis_desc, nullptr, &m_triangle_vis_cb);
	if (FAILED(hr)) return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC tri_srv_desc{};
	tri_srv_desc.Format             = DXGI_FORMAT_UNKNOWN;
	tri_srv_desc.ViewDimension      = D3D11_SRV_DIMENSION_BUFFER;
	tri_srv_desc.Buffer.NumElements = k_mesh_gpu_max_triangles;

	hr = m_device->CreateShaderResourceView(m_triangle_vis_cb.Get(), &tri_srv_desc, &m_triangle_vis_srv);
	if (FAILED(hr)) return false;

	m_triangle_vis_upload.resize(k_mesh_gpu_max_triangles, 0.0f);

	// --- rasterizer states ---
	D3D11_RASTERIZER_DESC raster_desc{};
	raster_desc.FillMode        = D3D11_FILL_SOLID;
	raster_desc.CullMode        = D3D11_CULL_BACK;
	raster_desc.ScissorEnable   = FALSE;
	raster_desc.DepthClipEnable = TRUE;

	hr = m_device->CreateRasterizerState(&raster_desc, &m_raster);
	if (FAILED(hr)) return false;

	raster_desc.FillMode = D3D11_FILL_WIREFRAME;
	hr = m_device->CreateRasterizerState(&raster_desc, &m_raster_wireframe);
	if (FAILED(hr)) return false;

	// --- blend state (alpha blending) ---
	D3D11_BLEND_DESC blend_desc{};
	blend_desc.RenderTarget[0].BlendEnable           = TRUE;
	blend_desc.RenderTarget[0].SrcBlend              = D3D11_BLEND_SRC_ALPHA;
	blend_desc.RenderTarget[0].DestBlend             = D3D11_BLEND_INV_SRC_ALPHA;
	blend_desc.RenderTarget[0].BlendOp               = D3D11_BLEND_OP_ADD;
	blend_desc.RenderTarget[0].SrcBlendAlpha         = D3D11_BLEND_ONE;
	blend_desc.RenderTarget[0].DestBlendAlpha        = D3D11_BLEND_INV_SRC_ALPHA;
	blend_desc.RenderTarget[0].BlendOpAlpha          = D3D11_BLEND_OP_ADD;
	blend_desc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

	hr = m_device->CreateBlendState(&blend_desc, &m_blend);
	if (FAILED(hr)) return false;

	// --- depth stencil (disabled depth test for overlay) ---
	D3D11_DEPTH_STENCIL_DESC depth_desc{};
	depth_desc.DepthEnable    = FALSE;
	depth_desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;

	hr = m_device->CreateDepthStencilState(&depth_desc, &m_depth_off);
	return SUCCEEDED(hr);
}

// ============================================================
// create_asset_buffers
// ============================================================

bool ChamsMeshGpuRenderer::create_asset_buffers(
	ID3D11Device* device,
	const std::vector<Vec3>&                    bind_positions,
	const std::vector<std::array<uint16_t, 4>>& joints,
	const std::vector<std::array<float, 4>>&    weights,
	const std::vector<uint32_t>&                joint_game_bones,
	const std::vector<uint32_t>&                indices,
	const std::vector<uint32_t>&                vertex_segment_ids,
	ChamsMeshGpuAsset& out)
{
	out = {};

	if (!device || bind_positions.empty() || indices.empty() || joint_game_bones.empty())
		return false;

	const auto tri_count = indices.size() / 3;
	std::vector<ChamsMeshGpuVertex> vertices{};
	std::vector<uint32_t>           flat_indices{};
	vertices.reserve(tri_count * 3);
	flat_indices.reserve(tri_count * 3);

	for (std::size_t ti = 0; ti < tri_count; ++ti) {
		for (int corner = 0; corner < 3; ++corner) {
			const auto src = indices[ti * 3 + static_cast<std::size_t>(corner)];
			if (src >= bind_positions.size())
				continue;

			ChamsMeshGpuVertex vertex{};
			vertex.position[0] = bind_positions[src].x;
			vertex.position[1] = bind_positions[src].y;
			vertex.position[2] = bind_positions[src].z;
			vertex.segment_id  = src < vertex_segment_ids.size() ? vertex_segment_ids[src] : 0u;
			vertex.triangle_id = static_cast<uint32_t>(ti);

			if (src < joints.size() && src < weights.size()) {
				for (int k = 0; k < 4; ++k) {
					vertex.joints[k]  = joints[src][k];
					vertex.weights[k] = weights[src][k];
				}
			}

			flat_indices.push_back(static_cast<uint32_t>(vertices.size()));
			vertices.push_back(vertex);
		}
	}

	if (vertices.empty() || flat_indices.empty())
		return false;

	D3D11_BUFFER_DESC vb_desc{};
	vb_desc.ByteWidth  = static_cast<UINT>(vertices.size() * sizeof(ChamsMeshGpuVertex));
	vb_desc.Usage      = D3D11_USAGE_DEFAULT;
	vb_desc.BindFlags  = D3D11_BIND_VERTEX_BUFFER;

	D3D11_SUBRESOURCE_DATA vb_data{};
	vb_data.pSysMem = vertices.data();

	if (FAILED(device->CreateBuffer(&vb_desc, &vb_data, &out.vertex_buffer)))
		return false;

	D3D11_BUFFER_DESC ib_desc{};
	ib_desc.ByteWidth = static_cast<UINT>(flat_indices.size() * sizeof(uint32_t));
	ib_desc.Usage     = D3D11_USAGE_DEFAULT;
	ib_desc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA ib_data{};
	ib_data.pSysMem = flat_indices.data();

	if (FAILED(device->CreateBuffer(&ib_desc, &ib_data, &out.index_buffer))) {
		out.vertex_buffer.Reset();
		return false;
	}

	out.vertex_count = static_cast<uint32_t>(vertices.size());
	out.index_count  = static_cast<uint32_t>(flat_indices.size());
	out.joint_count  = static_cast<uint32_t>(
		std::min(joint_game_bones.size(), static_cast<std::size_t>(k_max_shader_joints)));
	out.segment_count = 0;
	for (const auto seg_id : vertex_segment_ids)
		out.segment_count = std::max(out.segment_count, seg_id + 1);

	out.joint_game_bones = joint_game_bones;
	if (out.joint_game_bones.size() > k_max_shader_joints)
		out.joint_game_bones.resize(k_max_shader_joints);

	return true;
}

// ============================================================
// Frame management
// ============================================================

void ChamsMeshGpuRenderer::begin_frame()
{
	m_queue.clear();
}

// ============================================================
// queue_draw
// ============================================================

void ChamsMeshGpuRenderer::queue_draw(
	const ChamsMeshGpuAsset& mesh,
	const std::vector<Matrix3x4>& palette,
	std::span<const uint8_t> segment_visible,
	std::span<const uint8_t> triangle_visible,
	VisibilityType           visibility,
	const ChamsColor& vis_color,
	const ChamsColor& occ_color,
	float             global_visible,
	float             sort_depth)
{
	if (!m_ready || !mesh.vertex_buffer || !mesh.index_buffer || palette.empty())
		return;

	queued_draw draw{};
	draw.mesh       = &mesh;
	draw.palette    = palette;
	draw.visibility = visibility;
	draw.segment_visible_count = static_cast<uint32_t>(
		std::min(segment_visible.size(), k_mesh_gpu_max_segments));
	for (std::size_t i = 0; i < draw.segment_visible_count; ++i)
		draw.segment_visible[i] = segment_visible[i];

	draw.triangle_visible.assign(triangle_visible.begin(), triangle_visible.end());
	draw.vis_color      = vis_color;
	draw.occ_color      = occ_color;
	draw.global_visible = global_visible;
	draw.sort_depth     = sort_depth;
	m_queue.push_back(std::move(draw));
}

// ============================================================
// State save / restore
// ============================================================

void ChamsMeshGpuRenderer::save_state()
{
	if (m_state_saved) return;

	m_context->VSGetShader(&m_saved_vs, nullptr, nullptr);
	m_context->PSGetShader(&m_saved_ps, nullptr, nullptr);
	m_context->IAGetInputLayout(&m_saved_layout);
	m_context->VSGetConstantBuffers(0, 4, m_saved_vs_cb[0].GetAddressOf());
	m_context->PSGetConstantBuffers(0, 4, m_saved_ps_cb[0].GetAddressOf());
	m_context->VSGetShaderResources(0, 1, m_saved_bones_srv.GetAddressOf());
	m_context->PSGetShaderResources(1, 1, m_saved_triangle_vis_srv.GetAddressOf());
	m_context->RSGetState(&m_saved_raster);
	m_context->OMGetBlendState(&m_saved_blend, m_saved_blend_factor, &m_saved_blend_mask);
	m_context->OMGetDepthStencilState(&m_saved_depth, &m_saved_stencil_ref);

	ID3D11Buffer* vb{};
	m_context->IAGetVertexBuffers(0, 1, &vb, &m_saved_vb_stride, &m_saved_vb_offset);
	m_saved_vb = vb;
	if (vb) vb->Release();

	m_context->IAGetIndexBuffer(&m_saved_ib, &m_saved_ib_format, &m_saved_ib_offset);
	m_context->IAGetPrimitiveTopology(&m_saved_topology);

	m_state_saved = true;
}

void ChamsMeshGpuRenderer::restore_state()
{
	if (!m_state_saved) return;

	m_context->VSSetShader(m_saved_vs.Get(), nullptr, 0);
	m_context->PSSetShader(m_saved_ps.Get(), nullptr, 0);
	m_context->IASetInputLayout(m_saved_layout.Get());
	m_context->VSSetConstantBuffers(0, 4, m_saved_vs_cb[0].GetAddressOf());
	m_context->PSSetConstantBuffers(0, 4, m_saved_ps_cb[0].GetAddressOf());
	if (m_saved_bones_srv)
		m_context->VSSetShaderResources(0, 1, m_saved_bones_srv.GetAddressOf());
	if (m_saved_triangle_vis_srv)
		m_context->PSSetShaderResources(1, 1, m_saved_triangle_vis_srv.GetAddressOf());

	m_context->RSSetState(m_saved_raster.Get());
	m_context->OMSetBlendState(m_saved_blend.Get(), m_saved_blend_factor, m_saved_blend_mask);
	m_context->OMSetDepthStencilState(m_saved_depth.Get(), m_saved_stencil_ref);

	if (m_saved_vb)
		m_context->IASetVertexBuffers(0, 1, m_saved_vb.GetAddressOf(), &m_saved_vb_stride, &m_saved_vb_offset);
	if (m_saved_ib)
		m_context->IASetIndexBuffer(m_saved_ib.Get(), m_saved_ib_format, m_saved_ib_offset);
	m_context->IASetPrimitiveTopology(m_saved_topology);

	m_saved_vs.Reset();
	m_saved_ps.Reset();
	m_saved_layout.Reset();
	for (auto& cb : m_saved_vs_cb) cb.Reset();
	for (auto& cb : m_saved_ps_cb) cb.Reset();
	m_saved_raster.Reset();
	m_saved_blend.Reset();
	m_saved_depth.Reset();
	m_saved_vb.Reset();
	m_saved_ib.Reset();
	m_saved_bones_srv.Reset();
	m_saved_triangle_vis_srv.Reset();

	m_state_saved = false;
}

// ============================================================
// bind_pipeline
// ============================================================

void ChamsMeshGpuRenderer::bind_pipeline()
{
	m_context->IASetInputLayout(m_layout.Get());
	m_context->VSSetShader(m_vs.Get(), nullptr, 0);
	m_context->PSSetShader(m_ps.Get(), nullptr, 0);
	m_context->RSSetState(m_raster.Get());

	const float blend_factor[4]{ 0.0f, 0.0f, 0.0f, 0.0f };
	m_context->OMSetBlendState(m_blend.Get(), blend_factor, 0xFFFFFFFFu);
	m_context->OMSetDepthStencilState(m_depth_off.Get(), 0);
}

// ============================================================
// draw_instance
// ============================================================

void ChamsMeshGpuRenderer::draw_instance(const queued_draw& draw, const Matrix4x4& view_proj)
{
	const auto& mesh = *draw.mesh;

	const uint32_t vis_mode = static_cast<uint32_t>(draw.visibility);

	frame_cb_data frame{};
	std::memcpy(frame.view_proj, view_proj.mat, sizeof(frame.view_proj));
	frame.vis_color[0] = draw.vis_color.r / 255.0f;
	frame.vis_color[1] = draw.vis_color.g / 255.0f;
	frame.vis_color[2] = draw.vis_color.b / 255.0f;
	frame.vis_color[3] = draw.vis_color.a / 255.0f;
	frame.occ_color[0] = draw.occ_color.r / 255.0f;
	frame.occ_color[1] = draw.occ_color.g / 255.0f;
	frame.occ_color[2] = draw.occ_color.b / 255.0f;
	frame.occ_color[3] = draw.occ_color.a / 255.0f;
	frame.vis_mode         = vis_mode;
	frame.global_vis       = std::clamp(draw.global_visible, 0.0f, 1.0f);
	frame.wireframe        = draw.wireframe ? 1u : 0u;
	frame.wireframe_density = std::clamp(draw.wireframe_density, 0.0f, 1.0f);

	{
		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(m_context->Map(m_frame_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
			std::memcpy(mapped.pData, &frame, sizeof(frame));
			m_context->Unmap(m_frame_cb.Get(), 0);
		}
	}

	const auto palette_count = std::min(draw.palette.size(), static_cast<std::size_t>(k_max_shader_joints));
	{
		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(m_context->Map(m_bones_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
			auto* dst = static_cast<float4x4*>(mapped.pData);
			for (std::size_t ji = 0; ji < palette_count; ++ji)
				dst[ji] = matrix3x4_to_hlsl(draw.palette[ji]);
			m_context->Unmap(m_bones_cb.Get(), 0);
		}
	}

	segment_vis_cb_data seg_vis{};
	for (std::size_t si = 0; si < k_mesh_gpu_max_segments; ++si)
		seg_vis.segment_vis[si] = si < draw.segment_visible_count && draw.segment_visible[si] ? 1.0f : 0.0f;

	{
		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(m_context->Map(m_segment_vis_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
			std::memcpy(mapped.pData, &seg_vis, sizeof(seg_vis));
			m_context->Unmap(m_segment_vis_cb.Get(), 0);
		}
	}

	const auto tri_count   = std::min(draw.triangle_visible.size(), static_cast<std::size_t>(k_mesh_gpu_max_triangles));
	const auto upload_bytes = (vis_mode == 2u && tri_count > 0) ? tri_count * sizeof(float) : 0u;

	if (upload_bytes > 0) {
		for (std::size_t ti = 0; ti < tri_count; ++ti)
			m_triangle_vis_upload[ti] = draw.triangle_visible[ti] ? 1.0f : 0.0f;
	}

	{
		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(m_context->Map(m_triangle_vis_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
			if (upload_bytes > 0)
				std::memcpy(mapped.pData, m_triangle_vis_upload.data(), upload_bytes);
			m_context->Unmap(m_triangle_vis_cb.Get(), 0);
		}
	}

	ID3D11Buffer* vs_cbs[] = { m_frame_cb.Get(), m_segment_vis_cb.Get() };
	m_context->VSSetConstantBuffers(0, 2, vs_cbs);
	m_context->PSSetConstantBuffers(0, 2, vs_cbs);
	m_context->VSSetShaderResources(0, 1, m_bones_srv.GetAddressOf());
	m_context->PSSetShaderResources(1, 1, m_triangle_vis_srv.GetAddressOf());

	const UINT stride = sizeof(ChamsMeshGpuVertex);
	UINT offset = 0;
	m_context->IASetVertexBuffers(0, 1, mesh.vertex_buffer.GetAddressOf(), &stride, &offset);
	m_context->IASetIndexBuffer(mesh.index_buffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	m_context->DrawIndexed(mesh.index_count, 0, 0);
}

// ============================================================
// begin_pass / end_pass
// ============================================================

void ChamsMeshGpuRenderer::begin_pass()
{
	if (!m_ready || m_pass_active) return;
	this->save_state();
	this->bind_pipeline();
	m_pass_active = true;
}

void ChamsMeshGpuRenderer::end_pass()
{
	if (!m_pass_active) return;
	this->restore_state();
	m_pass_active = false;
}

// ============================================================
// draw_immediate
// ============================================================

void ChamsMeshGpuRenderer::draw_immediate(
	const ChamsMeshGpuAsset& mesh,
	const std::vector<Matrix3x4>& palette,
	std::span<const uint8_t> segment_visible,
	std::span<const uint8_t> triangle_visible,
	VisibilityType           visibility,
	const ChamsColor& vis_color,
	const ChamsColor& occ_color,
	float             global_visible,
	const Matrix4x4& view_proj,
	bool              wireframe,
	float             wireframe_density)
{
	if (!m_ready || !mesh.vertex_buffer || palette.empty()) return;

	if (!m_pass_active)
		this->begin_pass();

	if (wireframe && m_raster_wireframe)
		m_context->RSSetState(m_raster_wireframe.Get());
	else
		m_context->RSSetState(m_raster.Get());

	queued_draw draw{};
	draw.mesh       = &mesh;
	draw.palette    = palette;
	draw.visibility = visibility;
	draw.vis_color  = vis_color;
	draw.occ_color  = occ_color;
	draw.global_visible     = global_visible;
	draw.wireframe          = wireframe;
	draw.wireframe_density  = wireframe_density;
	draw.segment_visible_count = static_cast<uint32_t>(
		std::min(segment_visible.size(), k_mesh_gpu_max_segments));
	for (std::size_t i = 0; i < draw.segment_visible_count; ++i)
		draw.segment_visible[i] = segment_visible[i];
	draw.triangle_visible.assign(triangle_visible.begin(), triangle_visible.end());

	this->draw_instance(draw, view_proj);

	if (m_raster)
		m_context->RSSetState(m_raster.Get());
}

// ============================================================
// flush
// ============================================================

void ChamsMeshGpuRenderer::flush(const Matrix4x4& view_proj)
{
	if (!m_ready || m_queue.empty()) return;

	std::ranges::sort(m_queue, [](const queued_draw& a, const queued_draw& b) {
		return a.sort_depth > b.sort_depth;
	});

	this->begin_pass();

	for (const auto& draw : m_queue)
		this->draw_instance(draw, view_proj);

	this->end_pass();
	m_queue.clear();
}

} // namespace chams

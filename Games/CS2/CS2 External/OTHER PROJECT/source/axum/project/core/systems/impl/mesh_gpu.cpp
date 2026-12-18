#include <stdafx.hpp>

#include <d3dcompiler.h>

#include <core/systems/chams_shaders.hpp>
#include <core/systems/mesh_gpu.hpp>

namespace systems {

	namespace
	{
		constexpr std::uint32_t k_max_shader_joints = 256;
		constexpr std::uint32_t k_max_shader_game_bones = 128;

		struct float4x4
		{
			float m[ 4 ][ 4 ]{};
		};

		[[nodiscard]] float4x4 matrix3x4_to_hls( const math::matrix3x4& in ) noexcept
		{
			float4x4 out{};
			for ( int row = 0; row < 3; ++row )
			{
				for ( int col = 0; col < 4; ++col )
				{
					out.m[ row ][ col ] = in.mat[ row ][ col ];
				}
			}

			out.m[ 3 ][ 3 ] = 1.0f;
			return out;
		}
	}

	bool mesh_gpu_renderer::initialize( ID3D11Device* device, ID3D11DeviceContext* context )
	{
		this->shutdown( );

		if ( !device || !context )
		{
			return false;
		}

		this->m_device = device;
		this->m_context = context;

		if ( !this->create_pipeline( ) )
		{
			this->shutdown( );
			return false;
		}

		this->m_ready = true;
		return true;
	}

	void mesh_gpu_renderer::shutdown( )
	{
		this->m_queue.clear( );
		this->m_ready = false;
		this->m_state_saved = false;

		this->m_frame_cb.Reset( );
		this->m_bones_cb.Reset( );
		this->m_bones_srv.Reset( );
		this->m_segment_vis_cb.Reset( );
		this->m_triangle_vis_cb.Reset( );
		this->m_triangle_vis_srv.Reset( );
		this->m_vs.Reset( );
		this->m_ps.Reset( );
		this->m_layout.Reset( );
		this->m_raster.Reset( );
		this->m_raster_wireframe.Reset( );
		this->m_blend.Reset( );
		this->m_depth_off.Reset( );

		this->m_device = nullptr;
		this->m_context = nullptr;
	}

	bool mesh_gpu_renderer::create_pipeline( )
	{
		Microsoft::WRL::ComPtr<ID3DBlob> vs_blob{};
		Microsoft::WRL::ComPtr<ID3DBlob> ps_blob{};
		Microsoft::WRL::ComPtr<ID3DBlob> error_blob{};

		auto hr = D3DCompile(
			chams_shaders::vertex_hlsl,
			std::strlen( chams_shaders::vertex_hlsl ),
			nullptr,
			nullptr,
			nullptr,
			"main",
			"vs_5_0",
			D3DCOMPILE_OPTIMIZATION_LEVEL3,
			0,
			&vs_blob,
			&error_blob
		);

		if ( FAILED( hr ) )
		{
			if ( error_blob )
			{
				( void )error_blob;
			}

			return false;
		}

		hr = this->m_device->CreateVertexShader( vs_blob->GetBufferPointer( ), vs_blob->GetBufferSize( ), nullptr, &this->m_vs );
		if ( FAILED( hr ) )
		{
			return false;
		}

		const D3D11_INPUT_ELEMENT_DESC layout[ ]
		{
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof( mesh_gpu_vertex, position ), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "BLENDINDICES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, offsetof( mesh_gpu_vertex, joints ), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "BLENDWEIGHT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof( mesh_gpu_vertex, weights ), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32_UINT, 0, offsetof( mesh_gpu_vertex, segment_id ), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 1, DXGI_FORMAT_R32_UINT, 0, offsetof( mesh_gpu_vertex, triangle_id ), D3D11_INPUT_PER_VERTEX_DATA, 0 },
		};

		hr = this->m_device->CreateInputLayout( layout, 5, vs_blob->GetBufferPointer( ), vs_blob->GetBufferSize( ), &this->m_layout );
		if ( FAILED( hr ) )
		{
			return false;
		}

		error_blob.Reset( );
		hr = D3DCompile(
			chams_shaders::pixel_hlsl,
			std::strlen( chams_shaders::pixel_hlsl ),
			nullptr,
			nullptr,
			nullptr,
			"main",
			"ps_5_0",
			D3DCOMPILE_OPTIMIZATION_LEVEL3,
			0,
			&ps_blob,
			&error_blob
		);

		if ( FAILED( hr ) )
		{
			if ( error_blob )
			{
				( void )error_blob;
			}

			return false;
		}

		hr = this->m_device->CreatePixelShader( ps_blob->GetBufferPointer( ), ps_blob->GetBufferSize( ), nullptr, &this->m_ps );
		if ( FAILED( hr ) )
		{
			return false;
		}

		D3D11_BUFFER_DESC cb_desc{};
		cb_desc.Usage = D3D11_USAGE_DYNAMIC;
		cb_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		cb_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

		cb_desc.ByteWidth = sizeof( frame_cb_data );
		hr = this->m_device->CreateBuffer( &cb_desc, nullptr, &this->m_frame_cb );
		if ( FAILED( hr ) )
		{
			return false;
		}

		D3D11_BUFFER_DESC bones_desc{};
		bones_desc.ByteWidth = k_max_shader_joints * sizeof( float4x4 );
		bones_desc.Usage = D3D11_USAGE_DYNAMIC;
		bones_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		bones_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		bones_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		bones_desc.StructureByteStride = sizeof( float4x4 );

		hr = this->m_device->CreateBuffer( &bones_desc, nullptr, &this->m_bones_cb );
		if ( FAILED( hr ) )
		{
			return false;
		}

		D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc{};
		srv_desc.Format = DXGI_FORMAT_UNKNOWN;
		srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
		srv_desc.Buffer.NumElements = k_max_shader_joints;

		hr = this->m_device->CreateShaderResourceView( this->m_bones_cb.Get( ), &srv_desc, &this->m_bones_srv );
		if ( FAILED( hr ) )
		{
			return false;
		}

		cb_desc.ByteWidth = sizeof( segment_vis_cb_data );
		hr = this->m_device->CreateBuffer( &cb_desc, nullptr, &this->m_segment_vis_cb );
		if ( FAILED( hr ) )
		{
			return false;
		}

		D3D11_BUFFER_DESC tri_vis_desc{};
		tri_vis_desc.ByteWidth = k_mesh_gpu_max_triangles * sizeof( float );
		tri_vis_desc.Usage = D3D11_USAGE_DYNAMIC;
		tri_vis_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		tri_vis_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		tri_vis_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		tri_vis_desc.StructureByteStride = sizeof( float );

		hr = this->m_device->CreateBuffer( &tri_vis_desc, nullptr, &this->m_triangle_vis_cb );
		if ( FAILED( hr ) )
		{
			return false;
		}

		D3D11_SHADER_RESOURCE_VIEW_DESC tri_srv_desc{};
		tri_srv_desc.Format = DXGI_FORMAT_UNKNOWN;
		tri_srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
		tri_srv_desc.Buffer.NumElements = k_mesh_gpu_max_triangles;

		hr = this->m_device->CreateShaderResourceView( this->m_triangle_vis_cb.Get( ), &tri_srv_desc, &this->m_triangle_vis_srv );
		if ( FAILED( hr ) )
		{
			return false;
		}

		this->m_triangle_vis_upload.resize( k_mesh_gpu_max_triangles, 0.0f );

		D3D11_RASTERIZER_DESC raster_desc{};
		raster_desc.FillMode = D3D11_FILL_SOLID;
		raster_desc.CullMode = D3D11_CULL_BACK;
		raster_desc.ScissorEnable = FALSE;
		raster_desc.DepthClipEnable = TRUE;

		hr = this->m_device->CreateRasterizerState( &raster_desc, &this->m_raster );
		if ( FAILED( hr ) )
		{
			return false;
		}

		raster_desc.FillMode = D3D11_FILL_WIREFRAME;
		hr = this->m_device->CreateRasterizerState( &raster_desc, &this->m_raster_wireframe );
		if ( FAILED( hr ) )
		{
			return false;
		}

		D3D11_BLEND_DESC blend_desc{};
		blend_desc.RenderTarget[ 0 ].BlendEnable = TRUE;
		blend_desc.RenderTarget[ 0 ].SrcBlend = D3D11_BLEND_SRC_ALPHA;
		blend_desc.RenderTarget[ 0 ].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
		blend_desc.RenderTarget[ 0 ].BlendOp = D3D11_BLEND_OP_ADD;
		blend_desc.RenderTarget[ 0 ].SrcBlendAlpha = D3D11_BLEND_ONE;
		blend_desc.RenderTarget[ 0 ].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
		blend_desc.RenderTarget[ 0 ].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		blend_desc.RenderTarget[ 0 ].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

		hr = this->m_device->CreateBlendState( &blend_desc, &this->m_blend );
		if ( FAILED( hr ) )
		{
			return false;
		}

		D3D11_DEPTH_STENCIL_DESC depth_desc{};
		depth_desc.DepthEnable = FALSE;
		depth_desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;

		hr = this->m_device->CreateDepthStencilState( &depth_desc, &this->m_depth_off );
		return SUCCEEDED( hr );
	}

	bool mesh_gpu_renderer::create_asset_buffers(
		ID3D11Device* device,
		const std::vector<math::vector3>& bind_positions,
		const std::vector<std::array<std::uint16_t, 4>>& joints,
		const std::vector<std::array<float, 4>>& weights,
		const std::vector<std::uint32_t>& joint_game_bones,
		const std::vector<std::uint32_t>& indices,
		const std::vector<std::uint32_t>& vertex_segment_ids,
		mesh_gpu_asset& out )
	{
		out = {};

		if ( !device || bind_positions.empty( ) || indices.empty( ) || joint_game_bones.empty( ) )
		{
			return false;
		}

		const auto tri_count = indices.size( ) / 3;
		std::vector<mesh_gpu_vertex> vertices{};
		std::vector<std::uint32_t> flat_indices{};
		vertices.reserve( tri_count * 3 );
		flat_indices.reserve( tri_count * 3 );

		for ( std::size_t ti = 0; ti < tri_count; ++ti )
		{
			for ( int corner = 0; corner < 3; ++corner )
			{
				const auto src = indices[ ti * 3 + static_cast< std::size_t >( corner ) ];
				if ( src >= bind_positions.size( ) )
				{
					continue;
				}

				mesh_gpu_vertex vertex{};
				vertex.position[ 0 ] = bind_positions[ src ].x;
				vertex.position[ 1 ] = bind_positions[ src ].y;
				vertex.position[ 2 ] = bind_positions[ src ].z;
				vertex.segment_id = src < vertex_segment_ids.size( ) ? vertex_segment_ids[ src ] : 0u;
				vertex.triangle_id = static_cast< std::uint32_t >( ti );

				if ( src < joints.size( ) && src < weights.size( ) )
				{
					for ( int k = 0; k < 4; ++k )
					{
						vertex.joints[ k ] = joints[ src ][ k ];
						vertex.weights[ k ] = weights[ src ][ k ];
					}
				}

				flat_indices.push_back( static_cast< std::uint32_t >( vertices.size( ) ) );
				vertices.push_back( vertex );
			}
		}

		if ( vertices.empty( ) || flat_indices.empty( ) )
		{
			return false;
		}

		D3D11_BUFFER_DESC vb_desc{};
		vb_desc.ByteWidth = static_cast<UINT>( vertices.size( ) * sizeof( mesh_gpu_vertex ) );
		vb_desc.Usage = D3D11_USAGE_DEFAULT;
		vb_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

		D3D11_SUBRESOURCE_DATA vb_data{};
		vb_data.pSysMem = vertices.data( );

		if ( FAILED( device->CreateBuffer( &vb_desc, &vb_data, &out.vertex_buffer ) ) )
		{
			return false;
		}

		D3D11_BUFFER_DESC ib_desc{};
		ib_desc.ByteWidth = static_cast<UINT>( flat_indices.size( ) * sizeof( std::uint32_t ) );
		ib_desc.Usage = D3D11_USAGE_DEFAULT;
		ib_desc.BindFlags = D3D11_BIND_INDEX_BUFFER;

		D3D11_SUBRESOURCE_DATA ib_data{};
		ib_data.pSysMem = flat_indices.data( );

		if ( FAILED( device->CreateBuffer( &ib_desc, &ib_data, &out.index_buffer ) ) )
		{
			out.vertex_buffer.Reset( );
			return false;
		}

		out.vertex_count = static_cast< std::uint32_t >( vertices.size( ) );
		out.index_count = static_cast< std::uint32_t >( flat_indices.size( ) );
		out.joint_count = static_cast< std::uint32_t >( std::min( joint_game_bones.size( ), static_cast< std::size_t >( k_max_shader_joints ) ) );
		out.segment_count = 0;
		for ( const auto seg_id : vertex_segment_ids )
		{
			out.segment_count = std::max( out.segment_count, seg_id + 1 );
		}

		out.joint_game_bones = joint_game_bones;
		if ( out.joint_game_bones.size( ) > k_max_shader_joints )
		{
			out.joint_game_bones.resize( k_max_shader_joints );
		}

		return true;
	}

	void mesh_gpu_renderer::begin_frame( )
	{
		this->m_queue.clear( );
	}

	void mesh_gpu_renderer::queue_draw(
		const mesh_gpu_asset& mesh,
		const std::vector<math::matrix3x4>& palette,
		std::span<const std::uint8_t> segment_visible,
		std::span<const std::uint8_t> triangle_visible,
		const settings::chams::visibility_type visibility,
		const zdraw::rgba& vis_color,
		const zdraw::rgba& occ_color,
		const bool global_visible,
		const float sort_depth )
	{
		if ( !this->m_ready || !mesh.vertex_buffer || !mesh.index_buffer || palette.empty( ) )
		{
			return;
		}

		queued_draw draw{};
		draw.mesh = &mesh;
		draw.palette = palette;
		draw.visibility = visibility;
		draw.segment_visible_count = static_cast< std::uint32_t >( std::min( segment_visible.size( ), k_mesh_gpu_max_segments ) );
		for ( std::size_t i = 0; i < draw.segment_visible_count; ++i )
		{
			draw.segment_visible[ i ] = segment_visible[ i ];
		}

		draw.triangle_visible.assign( triangle_visible.begin( ), triangle_visible.end( ) );
		draw.vis_color = vis_color;
		draw.occ_color = occ_color;
		draw.global_visible = global_visible;
		draw.sort_depth = sort_depth;
		this->m_queue.push_back( std::move( draw ) );
	}

	void mesh_gpu_renderer::save_state( )
	{
		if ( this->m_state_saved )
		{
			return;
		}

		this->m_context->VSGetShader( &this->m_saved_vs, nullptr, nullptr );
		this->m_context->PSGetShader( &this->m_saved_ps, nullptr, nullptr );
		this->m_context->IAGetInputLayout( &this->m_saved_layout );
		this->m_context->VSGetConstantBuffers( 0, 4, this->m_saved_vs_cb[ 0 ].GetAddressOf( ) );
		this->m_context->PSGetConstantBuffers( 0, 4, this->m_saved_ps_cb[ 0 ].GetAddressOf( ) );
		this->m_context->VSGetShaderResources( 0, 1, this->m_saved_bones_srv.GetAddressOf( ) );
		this->m_context->PSGetShaderResources( 1, 1, this->m_saved_triangle_vis_srv.GetAddressOf( ) );
		this->m_context->RSGetState( &this->m_saved_raster );
		this->m_context->OMGetBlendState( &this->m_saved_blend, this->m_saved_blend_factor, &this->m_saved_blend_mask );
		this->m_context->OMGetDepthStencilState( &this->m_saved_depth, &this->m_saved_stencil_ref );

		ID3D11Buffer* vb{};
		this->m_context->IAGetVertexBuffers( 0, 1, &vb, &this->m_saved_vb_stride, &this->m_saved_vb_offset );
		this->m_saved_vb = vb;
		if ( vb )
		{
			vb->Release( );
		}

		this->m_context->IAGetIndexBuffer( &this->m_saved_ib, &this->m_saved_ib_format, &this->m_saved_ib_offset );
		this->m_context->IAGetPrimitiveTopology( &this->m_saved_topology );

		this->m_state_saved = true;
	}

	void mesh_gpu_renderer::restore_state( )
	{
		if ( !this->m_state_saved )
		{
			return;
		}

		this->m_context->VSSetShader( this->m_saved_vs.Get( ), nullptr, 0 );
		this->m_context->PSSetShader( this->m_saved_ps.Get( ), nullptr, 0 );
		this->m_context->IASetInputLayout( this->m_saved_layout.Get( ) );
		this->m_context->VSSetConstantBuffers( 0, 4, this->m_saved_vs_cb[ 0 ].GetAddressOf( ) );
		this->m_context->PSSetConstantBuffers( 0, 4, this->m_saved_ps_cb[ 0 ].GetAddressOf( ) );
		if ( this->m_saved_bones_srv )
		{
			this->m_context->VSSetShaderResources( 0, 1, this->m_saved_bones_srv.GetAddressOf( ) );
		}

		if ( this->m_saved_triangle_vis_srv )
		{
			this->m_context->PSSetShaderResources( 1, 1, this->m_saved_triangle_vis_srv.GetAddressOf( ) );
		}

		this->m_context->RSSetState( this->m_saved_raster.Get( ) );
		this->m_context->OMSetBlendState( this->m_saved_blend.Get( ), this->m_saved_blend_factor, this->m_saved_blend_mask );
		this->m_context->OMSetDepthStencilState( this->m_saved_depth.Get( ), this->m_saved_stencil_ref );

		if ( this->m_saved_vb )
		{
			this->m_context->IASetVertexBuffers( 0, 1, this->m_saved_vb.GetAddressOf( ), &this->m_saved_vb_stride, &this->m_saved_vb_offset );
		}

		if ( this->m_saved_ib )
		{
			this->m_context->IASetIndexBuffer( this->m_saved_ib.Get( ), this->m_saved_ib_format, this->m_saved_ib_offset );
		}

		this->m_context->IASetPrimitiveTopology( this->m_saved_topology );

		this->m_saved_vs.Reset( );
		this->m_saved_ps.Reset( );
		this->m_saved_layout.Reset( );
		for ( auto& cb : this->m_saved_vs_cb )
		{
			cb.Reset( );
		}

		for ( auto& cb : this->m_saved_ps_cb )
		{
			cb.Reset( );
		}

		this->m_saved_raster.Reset( );
		this->m_saved_blend.Reset( );
		this->m_saved_depth.Reset( );
		this->m_saved_vb.Reset( );
		this->m_saved_ib.Reset( );
		this->m_saved_bones_srv.Reset( );
		this->m_saved_triangle_vis_srv.Reset( );

		this->m_state_saved = false;
	}

	void mesh_gpu_renderer::draw_instance( const queued_draw& draw, const math::matrix4x4& view_proj )
	{
		const auto& mesh = *draw.mesh;

		const std::uint32_t vis_mode = 0u;

		frame_cb_data frame{};
		std::memcpy( frame.view_proj, view_proj.mat, sizeof( frame.view_proj ) );
		frame.vis_color[ 0 ] = draw.vis_color.r / 255.0f;
		frame.vis_color[ 1 ] = draw.vis_color.g / 255.0f;
		frame.vis_color[ 2 ] = draw.vis_color.b / 255.0f;
		frame.vis_color[ 3 ] = draw.vis_color.a / 255.0f;
		frame.occ_color[ 0 ] = draw.occ_color.r / 255.0f;
		frame.occ_color[ 1 ] = draw.occ_color.g / 255.0f;
		frame.occ_color[ 2 ] = draw.occ_color.b / 255.0f;
		frame.occ_color[ 3 ] = draw.occ_color.a / 255.0f;
		frame.vis_mode = vis_mode;
		frame.global_vis = draw.global_visible ? 1u : 0u;
		frame.wireframe = draw.wireframe ? 1u : 0u;
		frame.wireframe_density = std::clamp( draw.wireframe_density, 0.0f, 1.0f );

		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if ( SUCCEEDED( this->m_context->Map( this->m_frame_cb.Get( ), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped ) ) )
			{
				std::memcpy( mapped.pData, &frame, sizeof( frame ) );
				this->m_context->Unmap( this->m_frame_cb.Get( ), 0 );
			}
		}

		const auto palette_count = std::min( draw.palette.size( ), static_cast< std::size_t >( k_max_shader_joints ) );
		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if ( SUCCEEDED( this->m_context->Map( this->m_bones_cb.Get( ), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped ) ) )
			{
				auto* dst = static_cast< float4x4* >( mapped.pData );
				for ( std::size_t ji = 0; ji < palette_count; ++ji )
				{
					dst[ ji ] = matrix3x4_to_hls( draw.palette[ ji ] );
				}

				this->m_context->Unmap( this->m_bones_cb.Get( ), 0 );
			}
		}

		segment_vis_cb_data seg_vis{};
		for ( std::size_t si = 0; si < k_mesh_gpu_max_segments; ++si )
		{
			seg_vis.segment_vis[ si ] = si < draw.segment_visible_count && draw.segment_visible[ si ] ? 1.0f : 0.0f;
		}

		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if ( SUCCEEDED( this->m_context->Map( this->m_segment_vis_cb.Get( ), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped ) ) )
			{
				std::memcpy( mapped.pData, &seg_vis, sizeof( seg_vis ) );
				this->m_context->Unmap( this->m_segment_vis_cb.Get( ), 0 );
			}
		}

		const auto tri_count = std::min( draw.triangle_visible.size( ), static_cast< std::size_t >( k_mesh_gpu_max_triangles ) );
		const auto upload_bytes = vis_mode == 2u && tri_count > 0
			? tri_count * sizeof( float )
			: 0u;

		if ( upload_bytes > 0 )
		{
			for ( std::size_t ti = 0; ti < tri_count; ++ti )
			{
				this->m_triangle_vis_upload[ ti ] = draw.triangle_visible[ ti ] ? 1.0f : 0.0f;
			}
		}

		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if ( SUCCEEDED( this->m_context->Map( this->m_triangle_vis_cb.Get( ), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped ) ) )
			{
				if ( upload_bytes > 0 )
				{
					std::memcpy( mapped.pData, this->m_triangle_vis_upload.data( ), upload_bytes );
				}

				this->m_context->Unmap( this->m_triangle_vis_cb.Get( ), 0 );
			}
		}

		ID3D11Buffer* vs_cbs[ ] = { this->m_frame_cb.Get( ), this->m_segment_vis_cb.Get( ) };
		this->m_context->VSSetConstantBuffers( 0, 2, vs_cbs );
		this->m_context->PSSetConstantBuffers( 0, 2, vs_cbs );
		this->m_context->VSSetShaderResources( 0, 1, this->m_bones_srv.GetAddressOf( ) );
		this->m_context->PSSetShaderResources( 1, 1, this->m_triangle_vis_srv.GetAddressOf( ) );

		const UINT stride = sizeof( mesh_gpu_vertex );
		UINT offset = 0;
		this->m_context->IASetVertexBuffers( 0, 1, mesh.vertex_buffer.GetAddressOf( ), &stride, &offset );
		this->m_context->IASetIndexBuffer( mesh.index_buffer.Get( ), DXGI_FORMAT_R32_UINT, 0 );
		this->m_context->IASetPrimitiveTopology( D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST );

		this->m_context->DrawIndexed( mesh.index_count, 0, 0 );
	}

	void mesh_gpu_renderer::bind_pipeline( )
	{
		this->m_context->IASetInputLayout( this->m_layout.Get( ) );
		this->m_context->VSSetShader( this->m_vs.Get( ), nullptr, 0 );
		this->m_context->PSSetShader( this->m_ps.Get( ), nullptr, 0 );
		this->m_context->RSSetState( this->m_raster.Get( ) );

		const float blend_factor[ 4 ]{ 0.0f, 0.0f, 0.0f, 0.0f };
		this->m_context->OMSetBlendState( this->m_blend.Get( ), blend_factor, 0xFFFFFFFFu );
		this->m_context->OMSetDepthStencilState( this->m_depth_off.Get( ), 0 );
	}

	void mesh_gpu_renderer::begin_pass( )
	{
		if ( !this->m_ready || this->m_pass_active )
		{
			return;
		}

		this->save_state( );
		this->bind_pipeline( );
		this->m_pass_active = true;
	}

	void mesh_gpu_renderer::end_pass( )
	{
		if ( !this->m_pass_active )
		{
			return;
		}

		this->restore_state( );
		this->m_pass_active = false;
	}

	void mesh_gpu_renderer::draw_immediate(
		const mesh_gpu_asset& mesh,
		const std::vector<math::matrix3x4>& palette,
		std::span<const std::uint8_t> segment_visible,
		std::span<const std::uint8_t> triangle_visible,
		const settings::chams::visibility_type visibility,
		const zdraw::rgba& vis_color,
		const zdraw::rgba& occ_color,
		const bool global_visible,
		const math::matrix4x4& view_proj,
		const bool wireframe,
		const float wireframe_density )
	{
		if ( !this->m_ready || !mesh.vertex_buffer || palette.empty( ) )
		{
			return;
		}

		if ( !this->m_pass_active )
		{
			this->begin_pass( );
		}

		if ( wireframe && this->m_raster_wireframe )
		{
			this->m_context->RSSetState( this->m_raster_wireframe.Get( ) );
		}
		else
		{
			this->m_context->RSSetState( this->m_raster.Get( ) );
		}

		queued_draw draw{};
		draw.mesh = &mesh;
		draw.palette = palette;
		draw.visibility = visibility;
		draw.vis_color = vis_color;
		draw.occ_color = occ_color;
		draw.global_visible = global_visible;
		draw.wireframe = wireframe;
		draw.wireframe_density = wireframe_density;
		draw.segment_visible_count = static_cast< std::uint32_t >( std::min( segment_visible.size( ), k_mesh_gpu_max_segments ) );
		for ( std::size_t i = 0; i < draw.segment_visible_count; ++i )
		{
			draw.segment_visible[ i ] = segment_visible[ i ];
		}

		draw.triangle_visible.assign( triangle_visible.begin( ), triangle_visible.end( ) );

		this->draw_instance( draw, view_proj );

		if ( this->m_raster )
		{
			this->m_context->RSSetState( this->m_raster.Get( ) );
		}
	}

	void mesh_gpu_renderer::flush( const math::matrix4x4& view_proj )
	{
		if ( !this->m_ready || this->m_queue.empty( ) )
		{
			return;
		}

		std::ranges::sort( this->m_queue, [ ]( const queued_draw& a, const queued_draw& b )
		{
			return a.sort_depth > b.sort_depth;
		} );

		this->begin_pass( );

		for ( const auto& draw : this->m_queue )
		{
			this->draw_instance( draw, view_proj );
		}

		this->end_pass( );
		this->m_queue.clear( );
	}

} // namespace systems

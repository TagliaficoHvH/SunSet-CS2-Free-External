#include <stdafx.hpp>

namespace systems {

	hitboxes::set hitboxes::query( std::uintptr_t game_scene_node ) const
	{
		set result{};

		const auto model_handle = g::memory.read<std::uintptr_t>( game_scene_node + 0x210 );
		if ( !model_handle )
		{
			return result;
		}

		const auto cmodel = g::memory.read<std::uintptr_t>( model_handle );
		if ( !cmodel )
		{
			return result;
		}

		const auto render_meshes = g::memory.read<std::uintptr_t>( g::memory.read<std::uintptr_t>( cmodel + 0x78 ) );
		if ( !render_meshes )
		{
			return result;
		}

		const auto hitbox_data = g::memory.read<std::uintptr_t>( render_meshes + 0x150 );
		if ( !hitbox_data )
		{
			return result;
		}

		const auto count = g::memory.read<int>( hitbox_data + 0x28 );
		if ( count <= 0 || count > 20 )
		{
			return result;
		}

		const auto array_ptr = g::memory.read<std::uintptr_t>( hitbox_data + 0x30 );
		if ( !array_ptr )
		{
			return result;
		}

		const auto remap_count = g::memory.read<int>( cmodel + 0x220 );
		const auto remap_table = g::memory.read<std::uintptr_t>( cmodel + 0x228 );
		const auto mesh_a = g::memory.read<std::uintptr_t>( cmodel + 0x240 );
		const auto mesh_b = g::memory.read<std::uintptr_t>( cmodel + 0x2F0 );
		const auto has_remap = remap_table && mesh_a && mesh_b && remap_count > 0;

		std::array<std::int16_t, 512> remap_buf{};
		const auto remap_to_read = has_remap ? std::min( remap_count, static_cast< int >( remap_buf.size( ) ) ) : 0;

		if ( remap_to_read > 0 )
		{
			g::memory.read( remap_table, remap_buf.data( ), static_cast< std::size_t >( remap_to_read ) * sizeof( std::int16_t ) );
		}

		std::uint16_t ofs_a{};
		std::uint16_t ofs_b{};

		if ( has_remap )
		{
			ofs_a = g::memory.read<std::uint16_t>( mesh_a );
			ofs_b = g::memory.read<std::uint16_t>( mesh_b );
		}

		constexpr auto k_hitbox_stride{ 0x70 };

		std::array<std::byte, 20 * k_hitbox_stride> buffer{};
		if ( !g::memory.read( array_ptr, buffer.data( ), static_cast< std::size_t >( count ) * k_hitbox_stride ) )
		{
			return result;
		}

		for ( int i = 0; i < count; ++i )
		{
			const auto offset = i * k_hitbox_stride;
			auto bone{ -1 };

			if ( has_remap )
			{
				const auto hb_idx = *reinterpret_cast< const std::uint16_t* >( buffer.data( ) + offset + 0x48 );
				const auto slot = static_cast< std::size_t >( hb_idx + ofs_a + ofs_b );

				if ( slot < static_cast< std::size_t >( remap_to_read ) )
				{
					bone = remap_buf[ slot ];
				}
			}

			if ( bone < 0 )
			{
				continue;
			}

			const auto radius = *reinterpret_cast< const float* >( buffer.data( ) + offset + 0x30 );
			if ( radius < 0.0f || radius > 100.0f )
			{
				continue;
			}

			auto& hb = result.entries[ result.count++ ];
			hb.index = i;
			hb.bone = bone;
			hb.mins = *reinterpret_cast< const math::vector3* >( buffer.data( ) + offset + 0x18 );
			hb.maxs = *reinterpret_cast< const math::vector3* >( buffer.data( ) + offset + 0x24 );
			hb.radius = radius;
		}

		return result;
	}

	std::optional<hitboxes::world_capsule> hitboxes::to_world_capsule( const bones::data& bones, const entry& hb, const float radius_scale ) noexcept
	{
		if ( hb.bone < 0 || hb.bone >= static_cast< int >( bones.bones.size( ) ) )
		{
			return std::nullopt;
		}

		const auto bone_matrix = bones.get_matrix( static_cast< std::uint32_t >( hb.bone ) );
		const auto cap_a = math::helpers::transform_point( bone_matrix, hb.mins );
		const auto cap_b = math::helpers::transform_point( bone_matrix, hb.maxs );

		const auto axis_len = ( cap_b - cap_a ).length( );
		auto world_radius = hb.radius;

		if ( world_radius <= 0.0f )
		{
			const auto half = ( hb.maxs - hb.mins ) * 0.5f;
			world_radius = std::min( { std::abs( half.x ), std::abs( half.y ), std::abs( half.z ) } );
		}

		if ( axis_len < 0.01f && world_radius <= 0.0f )
		{
			return std::nullopt;
		}

		if ( world_radius <= 0.0f )
		{
			world_radius = 3.5f;
		}

		world_capsule out{};
		out.cap_a = cap_a;
		out.cap_b = cap_b;
		out.center = ( cap_a + cap_b ) * 0.5f;
		out.radius = world_radius * radius_scale;
		return out;
	}

} // namespace systems

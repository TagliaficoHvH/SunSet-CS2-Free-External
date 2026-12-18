#include <stdafx.hpp>

namespace systems {

	void view::refresh_view_setup( )
	{
		if ( g::offsets.view_render )
		{
			const auto view_render = g::memory.read<std::uintptr_t>( g::offsets.view_render );
			if ( view_render )
			{
				const auto view_setup = view_render + 0x10;
				this->m_origin = g::memory.read<math::vector3>( view_setup + 0x0 );
				this->m_angles = g::memory.read<math::vector3>( view_setup + 0xc );
				this->m_fov = g::memory.read<float>( view_setup + 0x18 );
				return;
			}
		}

		static const auto view_render = g::memory.find_vtable_instance( g::modules.client, "CViewRender" );
		if ( !view_render )
		{
			this->m_origin = { k_invalid, k_invalid, k_invalid };
			this->m_angles = { k_invalid, k_invalid, k_invalid };
			this->m_fov = k_invalid;
			return;
		}

		const auto view_setup = view_render + 0x10;
		this->m_origin = g::memory.read<math::vector3>( view_setup + 0x0 );
		this->m_angles = g::memory.read<math::vector3>( view_setup + 0xc );
		this->m_fov = g::memory.read<float>( view_setup + 0x18 );
	}

	void view::refresh_matrix( )
	{
		( void )g::memory.read<math::matrix4x4>( g::offsets.view_matrix );
		this->m_matrix = g::memory.read<math::matrix4x4>( g::offsets.view_matrix );
	}

	void view::update( )
	{
		this->refresh_matrix( );
		this->refresh_view_setup( );

		if ( g::offsets.view_angles )
		{
			this->m_live_angles = g::memory.read<math::vector3>( g::offsets.view_angles );
		}
		else if ( const auto pawn = g_local.view_pawn( ) )
		{
			this->m_live_angles = g::memory.read<math::vector3>( pawn + SCHEMA( "C_CSPlayerPawn", "m_angEyeAngles"_hash ) );
		}
	}

	math::vector2 view::project( const math::vector3& world_pos )
	{
		const auto& m = this->m_matrix;

		if ( m[ 3 ][ 3 ] == 0.0f )
		{
			return { this->k_invalid, this->k_invalid };
		}

		const auto w = m[ 3 ][ 0 ] * world_pos.x + m[ 3 ][ 1 ] * world_pos.y + m[ 3 ][ 2 ] * world_pos.z + m[ 3 ][ 3 ];

		if ( w < 0.01f )
		{
			return { this->k_invalid, this->k_invalid };
		}

		const auto x = m[ 0 ][ 0 ] * world_pos.x + m[ 0 ][ 1 ] * world_pos.y + m[ 0 ][ 2 ] * world_pos.z + m[ 0 ][ 3 ];
		const auto y = m[ 1 ][ 0 ] * world_pos.x + m[ 1 ][ 1 ] * world_pos.y + m[ 1 ][ 2 ] * world_pos.z + m[ 1 ][ 3 ];

		const auto display = zdraw::get_display_size( );
		const auto inv_w = 1.0f / w;

		return
		{
			display.first * 0.5f * ( 1.0f + x * inv_w ),
			display.second * 0.5f * ( 1.0f - y * inv_w )
		};
	}

} // namespace systems

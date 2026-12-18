#include <stdafx.hpp>

namespace systems {

	namespace {

		// Spotted state layout; update if visibility colors break after a game patch.
		constexpr std::ptrdiff_t k_pawn_spotted_state{ 0x1C38 };
		constexpr std::ptrdiff_t k_spotted_by_mask0{ 0xC };
		constexpr std::ptrdiff_t k_spotted_by_mask1{ 0x10 };

		[[nodiscard]] bool is_spotted_by_local( const std::uintptr_t pawn, const std::uint32_t local_pawn_index )
		{
			if ( !pawn || !local_pawn_index )
			{
				return false;
			}

			const auto spotted_base = pawn + k_pawn_spotted_state;
			const auto mask0 = g::memory.read<std::uint32_t>( spotted_base + k_spotted_by_mask0 );
			const auto mask1 = g::memory.read<std::uint32_t>( spotted_base + k_spotted_by_mask1 );

			if ( local_pawn_index < 32 )
			{
				return ( mask0 & ( 1u << local_pawn_index ) ) != 0;
			}

			if ( local_pawn_index < 64 )
			{
				return ( mask1 & ( 1u << ( local_pawn_index - 32 ) ) ) != 0;
			}

			return false;
		}

		[[nodiscard]] bool is_bone_clear( const math::vector3& eye, const math::vector3& target )
		{
			const auto delta = target - eye;
			const auto dist = delta.length( );
			if ( dist < 12.0f )
			{
				return true;
			}

			const auto dir = delta / dist;
			const auto shrink = std::min( 4.0f, dist * 0.04f );
			const auto trace = systems::g_bvh.trace_ray( eye, target - dir * shrink );
			return !trace.hit || trace.fraction > 0.90f;
		}

		[[nodiscard]] bool is_bvh_visible( const bones::data& bones, const math::vector3& eye )
		{
			if ( !bones.is_valid( ) || !systems::g_bvh.valid( ) )
			{
				return false;
			}

			const auto head_clear = is_bone_clear( eye, bones.get_position( 6 ) );
			const auto chest_clear = is_bone_clear( eye, bones.get_position( 4 ) );
			const auto pelvis_clear = is_bone_clear( eye, bones.get_position( 0 ) );

			if ( head_clear )
			{
				return true;
			}

			if ( chest_clear && pelvis_clear )
			{
				return true;
			}

			const auto body = bones.get_position( 0 ) + math::vector3{ 0.0f, 0.0f, 40.0f };
			return is_bone_clear( eye, body );
		}

	} // namespace

	bool visibility_point_clear( const math::vector3& eye, const math::vector3& target )
	{
		if ( !systems::g_bvh.valid( ) )
		{
			return false;
		}

		return is_bone_clear( eye, target );
	}

	math::vector3 visibility_eye_position( )
	{
		if ( const auto pawn = systems::g_local.view_pawn( ) )
		{
			const auto scene_node = g::memory.read<std::uintptr_t>( pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) );
			if ( scene_node )
			{
				const auto origin = g::memory.read<math::vector3>( scene_node + SCHEMA( "CGameSceneNode", "m_vecAbsOrigin"_hash ) );
				const auto view_offset = g::memory.read<math::vector3>( pawn + SCHEMA( "C_BaseModelEntity", "m_vecViewOffset"_hash ) );
				return origin + view_offset;
			}
		}

		return systems::g_view.origin( );
	}

	bool visibility_check_player( const collector::player& player, const bones::data& bones )
	{
		std::uint32_t local_pawn_index{};
		if ( const auto local_controller = systems::g_local.controller( ) )
		{
			const auto local_handle = g::memory.read<std::uint32_t>( local_controller + SCHEMA( "CCSPlayerController", "m_hPlayerPawn"_hash ) );
			local_pawn_index = local_handle & 0x7FFF;
		}

		const auto eye = visibility_eye_position( );
		return is_spotted_by_local( player.pawn, local_pawn_index ) || is_bvh_visible( bones, eye );
	}

	void collector::run( )
	{
		const auto raw = systems::g_entities.all( );

		this->collect_players( raw );
	}

	std::vector<collector::player> collector::players( ) const
	{
		std::shared_lock lock( this->m_mutex );
		return this->m_players;
	}

	void collector::collect_players( const std::vector<entities::cached>& raw )
	{
		std::vector<player> fresh{};
		fresh.reserve( 64 );

		for ( const auto& entry : raw )
		{
			if ( entry.type != entities::type::player )
			{
				continue;
			}

			const auto player_pawn_handle = g::memory.read<std::uint32_t>( entry.ptr + SCHEMA( "CCSPlayerController", "m_hPlayerPawn"_hash ) );
			if ( !player_pawn_handle )
			{
				continue;
			}

			const auto player_pawn = systems::g_entities.lookup( player_pawn_handle );
			if ( !player_pawn || player_pawn == systems::g_local.view_pawn( ) )
			{
				continue;
			}

			const auto health = g::memory.read<std::int32_t>( player_pawn + SCHEMA( "C_BaseEntity", "m_iHealth"_hash ) );
			if ( health <= 0 )
			{
				continue;
			}

			player p{};
			p.pawn = player_pawn;
			p.pawn_handle = player_pawn_handle;
			p.team = g::memory.read<std::int32_t>( player_pawn + SCHEMA( "C_BaseEntity", "m_iTeamNum"_hash ) );

			const auto game_scene_node = g::memory.read<std::uintptr_t>( player_pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) );
			if ( game_scene_node )
			{
				p.game_scene_node = game_scene_node;
				auto bone_cache = g::memory.read<std::uintptr_t>( game_scene_node + SCHEMA( "CSkeletonInstance", "m_modelState"_hash ) + 0x80 );
				if ( !bone_cache )
				{
					bone_cache = g::memory.read<std::uintptr_t>( game_scene_node + 0x1E0 );
				}

				p.bone_cache = bone_cache;
				p.origin = g::memory.read<math::vector3>( game_scene_node + SCHEMA( "CGameSceneNode", "m_vecAbsOrigin"_hash ) );
				p.model_name = read_player_model_path( player_pawn );

				{
					const auto bones = systems::g_bones.get( p.bone_cache );
					p.hitboxes = systems::g_hitboxes.query( game_scene_node );
					p.is_visible = visibility_check_player( p, bones );
				}
			}

			const auto name_ptr = g::memory.read<std::uintptr_t>( entry.ptr + SCHEMA( "CCSPlayerController", "m_sSanitizedPlayerName"_hash ) );
			if ( name_ptr )
			{
				p.display_name = g::memory.read_string( name_ptr, 128 );
				std::ranges::transform( p.display_name, p.display_name.begin( ), [ ]( unsigned char c ) { return static_cast< char >( std::tolower( c ) ); } );
			}

			fresh.push_back( std::move( p ) );
		}

		{
			const auto view_origin = systems::g_view.origin( );
			std::ranges::sort( fresh, [ &view_origin ]( const player& a, const player& b ) { return view_origin.distance( a.origin ) > view_origin.distance( b.origin ); } );
		}

		std::unique_lock lock( this->m_mutex );
		this->m_players = std::move( fresh );
	}

} // namespace systems
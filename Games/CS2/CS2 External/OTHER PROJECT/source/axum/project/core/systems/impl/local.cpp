#include <stdafx.hpp>

namespace systems {

	void local::update( )
	{
		const auto local_controller = g::memory.read<std::uintptr_t>( g::offsets.local_player_controller );
		if ( !local_controller )
		{
			this->reset( );
			return;
		}

		const auto player_pawn_handle = g::memory.read<std::uint32_t>( local_controller + SCHEMA( "CCSPlayerController", "m_hPlayerPawn"_hash ) );
		if ( !player_pawn_handle )
		{
			this->reset( );
			return;
		}

		const auto player_pawn = systems::g_entities.lookup( player_pawn_handle );
		if ( !player_pawn )
		{
			this->reset( );
			return;
		}

		this->m_controller.store( local_controller );
		this->m_pawn.store( player_pawn );

		const auto team_num = g::memory.read<std::int32_t>( player_pawn + SCHEMA( "C_BaseEntity", "m_iTeamNum"_hash ) );
		this->m_team.store( team_num );

		const auto health = g::memory.read<std::int32_t>( player_pawn + SCHEMA( "C_BaseEntity", "m_iHealth"_hash ) );
		this->m_alive.store( health > 0 );

		if ( this->m_alive.load( ) )
		{
			this->m_view_team.store( team_num );
			this->m_observer_pawn.store( 0 );
		}
		else
		{
			const auto observer_pawn_handle = g::memory.read<std::uint32_t>( local_controller + SCHEMA( "CCSPlayerController", "m_hObserverPawn"_hash ) );
			if ( !observer_pawn_handle )
			{
				return;
			}

			const auto observer_pawn = systems::g_entities.lookup( observer_pawn_handle );
			if ( !observer_pawn )
			{
				return;
			}

			const auto observer_services = g::memory.read<std::uintptr_t>( observer_pawn + SCHEMA( "C_BasePlayerPawn", "m_pObserverServices"_hash ) );
			if ( !observer_services )
			{
				return;
			}

			const auto observer_target_handle = g::memory.read<std::uint32_t>( observer_services + SCHEMA( "CPlayer_ObserverServices", "m_hObserverTarget"_hash ) );
			if ( !observer_target_handle || observer_target_handle == 0xFFFFFFFF )
			{
				return;
			}

			const auto observer_target = systems::g_entities.lookup( observer_target_handle );
			if ( !observer_target )
			{
				return;
			}

			this->m_observer_pawn.store( observer_target );
			this->m_view_team.store( g::memory.read<std::int32_t>( observer_target + SCHEMA( "C_BaseEntity", "m_iTeamNum"_hash ) ) );
		}

		const auto game_type = systems::g_convars.get<std::int32_t>( CONVAR( "game_type"_hash ) );
		const auto game_mode = systems::g_convars.get<std::int32_t>( CONVAR( "game_mode"_hash ) );
		const auto is_ffa = ( game_type == 1 && game_mode == 2 ) || ( game_type == 2 && game_mode == 0 );

		this->m_team_mode.store( !is_ffa );
	}

	void local::reset( )
	{
		this->m_controller.store( 0 );
		this->m_pawn.store( 0 );
		this->m_observer_pawn.store( 0 );
		this->m_team.store( 0 );
		this->m_view_team.store( 0 );
		this->m_alive.store( false );
	}

} // namespace systems

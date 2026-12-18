#include <stdafx.hpp>

namespace features::chams {

	void renderer::on_render( zdraw::draw_list& draw_list )
	{
		if ( !settings::g_chams.enabled )
		{
			return;
		}

		if ( settings::g_app.chams_only_when_cs2_focused && !game::is_foreground( ) )
		{
			return;
		}

		systems::g_player_meshes.begin_frame( );
		systems::g_player_meshes.begin_chams_pass( );

		for ( const auto& player : systems::g_collector.players( ) )
		{
			if ( !systems::g_local.is_enemy( player.team ) )
			{
				continue;
			}

			const auto current_pawn = systems::g_entities.lookup( player.pawn_handle );
			if ( !current_pawn || current_pawn != player.pawn )
			{
				continue;
			}

			systems::g_player_meshes.draw_chams(
				draw_list,
				player,
				settings::g_chams,
				player.is_visible );
		}

		systems::g_player_meshes.draw_model_debug_overlay( draw_list, settings::g_chams );

		systems::g_player_meshes.end_chams_pass( );
	}

} // namespace features::chams

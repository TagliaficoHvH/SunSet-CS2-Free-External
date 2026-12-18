#include <stdafx.hpp>

#include <utilities/offsets/axum_offsets.hpp>

bool offsets::initialize( )
{
	if ( !g::modules.client )
	{
		return false;
	}

	const auto client = g::modules.client;

	entity_list = client + axum_offsets::dwEntityList;
	local_player_controller = client + axum_offsets::dwLocalPlayerController;
	global_vars = client + axum_offsets::dwGlobalVars;
	view_matrix = client + axum_offsets::dwViewMatrix;
	view_angles = client + axum_offsets::dwViewAngles;
	view_render = client + axum_offsets::dwViewRender;

	const auto entity_list_ptr = g::memory.read<std::uintptr_t>( entity_list );
	const auto local_controller_ptr = g::memory.read<std::uintptr_t>( local_player_controller );
	const auto global_vars_ptr = g::memory.read<std::uintptr_t>( global_vars );

	( void )entity_list_ptr;
	( void )local_controller_ptr;
	( void )global_vars_ptr;

	return entity_list && local_player_controller && global_vars && view_matrix;
}
#include <stdafx.hpp>

#include <timeapi.h>
#pragma comment( lib, "winmm.lib" )

int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
{
	timeBeginPeriod( 1 );

	::SetProcessDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );

	std::thread game_thread( threads::game );

	if ( !g::render.initialize( ) )
	{
		threads::request_shutdown( );
		game_thread.join( );
		timeEndPeriod( 1 );
		return 1;
	}

	threads::request_shutdown( );
	game_thread.join( );

	timeEndPeriod( 1 );
	return 0;
}

#include <stdafx.hpp>
#include <atomic>

namespace threads {

	namespace
	{
		std::atomic<bool> g_running{ true };
	}

	void request_shutdown( ) noexcept
	{
		g_running.store( false, std::memory_order_relaxed );
	}

	bool try_attach_cs2( )
	{
		if ( g::memory.attached( ) && g::memory.process_alive( ) )
		{
			return true;
		}

		if ( g::memory.attached( ) )
		{
			g::memory.detach( );
		}

		if ( !g::memory.initialize( L"cs2.exe" ) )
		{
			return false;
		}

		if ( !g::modules.initialize( ) || !g::offsets.initialize( ) )
		{
			g::memory.detach( );
			return false;
		}

		return true;
	}

	void game( )
	{
		std::string last_map{};

		while ( g_running.load( std::memory_order_relaxed ) )
		{
			if ( !g::memory.attached( ) || !g::memory.process_alive( ) )
			{
				if ( g::memory.attached( ) )
				{
					g::memory.detach( );
					last_map.clear( );
					systems::g_bvh.clear( );
				}

				if ( !try_attach_cs2( ) )
				{
					std::this_thread::sleep_for( std::chrono::milliseconds( 500 ) );
					continue;
				}
			}

			systems::g_local.update( );

			if ( systems::g_local.valid( ) )
			{
				systems::g_entities.refresh( );
				systems::g_collector.run( );

				const auto global_vars = g::memory.read<std::uintptr_t>( g::offsets.global_vars );
				if ( global_vars )
				{
					const auto map_ptr = g::memory.read<std::uintptr_t>( global_vars + 0x188 );
					const auto current_map = map_ptr ? g::memory.read_string( map_ptr ) : std::string{};

					if ( !current_map.empty( ) && current_map != "<empty>" && current_map != last_map )
					{
						last_map = current_map;
						systems::g_bvh.clear( );
						systems::g_bvh.parse( );
					}
				}
			}
			else if ( !last_map.empty( ) )
			{
				last_map = {};
				systems::g_bvh.clear( );
			}

			std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
		}
	}

} // namespace threads

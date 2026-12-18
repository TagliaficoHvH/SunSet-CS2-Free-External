#include <stdafx.hpp>

namespace systems {

	void entities::refresh( )
	{
		const auto entity_list = this->get_entity_list( );
		if ( !entity_list )
		{
			std::unique_lock lock( this->m_mutex );
			this->m_entities.clear( );
			return;
		}

		std::vector<cached> fresh{};
		fresh.reserve( 128 );

		for ( std::int32_t i = 0; i < 2048; ++i )
		{
			const auto entity = this->get_by_index( entity_list, i );
			if ( !entity )
			{
				continue;
			}

			const auto schema_hash = this->get_schema_hash( entity );
			if ( !schema_hash )
			{
				continue;
			}

			const auto entity_type = this->classify( schema_hash );
			if ( entity_type == type::unknown )
			{
				continue;
			}

			fresh.push_back( { .ptr = entity, .schema_hash = schema_hash, .index = static_cast< std::int16_t >( i ), .type = entity_type } );
		}

		std::unique_lock lock( this->m_mutex );
		this->m_entities = std::move( fresh );
	}

	std::uintptr_t entities::lookup( std::uint32_t handle ) const
	{
		if ( !handle || handle == 0xffffffff )
		{
			return 0;
		}

		const auto entity_list = this->get_entity_list( );
		if ( !entity_list )
		{
			return 0;
		}

		const auto list_entry = g::memory.read<std::uintptr_t>( entity_list + ( static_cast< std::uintptr_t >( ( handle & 0x7fff ) >> 9 ) * 8 ) + 0x10 );
		if ( !list_entry )
		{
			return 0;
		}

		const auto entity = g::memory.read<std::uintptr_t>( list_entry + ( static_cast< std::uintptr_t >( handle & 0x1ff ) * 112 ) );
		if ( !entity || entity < 0x10000 )
		{
			return 0;
		}

		return entity;
	}

	std::vector<entities::cached> entities::all( ) const
	{
		std::shared_lock lock( this->m_mutex );
		return this->m_entities;
	}

	std::uintptr_t entities::get_entity_list( ) const
	{
		return g::memory.read<std::uintptr_t>( g::offsets.entity_list );
	}

	std::uintptr_t entities::get_by_index( std::uintptr_t entity_list, std::int32_t index ) const
	{
		const auto chunk_index = index >> 9;
		const auto list_entry = g::memory.read<std::uintptr_t>( entity_list + ( static_cast< std::uintptr_t >( chunk_index ) * 8 ) + 0x10 );

		if ( !list_entry )
		{
			return 0;
		}

		return g::memory.read<std::uintptr_t>( list_entry + ( static_cast< std::uintptr_t >( index & 0x1ff ) * 112 ) );
	}

	std::uint32_t entities::get_schema_hash( std::uintptr_t entity ) const
	{
		const auto entity_identity = g::memory.read<std::uintptr_t>( entity + 0x10 );
		if ( !entity_identity )
		{
			return 0;
		}

		const auto class_info = g::memory.read<std::uintptr_t>( entity_identity + 0x8 );
		if ( !class_info )
		{
			return 0;
		}

		const auto name_container = g::memory.read<std::uintptr_t>( class_info + 0x8 );
		if ( !name_container )
		{
			return 0;
		}

		const auto schema_name = g::memory.read<std::uintptr_t>( name_container + 0x8 );
		if ( !schema_name )
		{
			return 0;
		}

		char class_name[ 64 ]{};
		g::memory.read( schema_name, class_name, sizeof( class_name ) );

		if ( !class_name[ 0 ] )
		{
			return 0;
		}

		return fnv1a::runtime_hash( class_name );
	}

	entities::type entities::classify( std::uint32_t schema_hash ) const
	{
		if ( schema_hash == "CCSPlayerController"_hash )
		{
			return type::player;
		}

		return type::unknown;
	}

} // namespace systems
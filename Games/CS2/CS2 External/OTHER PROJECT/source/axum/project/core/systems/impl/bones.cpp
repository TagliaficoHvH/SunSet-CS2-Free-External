#include <stdafx.hpp>

namespace systems {

	namespace
	{
		[[nodiscard]] math::matrix3x4 matrix_from_bone( const math::vector3& pos, const math::quaternion& rot ) noexcept
		{
			const auto qx = rot.x;
			const auto qy = rot.y;
			const auto qz = rot.z;
			const auto qw = rot.w;

			const auto xx = qx * qx;
			const auto yy = qy * qy;
			const auto zz = qz * qz;
			const auto xy = qx * qy;
			const auto xz = qx * qz;
			const auto yz = qy * qz;
			const auto wx = qw * qx;
			const auto wy = qw * qy;
			const auto wz = qw * qz;

			math::matrix3x4 out{};
			out.mat[ 0 ][ 0 ] = 1.0f - 2.0f * ( yy + zz );
			out.mat[ 1 ][ 0 ] = 2.0f * ( xy + wz );
			out.mat[ 2 ][ 0 ] = 2.0f * ( xz - wy );
			out.mat[ 0 ][ 1 ] = 2.0f * ( xy - wz );
			out.mat[ 1 ][ 1 ] = 1.0f - 2.0f * ( xx + zz );
			out.mat[ 2 ][ 1 ] = 2.0f * ( yz + wx );
			out.mat[ 0 ][ 2 ] = 2.0f * ( xz + wy );
			out.mat[ 1 ][ 2 ] = 2.0f * ( yz - wx );
			out.mat[ 2 ][ 2 ] = 1.0f - 2.0f * ( xx + yy );
			out.mat[ 0 ][ 3 ] = pos.x;
			out.mat[ 1 ][ 3 ] = pos.y;
			out.mat[ 2 ][ 3 ] = pos.z;
			return out;
		}
	}

	bool bones::data::is_valid( ) const
	{
		const auto& root = this->bones[ 0 ].position;
		return root.x != 0.0f || root.y != 0.0f || root.z != 0.0f;
	}

	math::vector3 bones::data::get_position( std::uint32_t id ) const
	{
		const auto index = static_cast< std::size_t >( id );
		if ( index >= this->bones.size( ) )
		{
			return {};
		}

		return this->bones[ index ].position;
	}

	math::matrix3x4 bones::data::get_matrix( const std::uint32_t id ) const
	{
		const auto index = static_cast< std::size_t >( id );
		if ( index >= this->bones.size( ) )
		{
			return {};
		}

		return matrix_from_bone( this->bones[ index ].position, this->bones[ index ].rotation );
	}

	bones::data bones::get( std::uintptr_t bone_cache ) const
	{
		struct alignas( 16 ) bone_data
		{
			math::vector3 position;
			float scale;
			math::quaternion rotation;
		};

		std::array<bone_data, bones::k_max_bones> raw{};
		if ( !g::memory.read( bone_cache, raw.data( ), sizeof( bone_data ) * bones::k_max_bones ) )
		{
			return {};
		}

		data result{};
		for ( std::size_t i = 0; i < result.bones.size( ); ++i )
		{
			result.bones[ i ].position = raw[ i ].position;
			result.bones[ i ].rotation = raw[ i ].rotation;
		}

		return result;
	}

} // namespace systems
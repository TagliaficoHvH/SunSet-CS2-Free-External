#include <stdafx.hpp>

namespace systems {

	namespace detail {

		[[nodiscard]] bool bone_position_sane( const math::vector3& pos, const math::vector3& root ) noexcept
		{
			if ( !std::isfinite( pos.x ) || !std::isfinite( pos.y ) || !std::isfinite( pos.z ) )
			{
				return false;
			}

			if ( pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f )
			{
				return false;
			}

			return ( pos - root ).length( ) < 128.0f;
		}

		[[nodiscard]] constexpr std::array<std::uint32_t, 22> chams_bounds_bone_indices( ) noexcept
		{
			return { 0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 20, 21, 22, 5 };
		}

	} // namespace detail

	bool bounds::data::is_valid( ) const
	{
		return this->min.x != 0xdead;
	}

	bounds::data bounds::get( const bones::data& bone_data ) const
	{
		auto screen_min = math::vector2{ std::numeric_limits<float>::max( ), std::numeric_limits<float>::max( ) };
		auto screen_max = math::vector2{ std::numeric_limits<float>::lowest( ), std::numeric_limits<float>::lowest( ) };
		auto one_point_is_valid{ false };

		const auto& root = bone_data.bones[ 0 ].position;
		if ( root.x == 0.0f && root.y == 0.0f && root.z == 0.0f )
		{
			return { { 0xdead, 0xdead }, { } };
		}

		constexpr auto width_offset{ 7.5f };
		constexpr auto height_offset{ 9.0f };

		for ( const auto bone_index : detail::chams_bounds_bone_indices( ) )
		{
			if ( bone_index >= bone_data.bones.size( ) )
			{
				continue;
			}

			const auto& bone_pos = bone_data.bones[ bone_index ].position;
			if ( !detail::bone_position_sane( bone_pos, root ) )
			{
				continue;
			}

			const std::array<math::vector3, 9> expanded_points
			{
				bone_pos,
				bone_pos + math::vector3{ width_offset, 0.0f, 0.0f },
				bone_pos + math::vector3{ -width_offset, 0.0f, 0.0f },
				bone_pos + math::vector3{ 0.0f, width_offset, 0.0f },
				bone_pos + math::vector3{ 0.0f, -width_offset, 0.0f },
				bone_pos + math::vector3{ 0.0f, 0.0f, height_offset },
				bone_pos + math::vector3{ 0.0f, 0.0f, -height_offset },
				bone_pos + math::vector3{ width_offset, width_offset, 0.0f },
				bone_pos + math::vector3{ -width_offset, -width_offset, 0.0f }
			};

			for ( const auto& expanded_pos : expanded_points )
			{
				const auto position_projected = g_view.project( expanded_pos );
				if ( !g_view.projection_valid( position_projected ) )
				{
					continue;
				}

				one_point_is_valid = true;
				screen_min.x = std::min( screen_min.x, position_projected.x );
				screen_min.y = std::min( screen_min.y, position_projected.y );
				screen_max.x = std::max( screen_max.x, position_projected.x );
				screen_max.y = std::max( screen_max.y, position_projected.y );
			}
		}

		if ( !one_point_is_valid )
		{
			static constexpr std::array<std::uint32_t, 5> k_fallback_bones{ 0, 6, 4, 5, 7 };
			for ( const auto bone_index : k_fallback_bones )
			{
				if ( bone_index >= bone_data.bones.size( ) )
				{
					continue;
				}

				const auto& bone_pos = bone_data.bones[ bone_index ].position;
				if ( !detail::bone_position_sane( bone_pos, root ) )
				{
					continue;
				}

				const auto position_projected = g_view.project( bone_pos );
				if ( !g_view.projection_valid( position_projected ) )
				{
					continue;
				}

				one_point_is_valid = true;
				screen_min.x = std::min( screen_min.x, position_projected.x );
				screen_min.y = std::min( screen_min.y, position_projected.y );
				screen_max.x = std::max( screen_max.x, position_projected.x );
				screen_max.y = std::max( screen_max.y, position_projected.y );
			}
		}

		if ( !one_point_is_valid )
		{
			return { { 0xdead, 0xdead }, { } };
		}

		const auto [ display_w_raw, display_h_raw ] = zdraw::get_display_size( );
		const auto display_w = static_cast< float >( display_w_raw );
		const auto display_h = static_cast< float >( display_h_raw );
		auto box_w = screen_max.x - screen_min.x;
		auto box_h = screen_max.y - screen_min.y;

		// ADS / very close: projected bones collapse to a tiny box — expand instead of dropping chams.
		if ( box_w < 8.0f || box_h < 16.0f )
		{
			const auto cx = ( screen_min.x + screen_max.x ) * 0.5f;
			const auto cy = ( screen_min.y + screen_max.y ) * 0.5f;
			constexpr auto min_w = 8.0f;
			constexpr auto min_h = 16.0f;
			screen_min.x = cx - min_w * 0.5f;
			screen_max.x = cx + min_w * 0.5f;
			screen_min.y = cy - min_h * 0.5f;
			screen_max.y = cy + min_h * 0.5f;
			box_w = min_w;
			box_h = min_h;
		}

		// Close-range players project larger than the screen; clamp instead of dropping chams.
		const auto max_w = display_w * 0.95f;
		const auto max_h = display_h * 0.95f;
		if ( box_w > max_w || box_h > max_h )
		{
			const auto cx = ( screen_min.x + screen_max.x ) * 0.5f;
			const auto cy = ( screen_min.y + screen_max.y ) * 0.5f;
			screen_min.x = cx - max_w * 0.5f;
			screen_max.x = cx + max_w * 0.5f;
			screen_min.y = cy - max_h * 0.5f;
			screen_max.y = cy + max_h * 0.5f;
		}

		screen_min.x = std::clamp( screen_min.x, 0.0f, display_w );
		screen_max.x = std::clamp( screen_max.x, 0.0f, display_w );
		screen_min.y = std::clamp( screen_min.y, 0.0f, display_h );
		screen_max.y = std::clamp( screen_max.y, 0.0f, display_h );

		return { screen_min, screen_max };
	}

} // namespace systems

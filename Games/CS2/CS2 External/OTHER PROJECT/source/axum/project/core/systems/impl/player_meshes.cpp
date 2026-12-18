#include <stdafx.hpp>

#include <d3dcompiler.h>

#define CGLTF_IMPLEMENTATION
#include <external/cgltf/cgltf.h>

#include <core/systems/player_meshes.hpp>

namespace systems {

	namespace
	{
		constexpr float k_chams_draw_distance = 2500.0f;
		constexpr float k_max_skinned_dist = 2048.0f;
		constexpr float k_max_skinned_dist_sq = k_max_skinned_dist * k_max_skinned_dist;
		constexpr float k_min_weight = 1e-6f;

		[[nodiscard]] bool asset_key_is_boundary_aligned(
			const std::string_view path,
			const std::string_view key,
			const std::size_t pos ) noexcept
		{
			if ( key.empty( ) || pos > path.size( ) || path.size( ) - pos < key.size( ) )
			{
				return false;
			}

			if ( path.compare( pos, key.size( ), key ) != 0 )
			{
				return false;
			}

			if ( pos > 0 )
			{
				const auto prev_ch = path[ pos - 1 ];
				if ( std::isalnum( static_cast< unsigned char >( prev_ch ) ) )
				{
					return false;
				}

				if ( prev_ch == '_' && pos >= 2 && std::isalnum( static_cast< unsigned char >( path[ pos - 2 ] ) ) )
				{
					return false;
				}
			}

			const auto after = pos + key.size( );
			if ( after < path.size( ) )
			{
				const auto next_ch = static_cast< unsigned char >( path[ after ] );
				if ( std::isalnum( next_ch ) )
				{
					return false;
				}

				if ( path[ after ] == '_' && after + 1 < path.size( )
					&& std::isalpha( static_cast< unsigned char >( path[ after + 1 ] ) ) )
				{
					return false;
				}
			}

			return true;
		}

		[[nodiscard]] bool path_contains_asset_key_aligned(
			const std::string_view path,
			const std::string_view asset_key ) noexcept
		{
			for ( std::size_t pos = 0; pos <= path.size( ); )
			{
				const auto hit = path.find( asset_key, pos );
				if ( hit == std::string_view::npos )
				{
					return false;
				}

				if ( asset_key_is_boundary_aligned( path, asset_key, hit ) )
				{
					return true;
				}

				pos = hit + 1;
			}

			return false;
		}

		[[nodiscard]] const player_meshes::asset* match_asset_key_in_path(
			const std::unordered_map<std::string, player_meshes::asset>& assets,
			const std::string_view path_lower,
			const std::int32_t team )
		{
			const player_meshes::asset* best{};
			std::size_t best_len{};
			std::string best_tie_key;

			for ( const auto& [ asset_key, asset ] : assets )
			{
				if ( asset_key.size( ) < 5u )
				{
					continue;
				}

				if ( !path_contains_asset_key_aligned( path_lower, asset_key ) )
				{
					continue;
				}

				const auto key_tm = asset_key.starts_with( "tm_" );
				const auto key_ctm = asset_key.starts_with( "ctm_" );

				if ( team == 2 && key_ctm )
				{
					continue;
				}

				if ( team == 3 && key_tm )
				{
					continue;
				}

				const auto better_len = asset_key.size( ) > best_len;
				const auto tie_break = asset_key.size( ) == best_len && best && asset_key < best_tie_key;
				if ( better_len || tie_break )
				{
					best_len = asset_key.size( );
					best_tie_key = asset_key;
					best = &asset;
				}
			}

			const auto canonical = player_meshes::model_key_from_path( path_lower );
			if ( !canonical.empty( ) && path_contains_asset_key_aligned( path_lower, canonical ) )
			{
				if ( const auto it = assets.find( canonical ); it != assets.end( ) )
				{
					return &it->second;
				}
			}

			return best;
		}

		[[nodiscard]] std::string to_lower_copy( const std::string_view in )
		{
			std::string out( in );
			std::ranges::transform( out, out.begin( ), [ ]( const unsigned char c )
			{
				return static_cast< char >( std::tolower( c ) );
			} );
			return out;
		}

		[[nodiscard]] bool looks_like_model_path_string( const std::string_view s ) noexcept
		{
			if ( s.size( ) < 16u || s.size( ) > 520u )
			{
				return false;
			}

			if ( s.find( '/' ) == std::string_view::npos && s.find( '\\' ) == std::string_view::npos )
			{
				return false;
			}

			return s.find( "vmdl" ) != std::string_view::npos
				|| s.find( "models" ) != std::string_view::npos
				|| s.find( "characters" ) != std::string_view::npos
				|| s.find( "agents" ) != std::string_view::npos
				|| s.find( "econ" ) != std::string_view::npos;
		}

		[[nodiscard]] bool path_is_plausible_agent_model( const std::string_view s ) noexcept
		{
			if ( s.find( "/weapons/" ) != std::string_view::npos || s.find( "\\weapons\\" ) != std::string_view::npos )
			{
				return false;
			}

			if ( s.find( "weapon_" ) != std::string_view::npos || s.find( "/w_" ) != std::string_view::npos )
			{
				return false;
			}

			if ( s.find( "glove" ) != std::string_view::npos || s.find( "sticker" ) != std::string_view::npos )
			{
				return false;
			}

			if ( s.find( "ctm_" ) != std::string_view::npos || s.find( "tm_" ) != std::string_view::npos )
			{
				return true;
			}

			if ( s.find( "agents/models/" ) != std::string_view::npos || s.find( "agents\\models\\" ) != std::string_view::npos )
			{
				return true;
			}

			if ( s.find( "characters/models/" ) != std::string_view::npos || s.find( "characters\\models\\" ) != std::string_view::npos )
			{
				return true;
			}

			return false;
		}

		[[nodiscard]] std::size_t score_model_path_hint( const std::string_view s ) noexcept
		{
			if ( !path_is_plausible_agent_model( s ) )
			{
				return 0;
			}

			std::size_t sc = 0;

			if ( s.find( "agents/models/" ) != std::string_view::npos || s.find( "agents\\models\\" ) != std::string_view::npos )
			{
				sc += 900u;
			}
			else if ( s.find( "/agents/" ) != std::string_view::npos || s.find( "\\agents\\" ) != std::string_view::npos )
			{
				sc += 650u;
			}

			if ( s.find( "characters/models/" ) != std::string_view::npos || s.find( "characters\\models\\" ) != std::string_view::npos )
			{
				sc += 500u;
			}

			if ( s.find( "ctm_" ) != std::string_view::npos || s.find( "tm_" ) != std::string_view::npos )
			{
				sc += 250u;
			}

			if ( s.find( ".vmdl" ) != std::string_view::npos )
			{
				sc += 80u;
			}

			sc += std::min( s.size( ), std::size_t{ 200 } );
			return sc;
		}

		[[nodiscard]] bool token_looks_like_agent_key( const std::string_view tok ) noexcept
		{
			return tok.starts_with( "ctm_" ) || tok.starts_with( "tm_" ) || tok.starts_with( "ct_" );
		}

		[[nodiscard]] bool token_is_noise( const std::string_view t ) noexcept
		{
			return t == "custom" || t == "player" || t == "models" || t == "characters" || t == "variant"
				|| t == "agent" || t == "default" || t == "template" || t == "game" || t == "csgo";
		}

		[[nodiscard]] const player_meshes::asset* try_find_asset_by_path_tokens(
			const player_meshes& pm,
			const std::string_view path_lower )
		{
			const auto try_key = [ &pm ] ( std::string_view tok ) -> const player_meshes::asset*
			{
				while ( !tok.empty( ) && ( tok.front( ) == '_' || tok.front( ) == '.' || tok.front( ) == '-' ) )
				{
					tok.remove_prefix( 1 );
				}

				while ( !tok.empty( ) && ( tok.back( ) == '_' || tok.back( ) == '.' || tok.back( ) == '-' ) )
				{
					tok.remove_suffix( 1 );
				}

				if ( tok.size( ) < 5u || token_is_noise( tok ) || !token_looks_like_agent_key( tok ) )
				{
					return nullptr;
				}

				if ( tok.find( "vmdl" ) != std::string_view::npos )
				{
					return nullptr;
				}

				return pm.find_asset( tok );
			};

			const auto scan_segment = [ &try_key ] ( std::string_view seg ) -> const player_meshes::asset*
			{
				if ( const auto dot = seg.find( ".vmdl" ); dot != std::string_view::npos )
				{
					seg = seg.substr( 0, dot );
				}

				if ( const auto* a = try_key( seg ) )
				{
					return a;
				}

				std::size_t start = 0;
				for ( std::size_t i = 0; i <= seg.size( ); ++i )
				{
					const auto at_end = ( i == seg.size( ) );
					const auto c = at_end ? '_' : seg[ i ];
					if ( c != '_' )
					{
						continue;
					}

					const auto piece = seg.substr( start, i - start );
					start = i + 1;
					if ( piece.size( ) < 5u )
					{
						continue;
					}

					if ( const auto* a = try_key( piece ) )
					{
						return a;
					}
				}

				return nullptr;
			};

			std::size_t seg_start = 0;
			for ( std::size_t i = 0; i <= path_lower.size( ); ++i )
			{
				const auto at_end = ( i == path_lower.size( ) );
				const auto c = at_end ? '/' : path_lower[ i ];
				if ( c != '/' && c != '\\' && c != ':' )
				{
					continue;
				}

				const auto seg = path_lower.substr( seg_start, i - seg_start );
				seg_start = i + 1;
				if ( seg.size( ) < 4u )
				{
					continue;
				}

				if ( const auto* a = scan_segment( seg ) )
				{
					return a;
				}
			}

			return nullptr;
		}

		[[nodiscard]] bool is_candidate_model_path_string( const std::string_view s ) noexcept
		{
			if ( s.size( ) < 12u || s.size( ) > 520u )
			{
				return false;
			}

			if ( s.find( '/' ) == std::string_view::npos && s.find( '\\' ) == std::string_view::npos )
			{
				return false;
			}

			if ( looks_like_model_path_string( s ) )
			{
				return true;
			}

			return s.find( "ctm_" ) != std::string_view::npos
				|| s.find( "tm_" ) != std::string_view::npos
				|| s.find( "/econ/" ) != std::string_view::npos
				|| s.find( "\\econ\\" ) != std::string_view::npos;
		}

		[[nodiscard]] bool try_read_cmodel_display_path( const std::uintptr_t game_scene_node, std::string& out )
		{
			const auto model_handle = g::memory.read<std::uintptr_t>( game_scene_node + 0x210 );
			if ( !model_handle )
			{
				return false;
			}

			const auto cmodel = g::memory.read<std::uintptr_t>( model_handle );
			if ( !cmodel )
			{
				return false;
			}

			for ( std::uintptr_t off = 0x8; off < 0x180; off += 8 )
			{
				const auto p = g::memory.read<std::uintptr_t>( cmodel + off );
				if ( p < 0x10000ULL || p > 0x00007FFFFFFEFFFFULL )
				{
					continue;
				}

				auto s = g::memory.read_string( p, 384 );
				if ( s.size( ) < 20u || s.size( ) > 420u )
				{
					continue;
				}

				const auto sl = to_lower_copy( s );
				if ( !is_candidate_model_path_string( sl ) )
				{
					continue;
				}

				out = std::move( s );
				return true;
			}

			return false;
		}

		void fill_model_path_candidates(
			const std::uintptr_t pawn,
			std::vector<std::string>& out,
			std::unordered_set<std::string>& seen_lower )
		{
			const auto push_unique = [ & ]( std::string s )
			{
				if ( s.size( ) < 8u )
				{
					return;
				}

				auto lo = to_lower_copy( s );
				if ( !seen_lower.insert( std::move( lo ) ).second )
				{
					return;
				}

				out.push_back( std::move( s ) );
			};

			if ( !pawn )
			{
				return;
			}

			const auto game_scene_node = g::memory.read<std::uintptr_t>( pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) );
			if ( !game_scene_node )
			{
				return;
			}

			std::string cmodel_path;
			if ( try_read_cmodel_display_path( game_scene_node, cmodel_path ) )
			{
				push_unique( std::move( cmodel_path ) );
			}

			const auto model_state = g::memory.read<std::uintptr_t>( game_scene_node + SCHEMA( "CSkeletonInstance", "m_modelState"_hash ) );
			if ( !model_state )
			{
				return;
			}

			auto model_name_offset = SCHEMA( "CModelState", "m_ModelName"_hash );
			if ( model_name_offset <= 0 )
			{
				model_name_offset = 0xA8;
			}

			const auto model_name_off_u = static_cast< std::uintptr_t >( model_name_offset );

			if ( model_name_off_u < 0x400u )
			{
				const auto symbol_ptr = g::memory.read<std::uintptr_t>( model_state + model_name_off_u );
				if ( symbol_ptr )
				{
					auto primary = g::memory.read_string( symbol_ptr, 192 );
					if ( !primary.empty( ) )
					{
						push_unique( std::move( primary ) );
					}
				}
			}

			for ( std::uintptr_t off = 0x18; off < 0x380; off += 8 )
			{
				if ( off == model_name_off_u )
				{
					continue;
				}

				const auto cand_ptr = g::memory.read<std::uintptr_t>( model_state + off );
				if ( cand_ptr < 0x10000ULL || cand_ptr > 0x00007FFFFFFEFFFFULL )
				{
					continue;
				}

				auto cand = g::memory.read_string( cand_ptr, 320 );
				if ( cand.size( ) < 12u )
				{
					continue;
				}

				const auto cand_lower = to_lower_copy( cand );
				if ( !is_candidate_model_path_string( cand_lower ) )
				{
					continue;
				}

				push_unique( std::move( cand ) );
			}
		}
	}

	namespace detail {

		[[nodiscard]] bool wireframe_tri_passes( const std::size_t tri_index, const float density ) noexcept
		{
			if ( density >= 0.999f )
			{
				return true;
			}

			if ( density <= 0.001f )
			{
				return ( tri_index & 63u ) == 0u;
			}

			const auto hash = ( static_cast< std::uint32_t >( tri_index ) * 2654435761u >> 24 ) & 255u;
			return static_cast< float >( hash ) <= density * 255.0f;
		}

		// Fast radix sort for pending_tri by depth (descending) - O(n) vs O(n log n)
		inline void radix_sort_tris_by_depth( std::vector<player_meshes::pending_tri>& tris, std::vector<player_meshes::pending_tri>& temp )
		{
			const auto n = tris.size( );
			if ( n < 2 ) return;

			temp.resize( n );

			// Sort by depth descending using 2-pass radix on float bits
			// Convert float to sortable uint32 (flip sign bit, flip all if negative)
			auto float_to_sort_key = []( float f ) -> std::uint32_t {
				std::uint32_t bits;
				std::memcpy( &bits, &f, sizeof( bits ) );
				// Flip sign bit, then flip all bits if originally negative
				return bits ^ ( ( static_cast<std::int32_t>( bits ) >> 31 ) | 0x80000000u );
			};

			// Count sort on lower 16 bits
			std::array<std::uint32_t, 65536> counts{};
			for ( std::size_t i = 0; i < n; ++i ) {
				++counts[ float_to_sort_key( tris[ i ].depth ) & 0xFFFF ];
			}
			std::uint32_t sum = 0;
			for ( auto& c : counts ) { auto t = c; c = sum; sum += t; }
			for ( std::size_t i = 0; i < n; ++i ) {
				auto key = float_to_sort_key( tris[ i ].depth ) & 0xFFFF;
				temp[ counts[ key ]++ ] = tris[ i ];
			}

			// Count sort on upper 16 bits (descending order - reverse indices)
			counts.fill( 0 );
			for ( std::size_t i = 0; i < n; ++i ) {
				++counts[ float_to_sort_key( temp[ i ].depth ) >> 16 ];
			}
			sum = 0;
			for ( std::size_t i = 65536; i-- > 0; ) { auto t = counts[ i ]; counts[ i ] = sum; sum += t; }
			for ( std::size_t i = 0; i < n; ++i ) {
				auto key = float_to_sort_key( temp[ i ].depth ) >> 16;
				tris[ counts[ key ]++ ] = temp[ i ];
			}
		}

		inline void sort_tris_by_depth( std::vector<player_meshes::pending_tri>& tris )
		{
			std::ranges::sort( tris, [ ]( const player_meshes::pending_tri& a, const player_meshes::pending_tri& b )
			{
				return a.depth > b.depth;
			} );
		}

		[[nodiscard]] math::matrix3x4 matrix_from_gltf_col_major( const float* col_major ) noexcept
		{
			math::matrix3x4 out{};
			for ( int col = 0; col < 4; ++col )
			{
				for ( int row = 0; row < 3; ++row )
				{
					out.mat[ row ][ col ] = col_major[ row + col * 4 ];
				}
			}
			return out;
		}

		constexpr std::size_t k_core_joint_count = 23;

		[[nodiscard]] math::matrix3x4 ibm_from_gltf( const float* col_major ) noexcept
		{
			return matrix_from_gltf_col_major( col_major );
		}

		[[nodiscard]] math::matrix3x4 matrix_mul( const math::matrix3x4& a, const math::matrix3x4& b ) noexcept
		{
			math::matrix3x4 out{};
			for ( int i = 0; i < 3; ++i )
			{
				out.mat[ i ][ 0 ] = a.mat[ i ][ 0 ] * b.mat[ 0 ][ 0 ] + a.mat[ i ][ 1 ] * b.mat[ 1 ][ 0 ] + a.mat[ i ][ 2 ] * b.mat[ 2 ][ 0 ];
				out.mat[ i ][ 1 ] = a.mat[ i ][ 0 ] * b.mat[ 0 ][ 1 ] + a.mat[ i ][ 1 ] * b.mat[ 1 ][ 1 ] + a.mat[ i ][ 2 ] * b.mat[ 2 ][ 1 ];
				out.mat[ i ][ 2 ] = a.mat[ i ][ 0 ] * b.mat[ 0 ][ 2 ] + a.mat[ i ][ 1 ] * b.mat[ 1 ][ 2 ] + a.mat[ i ][ 2 ] * b.mat[ 2 ][ 2 ];
				out.mat[ i ][ 3 ] = a.mat[ i ][ 0 ] * b.mat[ 0 ][ 3 ] + a.mat[ i ][ 1 ] * b.mat[ 1 ][ 3 ] + a.mat[ i ][ 2 ] * b.mat[ 2 ][ 3 ] + a.mat[ i ][ 3 ];
			}
			return out;
		}

		[[nodiscard]] math::vector3 transform_point( const math::matrix3x4& m, const math::vector3& p ) noexcept
		{
			return
			{
				p.x * m.mat[ 0 ][ 0 ] + p.y * m.mat[ 0 ][ 1 ] + p.z * m.mat[ 0 ][ 2 ] + m.mat[ 0 ][ 3 ],
				p.x * m.mat[ 1 ][ 0 ] + p.y * m.mat[ 1 ][ 1 ] + p.z * m.mat[ 1 ][ 2 ] + m.mat[ 1 ][ 3 ],
				p.x * m.mat[ 2 ][ 0 ] + p.y * m.mat[ 2 ][ 1 ] + p.z * m.mat[ 2 ][ 2 ] + m.mat[ 2 ][ 3 ],
			};
		}

		[[nodiscard]] math::matrix3x4 matrix_identity( ) noexcept
		{
			math::matrix3x4 out{};
			out.mat[ 0 ][ 0 ] = 1.0f;
			out.mat[ 1 ][ 1 ] = 1.0f;
			out.mat[ 2 ][ 2 ] = 1.0f;
			return out;
		}

		[[nodiscard]] math::matrix3x4 matrix_inverse_affine( const math::matrix3x4& m ) noexcept
		{
			math::matrix3x4 inv{};
			inv.mat[ 0 ][ 0 ] = m.mat[ 0 ][ 0 ];
			inv.mat[ 0 ][ 1 ] = m.mat[ 1 ][ 0 ];
			inv.mat[ 0 ][ 2 ] = m.mat[ 2 ][ 0 ];
			inv.mat[ 1 ][ 0 ] = m.mat[ 0 ][ 1 ];
			inv.mat[ 1 ][ 1 ] = m.mat[ 1 ][ 1 ];
			inv.mat[ 1 ][ 2 ] = m.mat[ 2 ][ 1 ];
			inv.mat[ 2 ][ 0 ] = m.mat[ 0 ][ 2 ];
			inv.mat[ 2 ][ 1 ] = m.mat[ 1 ][ 2 ];
			inv.mat[ 2 ][ 2 ] = m.mat[ 2 ][ 2 ];

			const math::vector3 neg_t{ -m.mat[ 0 ][ 3 ], -m.mat[ 1 ][ 3 ], -m.mat[ 2 ][ 3 ] };
			const auto inv_t = transform_point( inv, neg_t );
			inv.mat[ 0 ][ 3 ] = inv_t.x;
			inv.mat[ 1 ][ 3 ] = inv_t.y;
			inv.mat[ 2 ][ 3 ] = inv_t.z;
			return inv;
		}

		void build_joint_rel_bind( player_meshes::skinned_part& part )
		{
			const auto joint_count = part.inverse_bind.size( );
			if ( joint_count == 0 )
			{
				return;
			}

			part.rel_bind.resize( joint_count, matrix_identity( ) );

			std::vector<math::matrix3x4> bind_global( joint_count );
			for ( std::size_t ji = 0; ji < joint_count; ++ji )
			{
				bind_global[ ji ] = matrix_inverse_affine( part.inverse_bind[ ji ] );
			}

			for ( std::size_t ji = 0; ji < joint_count; ++ji )
			{
				const auto parent = ji < part.joint_parents.size( ) ? part.joint_parents[ ji ] : -1;
				if ( parent < 0 || static_cast< std::size_t >( parent ) >= joint_count )
				{
					continue;
				}

				part.rel_bind[ ji ] = matrix_mul(
					matrix_inverse_affine( bind_global[ static_cast< std::size_t >( parent ) ] ),
					bind_global[ ji ]
				);
			}
		}

		[[nodiscard]] bool bone_position_valid( const math::vector3& pos ) noexcept
		{
			return std::isfinite( pos.x ) && std::isfinite( pos.y ) && std::isfinite( pos.z );
		}

		[[nodiscard]] std::uint32_t map_bone_name_to_game( std::string_view name )
		{
			if ( name.empty( ) )
			{
				return bones::k_max_bones;
			}

			std::string lowered( name );
			std::ranges::transform( lowered, lowered.begin( ), [ ]( const unsigned char ch ) { return static_cast< char >( std::tolower( ch ) ); } );

			static constexpr std::array<std::pair<const char*, std::uint32_t>, 22> k_named_bones
			{ {
				{ "pelvis", 0 },
				{ "spine_0", 1 },
				{ "spine_1", 2 },
				{ "spine_2", 3 },
				{ "spine_3", 4 },
				{ "neck_0", 5 },
				{ "neck", 5 },
				{ "head_0", 6 },
				{ "head", 6 },
				{ "clavicle_l", 8 },
				{ "arm_upper_l", 9 },
				{ "arm_lower_l", 10 },
				{ "hand_l", 11 },
				{ "clavicle_r", 12 },
				{ "arm_upper_r", 13 },
				{ "arm_lower_r", 14 },
				{ "hand_r", 15 },
				{ "leg_upper_l", 17 },
				{ "leg_lower_l", 18 },
				{ "ankle_l", 19 },
				{ "leg_upper_r", 20 },
				{ "leg_lower_r", 21 },
			} };

			for ( const auto& [ bone_name, bone_index ] : k_named_bones )
			{
				if ( lowered == bone_name )
				{
					return bone_index;
				}
			}

			if ( lowered.find( "mask" ) != std::string::npos || lowered.find( "facewear" ) != std::string::npos )
			{
				return 7;
			}

			if ( lowered.find( "hand_l" ) != std::string::npos
				|| ( lowered.ends_with( "_l" ) && lowered.find( "finger" ) != std::string::npos ) )
			{
				return 11;
			}

			if ( lowered.find( "hand_r" ) != std::string::npos
				|| ( lowered.ends_with( "_r" ) && lowered.find( "finger" ) != std::string::npos ) )
			{
				return 15;
			}

			if ( lowered.find( "toe" ) != std::string::npos || lowered.find( "ball" ) != std::string::npos
				|| lowered.find( "foot" ) != std::string::npos )
			{
				return lowered.find( "_r" ) != std::string::npos ? 22 : 19;
			}

			if ( lowered == "ankle_l" )
			{
				return 19;
			}

			if ( lowered == "ankle_r" )
			{
				return 22;
			}

			if ( lowered.find( "thigh" ) != std::string::npos || lowered.find( "leg_upper" ) != std::string::npos )
			{
				return lowered.find( "_r" ) != std::string::npos ? 20 : 17;
			}

			if ( lowered.find( "knee" ) != std::string::npos || lowered.find( "leg_lower" ) != std::string::npos || lowered.find( "calf" ) != std::string::npos )
			{
				return lowered.find( "_r" ) != std::string::npos ? 21 : 18;
			}

			if ( lowered.find( "wrist" ) != std::string::npos || lowered.find( "elbow" ) != std::string::npos )
			{
				return lowered.find( "_r" ) != std::string::npos ? 14 : 10;
			}

			if ( lowered.find( "clavicle" ) != std::string::npos || lowered.find( "shoulder" ) != std::string::npos )
			{
				return lowered.find( "_r" ) != std::string::npos ? 12 : 8;
			}

			if ( lowered.find( "spine" ) != std::string::npos || lowered.find( "chest" ) != std::string::npos
				|| lowered.find( "gear" ) != std::string::npos || lowered.find( "vest" ) != std::string::npos
				|| lowered.find( "pouch" ) != std::string::npos || lowered.find( "plate" ) != std::string::npos
				|| lowered.find( "antenna" ) != std::string::npos || lowered.find( "radio" ) != std::string::npos
				|| lowered.find( "backpack" ) != std::string::npos || lowered.find( "holster" ) != std::string::npos )
			{
				return 4;
			}

			return bones::k_max_bones;
		}

		[[nodiscard]] bool should_load_mesh_for_chams( std::string_view mesh_name ) noexcept
		{
			if ( mesh_name.empty( ) )
			{
				return true;
			}

			std::string lowered( mesh_name );
			std::ranges::transform( lowered, lowered.begin( ), [ ]( const unsigned char ch )
			{
				return static_cast< char >( std::tolower( ch ) );
			} );

			if ( lowered.find( "firstperson_" ) != std::string::npos )
			{
				return false;
			}

			return true;
		}

		[[nodiscard]] std::int32_t find_parent_joint_index( const cgltf_skin& skin, const cgltf_node* node ) noexcept
		{
			if ( !skin.joints || !node || !node->parent )
			{
				return -1;
			}

			for ( cgltf_size ji = 0; ji < skin.joints_count; ++ji )
			{
				if ( skin.joints[ ji ] == node->parent )
				{
					return static_cast< std::int32_t >( ji );
				}
			}

			return find_parent_joint_index( skin, node->parent );
		}

		[[nodiscard]] std::int32_t core_flat_parent( const std::size_t joint_index ) noexcept
		{
			static constexpr std::array<std::int32_t, k_core_joint_count> k_parents
			{ {
				-1, // 0  pelvis
				0,  // 1  spine_0
				1,  // 2  spine_1
				2,  // 3  spine_2
				3,  // 4  spine_3
				4,  // 5  neck
				5,  // 6  head
				6,  // 7  gas mask / facewear
				4,  // 8  clavicle_l
				8,  // 9  arm_upper_l
				9,  // 10 arm_lower_l
				10, // 11 hand_l
				4,  // 12 clavicle_r
				12, // 13 arm_upper_r
				13, // 14 arm_lower_r
				14, // 15 hand_r
				4,  // 16 chest gear
				0,  // 17 leg_upper_l
				17, // 18 leg_lower_l
				18, // 19 ankle_l
				0,  // 20 leg_upper_r
				20, // 21 leg_lower_r
				21, // 22 ankle_r
			} };

			if ( joint_index >= k_core_joint_count )
			{
				return -1;
			}

			return k_parents[ joint_index ];
		}

		[[nodiscard]] std::uint32_t map_core_joint_to_game( const std::size_t joint_index ) noexcept
		{
			// ctm_sas / ctm_fbi: glTF skin joint index -> CS2 game bone (non-linear).
			static constexpr std::array<std::uint32_t, k_core_joint_count> k_ctm_core_map
			{ {
				0,  // 0  pelvis
				1,  // 1  spine_0
				2,  // 2  spine_1
				3,  // 3  spine_2
				4,  // 4  spine_3
				5,  // 5  neck
				6,  // 6  head
				7,  // 7  gas mask / facewear
				8,  // 8  clavicle_l
				9,  // 9  arm_upper_l
				10, // 10 arm_lower_l
				11, // 11 hand_l
				12, // 12 clavicle_r
				13, // 13 arm_upper_r
				14, // 14 arm_lower_r
				15, // 15 hand_r
				4,  // 16 chest gear / antenna
				17, // 17 leg_upper_l
				18, // 18 leg_lower_l
				19, // 19 ankle_l
				20, // 20 leg_upper_r
				21, // 21 leg_lower_r
				22, // 22 ankle_r
			} };

			if ( joint_index >= k_core_joint_count )
			{
				return bones::k_max_bones;
			}

			return k_ctm_core_map[ joint_index ];
		}

		void resolve_unmapped_game_bones( const cgltf_skin& skin, std::vector<std::uint32_t>& mapped );

		[[nodiscard]] bool mapping_looks_like_misattached_gear(
			const std::uint32_t game_bone,
			const math::vector3& center ) noexcept
		{
			if ( game_bone < 17 || game_bone > 22 )
			{
				return false;
			}

			// Torso gear parented to leg bones in glTF stays near body midline (low |X|, moderate Y).
			// Real thigh/hip verts sit laterally outward ? do not remap those to spine.
			if ( center.z <= 26.0f )
			{
				return false;
			}

			if ( std::abs( center.x ) >= 9.0f )
			{
				return false;
			}

			return std::abs( center.y ) < 14.0f;
		}

		[[nodiscard]] std::uint32_t map_torso_attachment_centroid_to_game_bone( const math::vector3& center ) noexcept
		{
			if ( center.z > 40.0f )
			{
				return 5;
			}

			if ( center.z > 28.0f )
			{
				return 4;
			}

			if ( center.z > 22.0f )
			{
				return 3;
			}

			return 2;
		}

		void refine_joint_mapping_from_bind_geometry( player_meshes::skinned_part& part )
		{
			const auto joint_count = part.game_bones.size( );
			if ( joint_count <= k_core_joint_count || part.bind_positions.empty( ) )
			{
				return;
			}

			std::vector<math::vector3> accum( joint_count, {} );
			std::vector<float> weight_sum( joint_count, 0.0f );

			for ( std::size_t vi = 0; vi < part.bind_positions.size( ); ++vi )
			{
				if ( vi >= part.joints.size( ) || vi >= part.weights.size( ) )
				{
					continue;
				}

				const auto& pos = part.bind_positions[ vi ];
				const auto& joints = part.joints[ vi ];
				const auto& weights = part.weights[ vi ];

				for ( int k = 0; k < 4; ++k )
				{
					if ( weights[ k ] <= k_min_weight )
					{
						continue;
					}

					const auto ji = static_cast< std::size_t >( joints[ k ] );
					if ( ji >= joint_count )
					{
						continue;
					}

					accum[ ji ] += pos * weights[ k ];
					weight_sum[ ji ] += weights[ k ];
				}
			}

			for ( std::size_t ji = k_core_joint_count; ji < joint_count; ++ji )
			{
				if ( weight_sum[ ji ] < 1.0f )
				{
					continue;
				}

				const auto center = accum[ ji ] / weight_sum[ ji ];
				const auto current_bone = part.game_bones[ ji ];
				if ( !mapping_looks_like_misattached_gear( current_bone, center ) )
				{
					continue;
				}

				const auto region_bone = map_torso_attachment_centroid_to_game_bone( center );
				if ( region_bone < bones::k_max_bones )
				{
					part.game_bones[ ji ] = region_bone;
				}
			}
		}

		[[nodiscard]] std::vector<std::uint32_t> build_joint_to_game_bone_map(
			const cgltf_skin& skin,
			const cgltf_data* data,
			std::vector<bool>& direct_game_bone )
		{
			std::vector<std::uint32_t> mapped( skin.joints_count, bones::k_max_bones );
			direct_game_bone.assign( skin.joints_count, false );
			if ( !skin.joints || !data )
			{
				return mapped;
			}

			for ( cgltf_size ji = 0; ji < skin.joints_count; ++ji )
			{
				const auto* joint_node = skin.joints[ ji ];
				if ( !joint_node )
				{
					continue;
				}

				if ( joint_node->name && joint_node->name[ 0 ] != '\0' )
				{
					const auto named = map_bone_name_to_game( joint_node->name );
					if ( named < bones::k_max_bones )
					{
						mapped[ ji ] = named;
						direct_game_bone[ ji ] = true;
						continue;
					}
				}

				const auto core = map_core_joint_to_game( static_cast< std::size_t >( ji ) );
				if ( core < bones::k_max_bones && ji < k_core_joint_count )
				{
					mapped[ ji ] = core;
					direct_game_bone[ ji ] = true;
				}
			}

			resolve_unmapped_game_bones( skin, mapped );
			return mapped;
		}

		void resolve_unmapped_game_bones( const cgltf_skin& skin, std::vector<std::uint32_t>& mapped )
		{
			if ( !skin.joints || mapped.empty( ) )
			{
				return;
			}

			const auto joint_count = mapped.size( );

			for ( std::size_t ji = 0; ji < std::min( joint_count, k_core_joint_count ); ++ji )
			{
				if ( mapped[ ji ] < bones::k_max_bones )
				{
					continue;
				}

				auto parent = core_flat_parent( ji );
				while ( parent >= 0 )
				{
					const auto parent_index = static_cast< std::size_t >( parent );
					if ( parent_index < mapped.size( ) && mapped[ parent_index ] < bones::k_max_bones )
					{
						mapped[ ji ] = mapped[ parent_index ];
						break;
					}

					parent = core_flat_parent( parent_index );
				}
			}

			auto changed = true;
			while ( changed )
			{
				changed = false;

				for ( std::size_t ji = k_core_joint_count; ji < joint_count; ++ji )
				{
					if ( mapped[ ji ] < bones::k_max_bones )
					{
						continue;
					}

					const auto* joint_node = skin.joints[ ji ];
					const auto parent = find_parent_joint_index( skin, joint_node );
					if ( parent < 0 )
					{
						continue;
					}

					const auto parent_index = static_cast< std::size_t >( parent );
					if ( parent_index < mapped.size( ) && mapped[ parent_index ] < bones::k_max_bones )
					{
						mapped[ ji ] = mapped[ parent_index ];
						changed = true;
					}
				}
			}

			for ( std::size_t ji = k_core_joint_count; ji < joint_count; ++ji )
			{
				if ( mapped[ ji ] < bones::k_max_bones )
				{
					continue;
				}

				const auto* joint_node = skin.joints[ ji ];
				if ( joint_node && joint_node->name && joint_node->name[ 0 ] != '\0' )
				{
					const auto named = map_bone_name_to_game( joint_node->name );
					if ( named < bones::k_max_bones )
					{
						mapped[ ji ] = named;
						continue;
					}
				}

				auto parent = find_parent_joint_index( skin, joint_node );
				while ( parent >= 0 )
				{
					const auto parent_index = static_cast< std::size_t >( parent );
					if ( parent_index < mapped.size( ) && mapped[ parent_index ] < bones::k_max_bones )
					{
						mapped[ ji ] = mapped[ parent_index ];
						break;
					}

					parent = find_parent_joint_index( skin, skin.joints[ parent_index ] );
				}

				// Leave unmapped; hierarchical palette resolves via rel_bind + parent chain.
			}
		}

		[[nodiscard]] bool assign_game_bone_matrix(
			const bones::data& bones,
			const std::uint32_t game_bone,
			math::matrix3x4& out ) noexcept
		{
			if ( game_bone >= bones::k_max_bones || game_bone >= bones.bones.size( ) )
			{
				return false;
			}

			if ( !bone_position_valid( bones.bones[ game_bone ].position ) )
			{
				return false;
			}

			out = bones.get_matrix( game_bone );
			return true;
		}

		void build_joint_palette(
			const player_meshes::skinned_part& part,
			const bones::data& bones,
			std::vector<math::matrix3x4>& palette,
			std::vector<math::matrix3x4>& anim_global,
			std::vector<bool>& resolved )
		{
			const auto joint_count = part.inverse_bind.size( );
			palette.resize( joint_count );
			anim_global.resize( joint_count );
			resolved.assign( joint_count, false );

			const auto root_matrix = bones.get_matrix( 0 );

			for ( std::size_t ji = 0; ji < joint_count; ++ji )
			{
				const auto game_bone = ji < part.game_bones.size( ) ? part.game_bones[ ji ] : bones::k_max_bones;
				const auto direct = ji < part.direct_game_bone.size( ) && part.direct_game_bone[ ji ];

				if ( direct && assign_game_bone_matrix( bones, game_bone, anim_global[ ji ] ) )
				{
					resolved[ ji ] = true;
				}
			}

			for ( std::size_t ji = 0; ji < joint_count && ji < k_core_joint_count; ++ji )
			{
				if ( resolved[ ji ] )
				{
					continue;
				}

				const auto game_bone = ji < part.game_bones.size( ) ? part.game_bones[ ji ] : bones::k_max_bones;
				if ( assign_game_bone_matrix( bones, game_bone, anim_global[ ji ] ) )
				{
					resolved[ ji ] = true;
				}
			}

			auto changed = true;
			while ( changed )
			{
				changed = false;

				for ( std::size_t ji = 0; ji < joint_count; ++ji )
				{
					if ( resolved[ ji ] )
					{
						continue;
					}

					const auto parent = ji < part.joint_parents.size( ) ? part.joint_parents[ ji ] : -1;
					if ( parent < 0 || static_cast< std::size_t >( parent ) >= joint_count || !resolved[ static_cast< std::size_t >( parent ) ] )
					{
						continue;
					}

					const auto& rel = ji < part.rel_bind.size( ) ? part.rel_bind[ ji ] : matrix_identity( );
					anim_global[ ji ] = matrix_mul( anim_global[ static_cast< std::size_t >( parent ) ], rel );
					resolved[ ji ] = true;
					changed = true;
				}
			}

			for ( std::size_t ji = 0; ji < joint_count; ++ji )
			{
				if ( !resolved[ ji ] )
				{
					auto parent = ji < part.joint_parents.size( ) ? part.joint_parents[ ji ] : -1;
					while ( parent >= 0 && static_cast< std::size_t >( parent ) < joint_count && !resolved[ static_cast< std::size_t >( parent ) ] )
					{
						parent = part.joint_parents[ static_cast< std::size_t >( parent ) ];
					}

					if ( parent >= 0 && static_cast< std::size_t >( parent ) < joint_count && resolved[ static_cast< std::size_t >( parent ) ] )
					{
						const auto& rel = ji < part.rel_bind.size( ) ? part.rel_bind[ ji ] : matrix_identity( );
						anim_global[ ji ] = matrix_mul( anim_global[ static_cast< std::size_t >( parent ) ], rel );
					}
					else
					{
						anim_global[ ji ] = root_matrix;
					}
				}

				palette[ ji ] = matrix_mul( anim_global[ ji ], part.inverse_bind[ ji ] );
			}
		}

		[[nodiscard]] std::uint16_t rigid_joint_for_node( const cgltf_node& node, const cgltf_size node_index ) noexcept
		{
			if ( node.name && node.name[ 0 ] != '\0' )
			{
				std::string lowered( node.name );
				std::ranges::transform( lowered, lowered.begin( ), [ ]( const unsigned char ch )
				{
					return static_cast< char >( std::tolower( ch ) );
				} );

				if ( lowered.find( "hand" ) != std::string::npos && lowered.find( "_r" ) != std::string::npos )
				{
					return 15;
				}

				if ( lowered.find( "hand" ) != std::string::npos )
				{
					return 11;
				}

				if ( lowered.find( "foot" ) != std::string::npos || lowered.find( "toe" ) != std::string::npos )
				{
					return lowered.find( "_r" ) != std::string::npos ? 22 : 19;
				}

				if ( lowered.find( "gear" ) != std::string::npos || lowered.find( "antenna" ) != std::string::npos || lowered.find( "radio" ) != std::string::npos )
				{
					return 16;
				}
			}

			if ( node_index == 95 )
			{
				return 16;
			}

			return 0;
		}

		[[nodiscard]] bool load_rigid_primitive(
			const cgltf_primitive& prim,
			const cgltf_node& node,
			player_meshes::skinned_part& part,
			const std::uint16_t joint_index )
		{
			if ( prim.type != cgltf_primitive_type_triangles || part.inverse_bind.empty( ) )
			{
				return false;
			}

			if ( joint_index >= part.inverse_bind.size( ) )
			{
				return false;
			}

			const cgltf_accessor* pos_acc{};
			for ( cgltf_size ai = 0; ai < prim.attributes_count; ++ai )
			{
				if ( prim.attributes[ ai ].type == cgltf_attribute_type_position )
				{
					pos_acc = prim.attributes[ ai ].data;
					break;
				}
			}

			if ( !pos_acc || pos_acc->count < 3 )
			{
				return false;
			}

			float node_world[ 16 ]{};
			cgltf_node_transform_world( &node, node_world );
			const auto node_matrix = matrix_from_gltf_col_major( node_world );

			player_meshes::skinned_part chunk{};
			chunk.bind_positions.resize( pos_acc->count );
			chunk.joints.resize( pos_acc->count );
			chunk.weights.resize( pos_acc->count );

			for ( cgltf_size vi = 0; vi < pos_acc->count; ++vi )
			{
				float pos[ 3 ]{};
				cgltf_accessor_read_float( pos_acc, vi, pos, 3 );
				const math::vector3 local{ pos[ 0 ], pos[ 1 ], pos[ 2 ] };
				chunk.bind_positions[ vi ] = transform_point( node_matrix, local );
				chunk.joints[ vi ] = { joint_index, joint_index, joint_index, joint_index };
				chunk.weights[ vi ] = { 1.0f, 0.0f, 0.0f, 0.0f };
			}

			if ( prim.indices )
			{
				chunk.indices.resize( prim.indices->count );
				for ( cgltf_size ii = 0; ii < prim.indices->count; ++ii )
				{
					chunk.indices[ ii ] = static_cast< std::uint32_t >( cgltf_accessor_read_index( prim.indices, ii ) );
				}
			}
			else
			{
				chunk.indices.resize( pos_acc->count );
				std::iota( chunk.indices.begin( ), chunk.indices.end( ), 0u );
			}

			const auto base_vertex = static_cast< std::uint32_t >( part.bind_positions.size( ) );
			part.bind_positions.insert( part.bind_positions.end( ), chunk.bind_positions.begin( ), chunk.bind_positions.end( ) );
			part.joints.insert( part.joints.end( ), chunk.joints.begin( ), chunk.joints.end( ) );
			part.weights.insert( part.weights.end( ), chunk.weights.begin( ), chunk.weights.end( ) );

			part.indices.reserve( part.indices.size( ) + chunk.indices.size( ) );
			for ( const auto index : chunk.indices )
			{
				part.indices.push_back( index + base_vertex );
			}

			return true;
		}

		void append_rigid_primitive(
			const cgltf_primitive& prim,
			const cgltf_node& node,
			player_meshes::skinned_part& part,
			const std::uint16_t joint_index )
		{
			load_rigid_primitive( prim, node, part, joint_index );
		}

		[[nodiscard]] std::uint8_t segment_role_from_name( const std::string_view name ) noexcept
		{
			if ( name.empty( ) )
			{
				return 0;
			}

			std::string lowered( name );
			std::ranges::transform( lowered, lowered.begin( ), [ ]( const unsigned char ch )
			{
				return static_cast< char >( std::tolower( ch ) );
			} );

			if ( lowered.find( "thirdperson_body" ) != std::string::npos )
			{
				return 1;
			}

			if ( lowered.find( "thirdperson_default_gloves" ) != std::string::npos )
			{
				return 2;
			}

			if ( lowered.find( "defusekit" ) != std::string::npos )
			{
				return 3;
			}

			return 0;
		}

		void finish_mesh_segment( player_meshes::skinned_part& part, player_meshes::mesh_segment& segment )
		{
			segment.vertex_count = part.bind_positions.size( ) - segment.vertex_offset;
			segment.triangle_count = ( part.indices.size( ) / 3 ) - segment.tri_index_offset;

			if ( segment.vertex_count == 0 )
			{
				segment.bind_min = {};
				segment.bind_max = {};
				return;
			}

			segment.bind_min = part.bind_positions[ segment.vertex_offset ];
			segment.bind_max = segment.bind_min;

			const auto end_vertex = segment.vertex_offset + segment.vertex_count;
			for ( std::size_t vi = segment.vertex_offset; vi < end_vertex; ++vi )
			{
				const auto& pos = part.bind_positions[ vi ];
				segment.bind_min.x = std::min( segment.bind_min.x, pos.x );
				segment.bind_min.y = std::min( segment.bind_min.y, pos.y );
				segment.bind_min.z = std::min( segment.bind_min.z, pos.z );
				segment.bind_max.x = std::max( segment.bind_max.x, pos.x );
				segment.bind_max.y = std::max( segment.bind_max.y, pos.y );
				segment.bind_max.z = std::max( segment.bind_max.z, pos.z );
			}

			segment.role = segment_role_from_name( segment.node_name );
		}

		void push_mesh_segment( player_meshes::skinned_part& part, player_meshes::mesh_segment segment )
		{
			if ( part.segments.size( ) >= player_meshes::k_max_debug_segments )
			{
				return;
			}

			finish_mesh_segment( part, segment );
			part.segments.push_back( std::move( segment ) );
		}

		[[nodiscard]] const char* segment_role_hint( const player_meshes::mesh_segment& segment ) noexcept
		{
			switch ( segment.role )
			{
			case 1: return "body";
			case 2: return "gloves";
			case 3: return "defusekit";
			default: break;
			}

			if ( !segment.node_name.empty( ) )
			{
				std::string lowered( segment.node_name );
				std::ranges::transform( lowered, lowered.begin( ), [ ]( const unsigned char ch )
				{
					return static_cast< char >( std::tolower( ch ) );
				} );

				if ( lowered.find( "thirdperson_body" ) != std::string::npos )
				{
					return "body";
				}

				if ( lowered.find( "thirdperson_default_gloves" ) != std::string::npos )
				{
					return "gloves";
				}

				if ( lowered.find( "defusekit" ) != std::string::npos )
				{
					return "defusekit";
				}

				if ( lowered.find( "firstperson_sleeves" ) != std::string::npos )
				{
					return "fp_sleeves";
				}

				if ( lowered.find( "firstperson_default_gloves_arms" ) != std::string::npos )
				{
					return "fp_arms";
				}
			}

			return "other";
		}

		[[nodiscard]] std::array<std::pair<std::uint16_t, float>, 3> segment_top_joints(
			const player_meshes::skinned_part& part,
			const player_meshes::mesh_segment& segment )
		{
			std::array<std::pair<std::uint16_t, float>, 3> top{};
			if ( segment.vertex_count == 0 || segment.vertex_offset >= part.joints.size( ) )
			{
				return top;
			}

			std::unordered_map<std::uint16_t, float> weight_sums{};
			const auto end_vertex = std::min( segment.vertex_offset + segment.vertex_count, part.joints.size( ) );
			for ( std::size_t vi = segment.vertex_offset; vi < end_vertex; ++vi )
			{
				const auto& joints = part.joints[ vi ];
				const auto& weights = part.weights[ vi ];
				for ( int k = 0; k < 4; ++k )
				{
					if ( weights[ k ] <= k_min_weight )
					{
						continue;
					}

					weight_sums[ joints[ k ] ] += weights[ k ];
				}
			}

			std::vector<std::pair<std::uint16_t, float>> ranked{};
			ranked.reserve( weight_sums.size( ) );
			for ( const auto& [ joint, weight ] : weight_sums )
			{
				ranked.emplace_back( joint, weight );
			}

			std::ranges::sort( ranked, [ ]( const auto& a, const auto& b )
			{
				return a.second > b.second;
			} );

			for ( std::size_t i = 0; i < top.size( ) && i < ranked.size( ); ++i )
			{
				top[ i ] = ranked[ i ];
			}

			return top;
		}

		void dump_mesh_debug_asset( const player_meshes::asset& asset, const std::filesystem::path& source_path )
		{
			const auto& part = asset.body;
			const auto total_tris = part.indices.size( ) / 3;

			std::size_t skinned_nodes{};
			std::size_t rigid_nodes{};
			for ( const auto& segment : part.segments )
			{
				if ( segment.skinned )
				{
					++skinned_nodes;
				}
				else
				{
					++rigid_nodes;
				}
			}

			( void )skinned_nodes;
			( void )rigid_nodes;
			( void )total_tris;

			try
			{
				wchar_t module_path[ MAX_PATH ]{};
				GetModuleFileNameW( nullptr, module_path, MAX_PATH );
				const auto out_path = std::filesystem::path( module_path ).parent_path( ) / ( "mesh_debug_" + asset.key + ".txt" );

				std::ofstream out{ out_path };
				if ( !out )
				{
					return;
				}

				out << "source: " << source_path.string( ) << '\n';
				out << "key: " << asset.key << '\n';
				out << "segments: " << part.segments.size( ) << " skinned: " << skinned_nodes << " rigid: " << rigid_nodes << '\n';
				out << "vertices: " << part.bind_positions.size( ) << " triangles: " << total_tris << '\n';

				for ( const auto& segment : part.segments )
				{
					const auto bind_center = ( segment.bind_min + segment.bind_max ) * 0.5f;
					const auto top_joints = segment_top_joints( part, segment );

					out << '[' << segment.node_index << "] "
						<< ( segment.skinned ? "skinned" : "rigid" )
						<< " \"" << segment.node_name << '"'
						<< " hint=" << segment_role_hint( segment )
						<< " center=" << bind_center.x << ',' << bind_center.y << ',' << bind_center.z;

					if ( segment.skinned )
					{
						out << " skin_joints=" << segment.skin_joint_count;
					}
					else
					{
						out << " joint=" << segment.rigid_joint;
					}

					out << " verts=" << segment.vertex_count
						<< " tris=" << segment.triangle_count
						<< " tri_off=" << segment.tri_index_offset;

					for ( std::size_t ji = 0; ji < top_joints.size( ); ++ji )
					{
						if ( top_joints[ ji ].second <= k_min_weight )
						{
							continue;
						}

						const auto joint = top_joints[ ji ].first;
						const auto game_bone = joint < part.game_bones.size( ) ? part.game_bones[ joint ] : bones::k_max_bones;
						out << " j" << ji << '=' << joint << "(game " << game_bone << ')';
					}

					out << '\n';
				}
			}
			catch ( ... )
			{
			}
		}

		[[nodiscard]] bool bounds_on_screen( const bounds::data& bounds ) noexcept
		{
			if ( !bounds.is_valid( ) )
			{
				return true;
			}

			const auto [ display_w, display_h ] = zdraw::get_display_size( );
			return bounds.max.x >= 0.0f
				&& bounds.min.x <= display_w
				&& bounds.max.y >= 0.0f
				&& bounds.min.y <= display_h;
		}

		[[nodiscard]] bool capsule_points_visible( const math::vector3& eye, const math::vector3& cap_a, const math::vector3& cap_b ) noexcept
		{
			const auto mid = ( cap_a + cap_b ) * 0.5f;
			if ( ( mid - eye ).length( ) < 8.0f )
			{
				return true;
			}

			return systems::visibility_point_clear( eye, cap_a )
				|| systems::visibility_point_clear( eye, cap_b )
				|| systems::visibility_point_clear( eye, mid );
		}

		[[nodiscard]] std::uint32_t segment_game_bone( const player_meshes::mesh_segment& segment ) noexcept
		{
			if ( segment.node_name.empty( ) )
			{
				return 4;
			}

			std::string lowered( segment.node_name );
			std::ranges::transform( lowered, lowered.begin( ), [ ]( const unsigned char ch )
			{
				return static_cast< char >( std::tolower( ch ) );
			} );

			if ( lowered.find( "thirdperson_default_gloves" ) != std::string::npos )
			{
				return 11;
			}

			if ( lowered.find( "defusekit" ) != std::string::npos )
			{
				return 8;
			}

			if ( lowered.find( "thirdperson_body" ) != std::string::npos )
			{
				return 4;
			}

			return segment.rigid_joint > 0 ? segment.rigid_joint : 4;
		}

		[[nodiscard]] std::vector<std::uint32_t> build_vertex_segment_ids( const player_meshes::skinned_part& part )
		{
			std::vector<std::uint32_t> ids( part.bind_positions.size( ), 0 );
			for ( std::size_t si = 0; si < part.segments.size( ); ++si )
			{
				const auto& segment = part.segments[ si ];
				const auto end_vertex = std::min( segment.vertex_offset + segment.vertex_count, ids.size( ) );
				for ( std::size_t vi = segment.vertex_offset; vi < end_vertex; ++vi )
				{
					ids[ vi ] = static_cast< std::uint32_t >( si );
				}
			}

			return ids;
		}

		void build_segment_visibility_cache(
			const player_meshes::skinned_part& part,
			const bones::data& bones,
			const hitboxes::set& hitbox_set,
			const std::vector<math::matrix3x4>& palette,
			const math::vector3& eye,
			std::vector<std::uint8_t>& out )
		{
			const auto segment_count = std::min( part.segments.size( ), systems::k_mesh_gpu_max_segments );
			out.assign( segment_count, 0 );

			for ( std::size_t si = 0; si < segment_count; ++si )
			{
				const auto& segment = part.segments[ si ];
				const auto game_bone = segment_game_bone( segment );
				bool visible = false;
				bool tested = false;

				for ( const auto& hb : hitbox_set )
				{
					if ( hb.bone != static_cast< int >( game_bone ) )
					{
						continue;
					}

					const auto capsule = hitboxes::to_world_capsule( bones, hb );
					if ( !capsule )
					{
						continue;
					}

					visible = capsule_points_visible( eye, capsule->cap_a, capsule->cap_b );
					tested = true;
					break;
				}

				if ( !tested )
				{
					const auto bind_center = ( segment.bind_min + segment.bind_max ) * 0.5f;
					math::vector3 world_target{};

					if ( !palette.empty( ) && segment.vertex_offset < part.joints.size( ) )
					{
						const auto joint = static_cast< std::size_t >( part.joints[ segment.vertex_offset ][ 0 ] );
						if ( joint < palette.size( ) )
						{
							world_target = transform_point( palette[ joint ], bind_center );
						}
					}

					if ( world_target.x == 0.0f && world_target.y == 0.0f && world_target.z == 0.0f && game_bone < bones.bones.size( ) )
					{
						world_target = bones.bones[ game_bone ].position;
					}

					if ( world_target.x != 0.0f || world_target.y != 0.0f || world_target.z != 0.0f )
					{
						visible = systems::visibility_point_clear( eye, world_target );
						if ( !visible && game_bone < bones.bones.size( ) )
						{
							visible = systems::visibility_point_clear( eye, bones.bones[ game_bone ].position );
						}
					}
				}

				out[ si ] = visible ? 1 : 0;
			}
		}

		[[nodiscard]] float triangle_bind_area(
			const std::vector<math::vector3>& bind_positions,
			const std::size_t i0,
			const std::size_t i1,
			const std::size_t i2 ) noexcept
		{
			const auto& a = bind_positions[ i0 ];
			const auto& b = bind_positions[ i1 ];
			const auto& c = bind_positions[ i2 ];

			const auto ab_x = b.x - a.x;
			const auto ab_y = b.y - a.y;
			const auto ab_z = b.z - a.z;
			const auto ac_x = c.x - a.x;
			const auto ac_y = c.y - a.y;
			const auto ac_z = c.z - a.z;

			const auto cx = ab_y * ac_z - ab_z * ac_y;
			const auto cy = ab_z * ac_x - ab_x * ac_z;
			const auto cz = ab_x * ac_y - ab_y * ac_x;
			return std::sqrt( cx * cx + cy * cy + cz * cz ) * 0.5f;
		}

		[[nodiscard]] bool vertex_head_weighted( const player_meshes::skinned_part& part, const std::size_t vi ) noexcept
		{
			if ( vi >= part.joints.size( ) || vi >= part.weights.size( ) )
			{
				return false;
			}

			for ( int k = 0; k < 4; ++k )
			{
				if ( part.weights[ vi ][ k ] <= k_min_weight )
				{
					continue;
				}

				const auto ji = static_cast< std::size_t >( part.joints[ vi ][ k ] );
				if ( ji >= part.game_bones.size( ) )
				{
					continue;
				}

				const auto gb = part.game_bones[ ji ];
				if ( gb == 5u || gb == 6u || gb == 7u )
				{
					return true;
				}
			}

			return false;
		}

		[[nodiscard]] float triangle_importance( const player_meshes::skinned_part& part, const std::size_t i0, const std::size_t i1, const std::size_t i2 ) noexcept
		{
			auto a = triangle_bind_area( part.bind_positions, i0, i1, i2 );
			if ( a <= 0.0f )
			{
				a = 1e-6f;
			}

			const auto head = vertex_head_weighted( part, i0 ) || vertex_head_weighted( part, i1 ) || vertex_head_weighted( part, i2 );
			return head ? ( a * 10.0f ) : a;
		}

		void filter_mesh_indices_by_detail( player_meshes::skinned_part& part, const float detail )
		{
			const auto tri_count = part.indices.size( ) / 3;
			if ( tri_count < 2 )
			{
				return;
			}

			const auto d = std::clamp( detail, 0.15f, 1.0f );
			if ( d >= 0.999f )
			{
				return;
			}

			const auto keep_ratio = std::max( d * d, d * 0.65f + 0.11f );
			const auto keep_count = std::clamp<std::size_t>(
				static_cast< std::size_t >( static_cast< float >( tri_count ) * keep_ratio ),
				std::min<std::size_t>( 48u, tri_count ),
				tri_count );

			std::vector<std::pair<float, std::size_t>> ranked{};
			ranked.reserve( tri_count );

			for ( std::size_t ti = 0; ti < tri_count; ++ti )
			{
				const auto i0 = part.indices[ ti * 3 ];
				const auto i1 = part.indices[ ti * 3 + 1 ];
				const auto i2 = part.indices[ ti * 3 + 2 ];
				if ( i0 >= part.bind_positions.size( ) || i1 >= part.bind_positions.size( ) || i2 >= part.bind_positions.size( ) )
				{
					continue;
				}

				ranked.emplace_back( triangle_importance( part, i0, i1, i2 ), ti );
			}

			if ( ranked.empty( ) )
			{
				return;
			}

			std::ranges::sort( ranked, [ ]( const auto& x, const auto& y )
			{
				return x.first > y.first;
			} );

			const auto final_keep = std::min( keep_count, ranked.size( ) );
			std::vector<std::uint32_t> filtered{};
			filtered.reserve( final_keep * 3 );

			for ( std::size_t ki = 0; ki < final_keep; ++ki )
			{
				const auto ti = ranked[ ki ].second;
				filtered.push_back( part.indices[ ti * 3 ] );
				filtered.push_back( part.indices[ ti * 3 + 1 ] );
				filtered.push_back( part.indices[ ti * 3 + 2 ] );
			}

			part.indices = std::move( filtered );
		}

		[[nodiscard]] bool uses_mesh_visibility( const settings::chams& ) noexcept
		{
			return false;
		}

		// GLB roots: exe dir first, then parent (useful when running from build/ subfolder).
		[[nodiscard]] std::array<std::filesystem::path, 4> mesh_roots( )
		{
			wchar_t module_path[ MAX_PATH ]{};
			GetModuleFileNameW( nullptr, module_path, MAX_PATH );
			const auto exe_dir = std::filesystem::path( module_path ).parent_path( );

			return {
				exe_dir / "meshes",
				exe_dir / "meshes2",
				exe_dir.parent_path( ) / "meshes",
				exe_dir.parent_path( ) / "meshes2",
			};
		}

		void read_joints( const cgltf_accessor* accessor, const cgltf_size vertex, std::array<std::uint16_t, 4>& out )
		{
			out = { 0, 0, 0, 0 };
			if ( !accessor )
			{
				return;
			}

			cgltf_uint values[ 4 ]{};
			if ( cgltf_accessor_read_uint( accessor, vertex, values, 4 ) )
			{
				out = {
					static_cast< std::uint16_t >( values[ 0 ] ),
					static_cast< std::uint16_t >( values[ 1 ] ),
					static_cast< std::uint16_t >( values[ 2 ] ),
					static_cast< std::uint16_t >( values[ 3 ] ),
				};
			}
		}

		void read_weights( const cgltf_accessor* accessor, const cgltf_size vertex, std::array<float, 4>& out )
		{
			out = { 1.0f, 0.0f, 0.0f, 0.0f };
			if ( !accessor )
			{
				return;
			}

			float values[ 4 ]{};
			cgltf_accessor_read_float( accessor, vertex, values, 4 );
			out = { values[ 0 ], values[ 1 ], values[ 2 ], values[ 3 ] };
		}

		[[nodiscard]] bool load_skin_data( const cgltf_skin& skin, const cgltf_data* data, player_meshes::skinned_part& part )
		{
			if ( !skin.joints_count || !skin.joints || !data )
			{
				return false;
			}

			part.game_bones = build_joint_to_game_bone_map( skin, data, part.direct_game_bone );
			part.joint_parents.resize( skin.joints_count, -1 );
			part.inverse_bind.resize( skin.joints_count );

			for ( cgltf_size ji = 0; ji < skin.joints_count; ++ji )
			{
				const auto* joint_node = skin.joints[ ji ];
				if ( joint_node )
				{
					part.joint_parents[ ji ] = find_parent_joint_index( skin, joint_node );
				}

				float matrix[ 16 ]{};
				if ( skin.inverse_bind_matrices )
				{
					cgltf_accessor_read_float( skin.inverse_bind_matrices, ji, matrix, 16 );
				}
				else
				{
					matrix[ 0 ] = matrix[ 5 ] = matrix[ 10 ] = matrix[ 15 ] = 1.0f;
				}

				part.inverse_bind[ ji ] = ibm_from_gltf( matrix );
			}

			build_joint_rel_bind( part );

			return true;
		}

		[[nodiscard]] bool load_primitive_data(
			const cgltf_primitive& prim,
			const cgltf_skin& skin,
			const cgltf_data* data,
			player_meshes::skinned_part& part )
		{
			if ( prim.type != cgltf_primitive_type_triangles )
			{
				return false;
			}

			const cgltf_accessor* pos_acc{};
			const cgltf_accessor* joints_acc{};
			const cgltf_accessor* weights_acc{};
			for ( cgltf_size ai = 0; ai < prim.attributes_count; ++ai )
			{
				switch ( prim.attributes[ ai ].type )
				{
				case cgltf_attribute_type_position: pos_acc = prim.attributes[ ai ].data; break;
				case cgltf_attribute_type_joints: joints_acc = prim.attributes[ ai ].data; break;
				case cgltf_attribute_type_weights: weights_acc = prim.attributes[ ai ].data; break;
				default: break;
				}
			}

			if ( !pos_acc || !joints_acc || !weights_acc || pos_acc->count < 3 )
			{
				return false;
			}

			if ( part.inverse_bind.empty( ) && !load_skin_data( skin, data, part ) )
			{
				return false;
			}

			part.bind_positions.resize( pos_acc->count );
			part.joints.resize( pos_acc->count );
			part.weights.resize( pos_acc->count );

			for ( cgltf_size vi = 0; vi < pos_acc->count; ++vi )
			{
				float pos[ 3 ]{};
				cgltf_accessor_read_float( pos_acc, vi, pos, 3 );
				part.bind_positions[ vi ] = { pos[ 0 ], pos[ 1 ], pos[ 2 ] };
				read_joints( joints_acc, vi, part.joints[ vi ] );
				read_weights( weights_acc, vi, part.weights[ vi ] );
			}

			if ( prim.indices )
			{
				part.indices.resize( prim.indices->count );
				for ( cgltf_size ii = 0; ii < prim.indices->count; ++ii )
				{
					part.indices[ ii ] = static_cast< std::uint32_t >( cgltf_accessor_read_index( prim.indices, ii ) );
				}
			}
			else
			{
				part.indices.resize( pos_acc->count );
				std::iota( part.indices.begin( ), part.indices.end( ), 0u );
			}

			return !part.indices.empty( );
		}

		void append_primitive(
			const cgltf_primitive& prim,
			const cgltf_skin& skin,
			const cgltf_data* data,
			player_meshes::skinned_part& part )
		{
			player_meshes::skinned_part chunk{};
			if ( !load_primitive_data( prim, skin, data, chunk ) )
			{
				return;
			}

			if ( part.inverse_bind.empty( ) )
			{
				part.inverse_bind = std::move( chunk.inverse_bind );
				part.game_bones = std::move( chunk.game_bones );
				part.joint_parents = std::move( chunk.joint_parents );
				part.rel_bind = std::move( chunk.rel_bind );
				part.direct_game_bone = std::move( chunk.direct_game_bone );
			}

			const auto base_vertex = static_cast< std::uint32_t >( part.bind_positions.size( ) );
			part.bind_positions.insert( part.bind_positions.end( ), chunk.bind_positions.begin( ), chunk.bind_positions.end( ) );
			part.joints.insert( part.joints.end( ), chunk.joints.begin( ), chunk.joints.end( ) );
			part.weights.insert( part.weights.end( ), chunk.weights.begin( ), chunk.weights.end( ) );

			part.indices.reserve( part.indices.size( ) + chunk.indices.size( ) );
			for ( const auto index : chunk.indices )
			{
				part.indices.push_back( index + base_vertex );
			}
		}

	} // namespace detail

	std::size_t player_meshes::loaded_count( ) const noexcept
	{
		return this->m_assets.size( );
	}

	std::string player_meshes::model_key_from_path( const std::string_view path )
	{
		if ( path.empty( ) )
		{
			return {};
		}

		std::string lowered( path );
		std::ranges::transform( lowered, lowered.begin( ), [ ]( const unsigned char c )
		{
			return static_cast< char >( std::tolower( c ) );
		} );

		const auto normalize_key = [ ]( std::string key ) -> std::string
		{
			if ( const auto vmdl = key.find( ".vmdl" ); vmdl != std::string::npos )
			{
				key.resize( vmdl );
			}
			else if ( const auto dot = key.find( '.' ); dot != std::string::npos )
			{
				key.resize( dot );
			}

			return key;
		};

		const auto looks_like_agent_key = [ ]( const std::string_view key ) noexcept
		{
			return key.starts_with( "ctm_" ) || key.starts_with( "tm_" ) || key.starts_with( "ct_" );
		};

		{
			std::string best_stem;
			std::size_t best_stem_len{};
			for ( std::size_t i = 0; i < lowered.size( ); ++i )
			{
				const bool ctm = lowered.size( ) - i >= 4u && lowered.compare( i, 4, "ctm_" ) == 0;
				const bool tm = !ctm && lowered.size( ) - i >= 3u && lowered.compare( i, 3, "tm_" ) == 0;
				if ( !ctm && !tm )
				{
					continue;
				}

				const auto start = i;
				auto end = start;
				while ( end < lowered.size( ) )
				{
					const auto ch = static_cast< unsigned char >( lowered[ end ] );
					if ( !std::isalnum( ch ) && lowered[ end ] != '_' )
					{
						break;
					}

					++end;
				}

				auto stem = normalize_key( lowered.substr( start, end - start ) );
				if ( looks_like_agent_key( stem ) && stem.size( ) >= 5u && stem.size( ) > best_stem_len )
				{
					best_stem_len = stem.size( );
					best_stem = std::move( stem );
				}

				i = end > start ? end - 1 : end;
			}

			if ( !best_stem.empty( ) )
			{
				return best_stem;
			}
		}

		static constexpr std::array<std::string_view, 5> k_model_path_markers
		{ {
			"agents/models/",
			"agents/",
			"characters/models/",
			"characters/",
			"models/",
		} };

		for ( const auto marker : k_model_path_markers )
		{
			const auto marker_pos = lowered.find( marker );
			if ( marker_pos == std::string::npos )
			{
				continue;
			}

			auto rest = lowered.substr( marker_pos + marker.size( ) );
			const auto slash = rest.find_last_of( "/\\" );
			auto candidate = slash != std::string::npos ? rest.substr( slash + 1 ) : rest;
			candidate = normalize_key( std::move( candidate ) );

			if ( looks_like_agent_key( candidate ) )
			{
				return candidate;
			}

			const auto folder_slash = rest.find_last_of( "/\\" );
			if ( folder_slash != std::string::npos && folder_slash > 0 )
			{
				const auto folder_start = rest.find_last_of( "/\\", folder_slash - 1 );
				auto folder = rest.substr( folder_start == std::string::npos ? 0 : folder_start + 1, folder_slash - ( folder_start == std::string::npos ? 0 : folder_start + 1 ) );
				folder = normalize_key( std::move( folder ) );
				if ( looks_like_agent_key( folder ) )
				{
					return folder;
				}
			}
		}

		auto end = lowered.size( );
		while ( end > 0 && ( lowered[ end - 1 ] == '/' || lowered[ end - 1 ] == '\\' ) )
		{
			--end;
		}

		auto start = end;
		while ( start > 0 && lowered[ start - 1 ] != '/' && lowered[ start - 1 ] != '\\' )
		{
			--start;
		}

		return normalize_key( lowered.substr( start, end - start ) );
	}

	std::string read_player_model_path( const std::uintptr_t pawn )
	{
		std::vector<std::string> cands;
		std::unordered_set<std::string> seen;
		fill_model_path_candidates( pawn, cands, seen );
		if ( cands.empty( ) )
		{
			return {};
		}

		std::ranges::sort( cands, []( const std::string& a, const std::string& b )
		{
			return score_model_path_hint( to_lower_copy( a ) ) > score_model_path_hint( to_lower_copy( b ) );
		} );

		for ( const auto& cand : cands )
		{
			if ( path_is_plausible_agent_model( to_lower_copy( cand ) ) )
			{
				return cand;
			}
		}

		return {};
	}

	bool player_meshes::load_glb_file( const std::filesystem::path& path )
	{
		std::ifstream file{ path, std::ios::binary | std::ios::ate };
		if ( !file )
		{
			return false;
		}

		const auto size = file.tellg( );
		if ( size <= 0 )
		{
			return false;
		}

		std::vector<std::uint8_t> buffer( static_cast< std::size_t >( size ) );
		file.seekg( 0 );
		file.read( reinterpret_cast< char* >( buffer.data( ) ), size );

		cgltf_options options{};
		cgltf_data* data{};
		if ( cgltf_parse( &options, buffer.data( ), buffer.size( ), &data ) != cgltf_result_success )
		{
			return false;
		}

		const auto path_utf8 = path.string( );
		if ( cgltf_load_buffers( &options, data, path_utf8.c_str( ) ) != cgltf_result_success )
		{
			cgltf_free( data );
			return false;
		}

		asset asset_data{};
		asset_data.key = path.stem( ).string( );
		std::ranges::transform( asset_data.key, asset_data.key.begin( ), [ ]( const unsigned char c ) { return static_cast< char >( std::tolower( c ) ); } );

		skinned_part merged{};

		if ( data->skins_count == 0 )
		{
			cgltf_free( data );
			return false;
		}

		const cgltf_skin* primary_skin{};
		for ( cgltf_size ni = 0; ni < data->nodes_count; ++ni )
		{
			const auto& node = data->nodes[ ni ];
			if ( !node.mesh )
			{
				continue;
			}

			if ( node.skin )
			{
				if ( !primary_skin )
				{
					primary_skin = node.skin;
				}

				std::string mesh_name{};
				if ( node.name && node.name[ 0 ] != '\0' )
				{
					mesh_name = node.name;
				}
				else if ( node.mesh->name && node.mesh->name[ 0 ] != '\0' )
				{
					mesh_name = node.mesh->name;
				}

				if ( !detail::should_load_mesh_for_chams( mesh_name ) )
				{
					continue;
				}

				player_meshes::mesh_segment segment{};
				segment.node_index = static_cast< std::size_t >( ni );
				segment.node_name = std::move( mesh_name );
				segment.skinned = true;
				segment.skin_joint_count = static_cast< std::uint32_t >( node.skin->joints_count );
				segment.vertex_offset = merged.bind_positions.size( );
				segment.tri_index_offset = merged.indices.size( ) / 3;

				const auto& mesh = *node.mesh;
				for ( cgltf_size pi = 0; pi < mesh.primitives_count; ++pi )
				{
					detail::append_primitive( mesh.primitives[ pi ], *node.skin, data, merged );
				}

				detail::push_mesh_segment( merged, std::move( segment ) );
			}
		}

		if ( primary_skin && merged.inverse_bind.empty( ) )
		{
			detail::load_skin_data( *primary_skin, data, merged );
		}

		for ( cgltf_size ni = 0; ni < data->nodes_count; ++ni )
		{
			const auto& node = data->nodes[ ni ];
			if ( !node.mesh || node.skin || merged.inverse_bind.empty( ) )
			{
				continue;
			}

			const auto rigid_joint = detail::rigid_joint_for_node( node, ni );

			player_meshes::mesh_segment segment{};
			segment.node_index = static_cast< std::size_t >( ni );
			segment.node_name = node.name ? node.name : "";
			segment.skinned = false;
			segment.rigid_joint = rigid_joint;
			segment.vertex_offset = merged.bind_positions.size( );
			segment.tri_index_offset = merged.indices.size( ) / 3;

			const auto& mesh = *node.mesh;
			for ( cgltf_size pi = 0; pi < mesh.primitives_count; ++pi )
			{
				detail::append_rigid_primitive( mesh.primitives[ pi ], node, merged, rigid_joint );
			}

			detail::push_mesh_segment( merged, std::move( segment ) );
		}

		if ( !primary_skin )
		{
			cgltf_free( data );
			return false;
		}

		cgltf_free( data );

		if ( merged.bind_positions.empty( ) || merged.inverse_bind.empty( ) || merged.indices.size( ) < 3 )
		{
			return false;
		}

		detail::refine_joint_mapping_from_bind_geometry( merged );
		merged.indices_source = merged.indices;
		detail::filter_mesh_indices_by_detail( merged, settings::g_chams.mesh_detail );
		merged.vertex_segment_ids = detail::build_vertex_segment_ids( merged );

		asset_data.body = std::move( merged );
		const auto asset_key = asset_data.key;
		auto [ inserted_it, _ ] = this->m_assets.emplace( asset_key, std::move( asset_data ) );

		if ( g_mesh_gpu.ready( ) )
		{
			if ( auto* device = const_cast< ID3D11Device* >( g::render.device( ) ) )
			{
				auto& loaded_asset = inserted_it->second;
				const auto& body = loaded_asset.body;
				if ( !g_mesh_gpu.create_asset_buffers(
					device,
					body.bind_positions,
					body.joints,
					body.weights,
					body.game_bones,
					body.indices,
					body.vertex_segment_ids,
					loaded_asset.gpu ) )
				{
					loaded_asset.gpu = {};
				}
			}
		}

		return true;
	}

	bool player_meshes::initialize( )
	{
		this->shutdown( );

		if ( auto* device = const_cast< ID3D11Device* >( g::render.device( ) ) )
		{
			g_mesh_gpu.initialize( device, g::render.context( ) );
		}

		std::unordered_set<std::string> seen{};
		std::size_t loaded{ 0 };

		try
		{
			for ( const auto& root : detail::mesh_roots( ) )
			{
				if ( !std::filesystem::is_directory( root ) )
				{
					continue;
				}

				for ( const auto& entry : std::filesystem::recursive_directory_iterator(
					root,
					std::filesystem::directory_options::skip_permission_denied ) )
				{
					if ( !entry.is_regular_file( ) || entry.path( ).extension( ) != ".glb" )
					{
						continue;
					}

					const auto stem = entry.path( ).stem( ).string( );
					if ( stem.starts_with( "weapon_" ) || stem == "chicken" || stem == "hostage" || stem == "defuser" )
					{
						continue;
					}

					if ( !seen.insert( stem ).second )
					{
						continue;
					}

					try
					{
						if ( this->load_glb_file( entry.path( ) ) )
						{
							++loaded;
						}
					}
					catch ( ... )
					{
					}
				}
			}
		}
		catch ( ... )
		{
		}

		this->m_ready = loaded > 0;
		this->m_applied_mesh_detail = settings::g_chams.mesh_detail;
		return this->m_ready;
	}

	void player_meshes::shutdown( )
	{
		g_mesh_gpu.shutdown( );
		this->m_assets.clear( );
		this->m_segment_tris_drawn.clear( );
		this->m_last_draw_stats = {};
		this->m_debug_model_overlay_lines.clear( );
		this->m_debug_log_pawn = {};
		this->m_debug_log_time = 0.0f;
		this->m_ready = false;
	}

	const player_meshes::asset* player_meshes::find_exact( const std::string_view model_key ) const
	{
		if ( model_key.empty( ) )
		{
			return nullptr;
		}

		std::string key{ model_key };
		std::ranges::transform( key, key.begin( ), [ ]( const unsigned char c ) { return static_cast< char >( std::tolower( c ) ); } );

		if ( const auto it = this->m_assets.find( key ); it != this->m_assets.end( ) )
		{
			return &it->second;
		}

		auto base = key;
		while ( true )
		{
			const auto variant = base.find( "_variant" );
			if ( variant == std::string::npos )
			{
				break;
			}

			base.resize( variant );
			if ( const auto it = this->m_assets.find( base ); it != this->m_assets.end( ) )
			{
				return &it->second;
			}
		}

		return nullptr;
	}

	const player_meshes::asset* player_meshes::resolve_asset( const collector::player& player ) const
	{
		std::vector<std::string> path_candidates;
		path_candidates.reserve( 16 );
		std::unordered_set<std::string> seen_lower;
		fill_model_path_candidates( player.pawn, path_candidates, seen_lower );

		if ( !player.model_name.empty( ) )
		{
			const auto lo = to_lower_copy( player.model_name );
			if ( seen_lower.insert( lo ).second )
			{
				path_candidates.push_back( player.model_name );
			}
		}

		if ( !path_candidates.empty( ) )
		{
			std::ranges::sort( path_candidates, []( const std::string& a, const std::string& b )
			{
				return score_model_path_hint( to_lower_copy( a ) ) > score_model_path_hint( to_lower_copy( b ) );
			} );
		}

		const auto team_for_asset_path = player.team;

		const auto try_resolve_one_path = [ this, team_for_asset_path ]( const std::string& path ) -> const player_meshes::asset*
		{
			if ( path.empty( ) )
			{
				return nullptr;
			}

			std::string path_lower = path;
			std::ranges::transform( path_lower, path_lower.begin( ), [ ]( const unsigned char c )
			{
				return static_cast< char >( std::tolower( c ) );
			} );

			if ( !path_is_plausible_agent_model( path_lower ) )
			{
				return nullptr;
			}

			const auto key = player_meshes::model_key_from_path( path );
			if ( !key.empty( ) )
			{
				if ( const auto* asset = this->find_exact( key ) )
				{
					return asset;
				}

				if ( key.starts_with( "ct_" ) )
				{
					const auto alt = std::string{ "ctm_" }.append( key.substr( 3 ) );
					if ( const auto* asset = this->find_exact( alt ) )
					{
						return asset;
					}
				}
			}

			if ( const auto* asset = match_asset_key_in_path( this->m_assets, path_lower, team_for_asset_path ) )
			{
				return asset;
			}

			return try_find_asset_by_path_tokens( *this, path_lower );
		};

		for ( const auto& path : path_candidates )
		{
			if ( const auto* asset = try_resolve_one_path( path ) )
			{
				return asset;
			}
		}

		return nullptr;
	}

	void player_meshes::ensure_gpu_pipeline( )
	{
		if ( g_mesh_gpu.ready( ) )
		{
			return;
		}

		auto* device = const_cast< ID3D11Device* >( g::render.device( ) );
		auto* context = g::render.context( );
		if ( !device || !context )
		{
			return;
		}

		if ( !g_mesh_gpu.initialize( device, context ) )
		{
			return;
		}

		for ( auto& [ key, asset ] : this->m_assets )
		{
			( void )key;
			const auto& body = asset.body;
			if ( body.bind_positions.empty( ) || body.indices.empty( ) || body.game_bones.empty( ) )
			{
				continue;
			}

			if ( body.vertex_segment_ids.empty( ) )
			{
				asset.body.vertex_segment_ids = detail::build_vertex_segment_ids( body );
			}

			asset.gpu = {};

			if ( !g_mesh_gpu.create_asset_buffers(
				device,
				body.bind_positions,
				body.joints,
				body.weights,
				body.game_bones,
				body.indices,
				asset.body.vertex_segment_ids,
				asset.gpu ) )
			{
				asset.gpu = {};
			}
		}
	}

	void player_meshes::apply_mesh_detail( )
	{
		const auto detail = settings::g_chams.mesh_detail;
		if ( this->m_applied_mesh_detail == detail )
		{
			return;
		}

		this->m_applied_mesh_detail = detail;

		auto* device = const_cast< ID3D11Device* >( g::render.device( ) );

		for ( auto& [ _, asset ] : this->m_assets )
		{
			auto& body = asset.body;
			if ( body.indices_source.empty( ) )
			{
				continue;
			}

			body.indices = body.indices_source;
			detail::filter_mesh_indices_by_detail( body, detail );
			body.vertex_segment_ids = detail::build_vertex_segment_ids( body );

			asset.gpu = {};

			if ( !device || !g_mesh_gpu.ready( ) )
			{
				continue;
			}

			if ( body.bind_positions.empty( ) || body.indices.empty( ) || body.game_bones.empty( ) )
			{
				continue;
			}

			if ( !g_mesh_gpu.create_asset_buffers(
				device,
				body.bind_positions,
				body.joints,
				body.weights,
				body.game_bones,
				body.indices,
				body.vertex_segment_ids,
				asset.gpu ) )
			{
				asset.gpu = {};
			}
		}
	}

	void player_meshes::ensure_ready( ) const
	{
		if ( this->m_ready )
		{
			const_cast< player_meshes* >( this )->ensure_gpu_pipeline( );
			return;
		}

		static std::once_flag init_once{};
		std::call_once( init_once, [ this ]( )
		{
			const_cast< player_meshes* >( this )->initialize( );
			const_cast< player_meshes* >( this )->ensure_gpu_pipeline( );
		} );
	}

	void player_meshes::begin_frame( ) const
	{
		if ( this->m_applied_mesh_detail != settings::g_chams.mesh_detail )
		{
			const_cast< player_meshes* >( this )->apply_mesh_detail( );
		}

		g_mesh_gpu.begin_frame( );
		this->m_frame_eye = systems::visibility_eye_position( );
		this->m_chams_pass_active = false;

		this->m_pending_tris.clear( );
		this->m_batch_tris.clear( );
		this->m_skinned_verts.clear( );
		this->m_screen_verts.clear( );
		this->m_vert_flags.clear( );
		this->m_segment_visible.clear( );
		this->m_triangle_visible.clear( );
	}

	void player_meshes::sync_chams_snapshot( ) const
	{
		( void )g::memory.read<math::matrix4x4>( g::offsets.view_matrix );
		this->m_chams_view = g::memory.read<math::matrix4x4>( g::offsets.view_matrix );
		systems::g_view.set_frame_matrix( this->m_chams_view );

		if ( g::offsets.view_render )
		{
			const auto view_render = g::memory.read<std::uintptr_t>( g::offsets.view_render );
			if ( view_render )
			{
				const auto view_setup = view_render + 0x10;
				this->m_chams_origin = g::memory.read<math::vector3>( view_setup + 0x0 );
			}
		}

		this->m_frame_eye = systems::visibility_eye_position( );
	}

	void player_meshes::begin_chams_pass( ) const
	{
		this->m_chams_pass_active = true;
		this->m_debug_model_overlay_lines.clear( );

		systems::g_view.update( );

		if ( g_mesh_gpu.ready( ) )
		{
			g_mesh_gpu.begin_pass( );
		}
	}

	void player_meshes::end_chams_pass( ) const
	{
		if ( !this->m_chams_pass_active )
		{
			return;
		}

		if ( g_mesh_gpu.ready( ) && g_mesh_gpu.pass_active( ) )
		{
			g_mesh_gpu.end_pass( );
		}

		this->m_chams_pass_active = false;
	}

	bool player_meshes::draw_chams(
		zdraw::draw_list& draw_list,
		const collector::player& player,
		const settings::chams& cfg,
		const bool is_visible ) const
	{
		this->ensure_ready( );

		const auto game_scene_node = g::memory.read<std::uintptr_t>( player.pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) );
		if ( !game_scene_node )
		{
			return false;
		}

		auto bone_cache = g::memory.read<std::uintptr_t>( game_scene_node + SCHEMA( "CSkeletonInstance", "m_modelState"_hash ) + 0x80 );
		if ( !bone_cache )
		{
			bone_cache = g::memory.read<std::uintptr_t>( game_scene_node + 0x1E0 );
		}

		if ( !bone_cache )
		{
			return false;
		}

		const auto* asset = this->resolve_asset( player );
		if ( !asset )
		{
			if ( cfg.debug_model_overlay )
			{
				std::string line{};
				line.reserve( 160 );

				if ( !player.display_name.empty( ) )
				{
					line.append( player.display_name );
				}
				else
				{
					line.append( "?" );
				}

				line.append( " | NO MATCH | " );

				constexpr std::size_t k_max_path = 96;
				const auto& path = player.model_name;
				if ( path.empty( ) )
				{
					line.append( "(no model path)" );
				}
				else if ( path.size( ) <= k_max_path )
				{
					line.append( path );
				}
				else
				{
					line.append( path.data( ), k_max_path - 3 );
					line.append( "..." );
				}

				this->m_debug_model_overlay_lines.push_back( std::move( line ) );
			}

			return false;
		}

		this->sync_chams_snapshot( );

		const auto draw_bones = systems::g_bones.get( bone_cache );
		if ( !this->m_ready || !draw_bones.is_valid( ) )
		{
			return false;
		}

		const auto fresh_bounds = systems::g_bounds.get( draw_bones );
		if ( !detail::bounds_on_screen( fresh_bounds ) )
		{
			return false;
		}

		const auto draw_distance = ( player.origin - this->m_chams_origin ).length( );
		if ( draw_distance > k_chams_draw_distance )
		{
			return false;
		}

		const auto hitboxes = player.hitboxes.count > 0
			? player.hitboxes
			: systems::g_hitboxes.query( game_scene_node );

		const auto drawn = this->draw_asset( draw_list, *asset, draw_bones, player, hitboxes, cfg, is_visible, fresh_bounds );

		if ( cfg.debug_model_overlay && drawn > 0 )
		{
			std::string line{};
			line.reserve( 192 );

			if ( !player.display_name.empty( ) )
			{
				line.append( player.display_name );
			}
			else
			{
				line.append( "?" );
			}

			line.append( " | glb:" );
			line.append( asset->key );
			line.append( " | " );

			constexpr std::size_t k_max_path = 96;
			const auto& path = player.model_name;
			if ( path.size( ) <= k_max_path )
			{
				line.append( path );
			}
			else
			{
				line.append( path.data( ), k_max_path - 3 );
				line.append( "..." );
			}

			this->m_debug_model_overlay_lines.push_back( std::move( line ) );
		}

		return drawn > 0;
	}

	void player_meshes::draw_model_debug_overlay( zdraw::draw_list& draw_list, const settings::chams& cfg ) const
	{
		if ( !cfg.debug_model_overlay )
		{
			return;
		}

		const auto [ dw, dh ] = zdraw::get_display_size( );
		( void )dh;

		auto* const font = zdraw::get_default_font( );
		const auto color = zdraw::rgba{ 255, 255, 255, 230 };
		constexpr float pad = 8.0f;
		float y = pad;

		const auto* const backend = cfg.mesh_render == settings::chams::mesh_render_type::gpu ? "GPU" : "CPU (slow)";
		const auto header = std::format( "render {:.0f} fps  |  {}  |  detail {:.2f}", zdraw::get_framerate( ), backend, cfg.mesh_detail );
		{
			const auto [ tw, th ] = zdraw::measure_text( header, font );
			const float x = static_cast< float >( dw ) - pad - tw;
			draw_list.add_text( x, y, header, font, color );
			y += th + 2.0f;
		}

		for ( const auto& line : this->m_debug_model_overlay_lines )
		{
			const auto [ tw, th ] = zdraw::measure_text( line, font );
			const float x = static_cast< float >( dw ) - pad - tw;
			draw_list.add_text( x, y, line, font, color );
			y += th + 2.0f;
		}
	}

	void player_meshes::draw_debug_overlay(
		zdraw::draw_list& draw_list,
		const asset& asset_data,
		const bones::data& bones,
		const settings::chams& cfg ) const
	{
		( void )cfg;

		const auto& part = asset_data.body;
		if ( part.segments.empty( ) )
		{
			return;
		}

		const auto segment_color = [ ]( const std::size_t tris_drawn, const std::size_t tris_total ) -> zdraw::rgba
		{
			if ( tris_total == 0 )
			{
				return zdraw::rgba{ 128, 128, 128, 200 };
			}

			const auto ratio = static_cast< float >( tris_drawn ) / static_cast< float >( tris_total );
			if ( ratio >= 0.80f )
			{
				return zdraw::rgba{ 80, 220, 100, 220 };
			}

			if ( ratio <= 0.10f )
			{
				return zdraw::rgba{ 240, 70, 70, 230 };
			}

			return zdraw::rgba{ 230, 200, 60, 220 };
		};

		constexpr float k_marker_half = 5.0f;

		const auto segment_count = std::min( part.segments.size( ), this->m_segment_tris_drawn.size( ) );
		for ( std::size_t si = 0; si < segment_count; ++si )
		{
			const auto& segment = part.segments[ si ];
			if ( segment.vertex_count == 0 )
			{
				continue;
			}

			const auto bone_id = detail::segment_game_bone( segment );
			if ( bone_id >= bones.bones.size( ) )
			{
				continue;
			}

			const auto world = bones.bones[ bone_id ].position;
			const auto screen = systems::g_view.project( world );
			if ( !systems::g_view.projection_valid( screen ) )
			{
				continue;
			}

			const auto tris_drawn = si < this->m_segment_tris_drawn.size( ) ? this->m_segment_tris_drawn[ si ] : 0;
			const auto color = segment_color( tris_drawn, segment.triangle_count );

			draw_list.add_rect(
				screen.x - k_marker_half,
				screen.y - k_marker_half,
				k_marker_half * 2.0f,
				k_marker_half * 2.0f,
				color,
				1.5f
			);
		}
	}

	void player_meshes::prepare_chams_visibility(
		const skinned_part& part,
		const bones::data& bones,
		const hitboxes::set& hitboxes,
		const settings::chams& cfg,
		const bool global_visible,
		const float draw_distance ) const
	{
		if ( !detail::uses_mesh_visibility( cfg ) )
		{
			return;
		}

		detail::build_joint_palette( part, bones, this->m_palette, this->m_anim_global, this->m_resolved );

		( void )global_visible;
		( void )draw_distance;

		( void )part;
		( void )bones;
		( void )hitboxes;
	}

	std::size_t player_meshes::draw_asset_gpu(
		const asset& asset_data,
		const bones::data& bones,
		const collector::player& player,
		const hitboxes::set& hitboxes,
		const settings::chams& cfg,
		const bool is_visible ) const
	{
		const auto& part = asset_data.body;
		const auto joint_count = part.inverse_bind.size( );

		if ( joint_count == 0 || part.indices.size( ) < 3 || !asset_data.gpu.vertex_buffer )
		{
			return 0;
		}

		const auto root_pos = bones.bones[ 0 ].position;
		const auto& eye_pos = this->m_frame_eye;
		const auto sort_depth = ( root_pos - eye_pos ).length_sqr( );

		const auto vis_color = cfg.visible_color.a ? cfg.visible_color : zdraw::rgba{ 0, 220, 80, 255 };
		const auto occ_color = cfg.occluded_color.a ? cfg.occluded_color : zdraw::rgba{ 220, 50, 50, 255 };

		const auto gpu_visibility = settings::chams::visibility_type::global;

		if ( this->m_chams_pass_active )
		{
			g_mesh_gpu.draw_immediate(
				asset_data.gpu,
				this->m_palette,
				this->m_segment_visible,
				this->m_triangle_visible,
				gpu_visibility,
				vis_color,
				occ_color,
				is_visible,
				this->m_chams_view,
				cfg.wireframe,
				cfg.wireframe_density
			);
		}
		else
		{
			g_mesh_gpu.queue_draw(
				asset_data.gpu,
				this->m_palette,
				this->m_segment_visible,
				this->m_triangle_visible,
				gpu_visibility,
				vis_color,
				occ_color,
				is_visible,
				sort_depth
			);
		}

		return asset_data.gpu.index_count / 3;
	}

	std::size_t player_meshes::draw_asset(
		zdraw::draw_list& draw_list,
		const asset& asset_data,
		const bones::data& bones,
		const collector::player& player,
		const hitboxes::set& hitboxes,
		const settings::chams& cfg,
		const bool is_visible,
		const bounds::data& ) const
	{
		const auto gpu_ok = g_mesh_gpu.ready( ) && asset_data.gpu.vertex_buffer;
		const auto want_gpu = cfg.mesh_render != settings::chams::mesh_render_type::cpu && gpu_ok;
		const auto want_cpu = cfg.mesh_render != settings::chams::mesh_render_type::gpu
			|| !gpu_ok
			|| ( cfg.wireframe && !gpu_ok );

		const auto& part = asset_data.body;
		const auto joint_count = part.inverse_bind.size( );
		if ( joint_count == 0 || part.indices.size( ) < 3 )
		{
			return 0;
		}

		const auto local_vis = detail::uses_mesh_visibility( cfg );
		const auto draw_distance = ( player.origin - this->m_chams_origin ).length( );

		if ( local_vis )
		{
			this->prepare_chams_visibility( part, bones, hitboxes, cfg, is_visible, draw_distance );
		}
		else
		{
			detail::build_joint_palette( part, bones, this->m_palette, this->m_anim_global, this->m_resolved );
		}

		std::size_t tris_drawn{};
		if ( want_gpu )
		{
			tris_drawn += this->draw_asset_gpu( asset_data, bones, player, hitboxes, cfg, is_visible );

			if ( !this->m_chams_pass_active )
			{
				g_mesh_gpu.flush( this->m_chams_view );
			}
		}

		if ( want_cpu )
		{
			tris_drawn += this->draw_asset_cpu( draw_list, asset_data, bones, player, hitboxes, cfg, is_visible );
		}

		return tris_drawn;
	}

	std::size_t player_meshes::draw_asset_cpu(
		zdraw::draw_list& draw_list,
		const asset& asset_data,
		const bones::data& bones,
		const collector::player& player,
		const hitboxes::set& hitboxes,
		const settings::chams& cfg,
		const bool is_visible ) const
	{
		const auto& part = asset_data.body;
		const auto joint_count = part.inverse_bind.size( );

		this->m_pending_tris.clear( );
		this->m_batch_tris.clear( );
		this->m_screen_verts.clear( );
		this->m_vert_flags.clear( );

		if ( joint_count == 0 || part.indices.size( ) < 3 )
		{
			return 0;
		}

		const auto local_vis = detail::uses_mesh_visibility( cfg );
		const auto& root_pos = bones.bones[ 0 ].position;
		const auto& eye_pos = this->m_frame_eye;

		const auto vis_color = cfg.visible_color.a ? cfg.visible_color : zdraw::rgba{ 0, 220, 80, 255 };
		const auto occ_color = cfg.occluded_color.a ? cfg.occluded_color : zdraw::rgba{ 220, 50, 50, 255 };
		const auto fill_color = is_visible ? vis_color : occ_color;

		const auto total_tris = part.indices.size( ) / 3;

		// === PASS 1: Skin vertices, validate, and project to screen ===
		const auto vertex_count = part.bind_positions.size( );
		const auto reuse_skinned = false;

		if ( !reuse_skinned )
		{
			this->m_skinned_verts.resize( vertex_count );
		}

		this->m_screen_verts.resize( vertex_count );
		this->m_vert_flags.resize( vertex_count );

		constexpr std::uint8_t k_vert_valid = 1;
		constexpr std::uint8_t k_vert_on_screen = 2;

		const auto palette_data = this->m_palette.data( );
		const auto palette_size = this->m_palette.size( );

		auto* skinned_data = this->m_skinned_verts.data( );
		auto* screen_data = this->m_screen_verts.data( );
		auto* flags_data = this->m_vert_flags.data( );

		for ( std::size_t vi = 0; vi < vertex_count; ++vi )
		{
			if ( !reuse_skinned )
			{
				const auto& local = part.bind_positions[ vi ];
				const auto& jp = part.joints[ vi ];
				const auto& w = part.weights[ vi ];

				math::vector3 world{};
				float total = 0.0f;

				#define SKIN_WEIGHT(K) \
					if ( w[ K ] > k_min_weight ) { \
						const auto joint = static_cast< std::size_t >( jp[ K ] ); \
						if ( joint < palette_size ) { \
							world += detail::transform_point( palette_data[ joint ], local ) * w[ K ]; \
							total += w[ K ]; \
						} \
					}

				SKIN_WEIGHT( 0 )
				SKIN_WEIGHT( 1 )
				SKIN_WEIGHT( 2 )
				SKIN_WEIGHT( 3 )

				#undef SKIN_WEIGHT

				if ( total > k_min_weight ) {
					const auto inv = 1.0f / total;
					world.x *= inv; world.y *= inv; world.z *= inv;
				} else if ( palette_size > 0 ) {
					world = detail::transform_point( palette_data[ 0 ], local );
				}

				skinned_data[ vi ] = world;
			}
		}

		const auto& vm = this->m_chams_view;
		const auto [ disp_w, disp_h ] = zdraw::get_display_size( );
		const auto half_w = disp_w * 0.5f;
		const auto half_h = disp_h * 0.5f;
		const auto vm_valid = vm[ 3 ][ 3 ] != 0.0f;

		for ( std::size_t vi = 0; vi < vertex_count; ++vi )
		{
			const auto& world = skinned_data[ vi ];

			std::uint8_t flags = 0;
			if ( vm_valid )
			{
				const auto proj_w = vm[ 3 ][ 0 ] * world.x + vm[ 3 ][ 1 ] * world.y + vm[ 3 ][ 2 ] * world.z + vm[ 3 ][ 3 ];
				if ( proj_w >= 0.01f )
				{
					flags = k_vert_valid;
					const auto inv_w = 1.0f / proj_w;
					const auto proj_x = vm[ 0 ][ 0 ] * world.x + vm[ 0 ][ 1 ] * world.y + vm[ 0 ][ 2 ] * world.z + vm[ 0 ][ 3 ];
					const auto proj_y = vm[ 1 ][ 0 ] * world.x + vm[ 1 ][ 1 ] * world.y + vm[ 1 ][ 2 ] * world.z + vm[ 1 ][ 3 ];
					const auto sx = half_w * ( 1.0f + proj_x * inv_w );
					const auto sy = half_h * ( 1.0f - proj_y * inv_w );
					screen_data[ vi ] = { sx, sy };
					if ( sx >= -100.0f && sx <= disp_w + 100.0f && sy >= -100.0f && sy <= disp_h + 100.0f ) {
						flags |= k_vert_on_screen;
					}
				}
			}
			flags_data[ vi ] = flags;
		}

		// === PASS 2: Process triangles with cached data ===
		const auto need_sort = false;
		const auto use_batch = !cfg.wireframe;

		if ( need_sort ) {
			this->m_pending_tris.clear( );
			this->m_pending_tris.reserve( total_tris );
		} else if ( use_batch ) {
			this->m_batch_tris.clear( );
			this->m_batch_tris.reserve( total_tris );
		}

		std::size_t segment_cursor{};
		std::size_t tris_drawn{};

		for ( std::size_t ti = 0; ti < total_tris; ++ti )
		{
			while ( segment_cursor + 1 < part.segments.size( )
				&& ti >= part.segments[ segment_cursor ].tri_index_offset + part.segments[ segment_cursor ].triangle_count )
			{
				++segment_cursor;
			}

			const auto i0 = part.indices[ ti * 3 ];
			const auto i1 = part.indices[ ti * 3 + 1 ];
			const auto i2 = part.indices[ ti * 3 + 2 ];

			if ( i0 >= vertex_count || i1 >= vertex_count || i2 >= vertex_count )
			{
				continue;
			}

			// Check all 3 verts are valid (already validated in pass 1)
			const auto f0 = flags_data[ i0 ];
			const auto f1 = flags_data[ i1 ];
			const auto f2 = flags_data[ i2 ];

			// Process triangle if any vertex is valid (in front of camera)
			// Don't cull based on screen bounds - let renderer handle clipping
			const auto any_valid = ( f0 | f1 | f2 ) & k_vert_valid;
			if ( !any_valid ) { continue; }

			// Use pre-projected screen coords
			const auto& s0 = screen_data[ i0 ];
			const auto& s1 = screen_data[ i1 ];
			const auto& s2 = screen_data[ i2 ];

			const auto v0_ok = ( f0 & k_vert_valid ) != 0;
			const auto v1_ok = ( f1 & k_vert_valid ) != 0;
			const auto v2_ok = ( f2 & k_vert_valid ) != 0;

			// Pick valid screen coords for each vertex (fallback if projection failed)
			const auto ps0 = v0_ok ? s0 : ( v1_ok ? s1 : s2 );
			const auto ps1 = v1_ok ? s1 : ( v2_ok ? s2 : s0 );
			const auto ps2 = v2_ok ? s2 : ( v0_ok ? s0 : s1 );

			// Get world positions for this triangle
			const auto& w0 = skinned_data[ i0 ];
			const auto& w1 = skinned_data[ i1 ];
			const auto& w2 = skinned_data[ i2 ];

			const auto tri_color = fill_color;

			if ( need_sort )
			{
				// Depth for xray sorting
				const auto cx = ( w0.x + w1.x + w2.x ) / 3.0f - eye_pos.x;
				const auto cy = ( w0.y + w1.y + w2.y ) / 3.0f - eye_pos.y;
				const auto cz = ( w0.z + w1.z + w2.z ) / 3.0f - eye_pos.z;

				this->m_pending_tris.push_back( pending_tri{
					.sx0 = ps0.x, .sy0 = ps0.y,
					.sx1 = ps1.x, .sy1 = ps1.y,
					.sx2 = ps2.x, .sy2 = ps2.y,
					.color = tri_color,
					.depth = cx * cx + cy * cy + cz * cz,
				} );
			}
			else if ( cfg.wireframe )
			{
				if ( !detail::wireframe_tri_passes( ti, cfg.wireframe_density ) )
				{
					continue;
				}

				draw_list.add_line( ps0.x, ps0.y, ps1.x, ps1.y, tri_color, 1.0f );
				draw_list.add_line( ps1.x, ps1.y, ps2.x, ps2.y, tri_color, 1.0f );
				draw_list.add_line( ps2.x, ps2.y, ps0.x, ps0.y, tri_color, 1.0f );
			}
			else
			{
				// Collect for batch rendering
				this->m_batch_tris.push_back( zdraw::draw_list::batch_triangle{
					.x0 = ps0.x, .y0 = ps0.y,
					.x1 = ps1.x, .y1 = ps1.y,
					.x2 = ps2.x, .y2 = ps2.y,
					.color = tri_color,
				} );
			}

			++tris_drawn;
		}

		// Batch draw all collected triangles
		if ( need_sort && !this->m_pending_tris.empty( ) )
		{
			detail::sort_tris_by_depth( this->m_pending_tris );

			// Convert sorted pending_tris to batch format - use resize + direct copy
			const auto count = this->m_pending_tris.size( );
			this->m_batch_tris.resize( count );
			auto* dst = this->m_batch_tris.data( );
			const auto* src = this->m_pending_tris.data( );
			for ( std::size_t i = 0; i < count; ++i )
			{
				dst[ i ].x0 = src[ i ].sx0;
				dst[ i ].y0 = src[ i ].sy0;
				dst[ i ].x1 = src[ i ].sx1;
				dst[ i ].y1 = src[ i ].sy1;
				dst[ i ].x2 = src[ i ].sx2;
				dst[ i ].y2 = src[ i ].sy2;
				dst[ i ].color = src[ i ].color;
			}
			draw_list.add_triangles_batch( this->m_batch_tris );
		}
		else if ( use_batch && !this->m_batch_tris.empty( ) )
		{
			draw_list.add_triangles_batch( this->m_batch_tris );
		}

		return tris_drawn;
	}

} // namespace systems

#pragma once

namespace systems {

	class convars
	{
	public:
		[[nodiscard]] std::uintptr_t find( std::uint32_t name_hash );

		template<typename T>
		[[nodiscard]] T get( std::uintptr_t cvar_ptr );
	};

	class schemas
	{
	public:
		[[nodiscard]] std::int32_t lookup( const char* class_name, std::uint32_t field_hash );

	private:
		struct cached_entry
		{
			std::uint32_t field_hash;
			std::int32_t offset;
		};

		[[nodiscard]] std::uintptr_t find_class_binding( const char* class_name );
		[[nodiscard]] std::uint32_t murmur2( const char* str );
		[[nodiscard]] std::uint8_t bucket_index( std::uint32_t hash );

		std::uintptr_t m_schema_system{};
		std::uintptr_t m_client_scope{};
	};

	class entities
	{
	public:
		enum class type : std::uint8_t
		{
			unknown,
			player
		};

		struct cached
		{
			std::uintptr_t ptr{};
			std::uint32_t schema_hash{};
			std::int16_t index{};
			type type{ type::unknown };
		};

		void refresh( );

		[[nodiscard]] std::uintptr_t lookup( std::uint32_t handle ) const;
		[[nodiscard]] std::vector<cached> all( ) const;

	private:

		[[nodiscard]] std::uintptr_t get_entity_list( ) const;
		[[nodiscard]] std::uintptr_t get_by_index( std::uintptr_t entity_list, std::int32_t index ) const;
		[[nodiscard]] std::uint32_t get_schema_hash( std::uintptr_t entity ) const;
		[[nodiscard]] type classify( std::uint32_t schema_hash ) const;

		std::vector<cached> m_entities{};
		mutable std::shared_mutex m_mutex{};
	};

	class local
	{
	public:
		void update( );

		[[nodiscard]] std::uintptr_t controller( ) const { return this->m_controller.load( ); }
		[[nodiscard]] std::uintptr_t pawn( ) const { return this->m_pawn.load( ); }
		[[nodiscard]] bool team_mode( ) const { return this->m_team_mode.load( ); }

		[[nodiscard]] std::int32_t team( ) const { return this->m_team.load( ); }
		[[nodiscard]] std::int32_t view_team( ) const { return this->m_view_team.load( ); }
		[[nodiscard]] bool valid( ) const { return this->m_pawn.load( ) != 0 || this->m_observer_pawn.load( ) != 0; }
		[[nodiscard]] bool alive( ) const { return this->m_alive.load( ); }
		[[nodiscard]] std::uintptr_t view_pawn( ) const { return this->m_alive.load( ) ? this->m_pawn.load( ) : this->m_observer_pawn.load( ); }

		[[nodiscard]] bool is_enemy( std::int32_t other_team ) const
		{
			if ( !this->m_team_mode.load( ) )
			{
				return true;
			}

			return this->m_view_team.load( ) != other_team;
		}

	private:
		void reset( );

		std::atomic<std::uintptr_t> m_controller{};
		std::atomic<std::uintptr_t> m_pawn{};
		std::atomic<std::uintptr_t> m_observer_pawn{};
		std::atomic<std::int32_t> m_team{};
		std::atomic<std::int32_t> m_view_team{};
		std::atomic<bool> m_alive{};
		std::atomic<bool> m_team_mode{ true };
	};

	class view
	{
	public:
		void update( );
		void refresh_matrix( );

		// Overlay render: use the same view-projection matrix read from the game as chams (avoids drift vs g_view lag).
		void set_frame_matrix( const math::matrix4x4& m ) noexcept { this->m_matrix = m; }

		[[nodiscard]] math::vector2 project( const math::vector3& world_pos );
		[[nodiscard]] bool projection_valid( const math::vector2& screen_pos ) { return screen_pos.x != this->k_invalid && screen_pos.y != this->k_invalid; }
		[[nodiscard]] bool has_camera( ) const { return this->m_fov != this->k_invalid; }
		[[nodiscard]] math::vector3 origin( ) const { return this->m_origin; }
		[[nodiscard]] math::vector3 angles( ) const { return this->m_angles; }
		[[nodiscard]] float fov( ) const { return this->m_fov; }
		[[nodiscard]] const math::matrix4x4& matrix( ) const { return this->m_matrix; }

	private:
		void refresh_view_setup( );

		static constexpr auto k_invalid{ 0xdead };

		math::matrix4x4 m_matrix{};
		math::vector3 m_origin{};
		math::vector3 m_angles{};
		math::vector3 m_live_angles{};
		float m_fov{ 0.0f };
	};

	class bones
	{
	public:
		static constexpr std::size_t k_max_bones{ 128 };

		struct data
		{
			struct bone
			{
				math::vector3 position{};
				math::quaternion rotation{};
			};

			std::array<bone, k_max_bones> bones{};

			[[nodiscard]] bool is_valid( ) const;
			[[nodiscard]] math::vector3 get_position( std::uint32_t id ) const;
			[[nodiscard]] math::matrix3x4 get_matrix( std::uint32_t id ) const;
		};

		[[nodiscard]] data get( std::uintptr_t bone_array ) const;
	};

	class bounds
	{
	public:
		struct data
		{
			math::vector2 min{};
			math::vector2 max{};

			[[nodiscard]] bool is_valid( ) const;
			[[nodiscard]] float width( ) const { return this->max.x - this->min.x; }
			[[nodiscard]] float height( ) const { return this->max.y - this->min.y; }
		};

		[[nodiscard]] data get( const bones::data& bone_data ) const;
	};

	class hitboxes
	{
	public:
		struct entry
		{
			int index{ -1 };
			int bone{ -1 };
			math::vector3 mins{};
			math::vector3 maxs{};
			float radius{};
		};

		struct set
		{
			std::array<entry, 20> entries{};
			int count{};

			[[nodiscard]] const entry* begin( ) const { return this->entries.data( ); }
			[[nodiscard]] const entry* end( ) const { return this->entries.data( ) + this->count; }
		};

		struct world_capsule
		{
			math::vector3 cap_a{};
			math::vector3 cap_b{};
			math::vector3 center{};
			float radius{};
		};

		[[nodiscard]] set query( std::uintptr_t game_scene_node ) const;
		[[nodiscard]] static std::optional<world_capsule> to_world_capsule( const bones::data& bones, const entry& hb, float radius_scale = 1.0f ) noexcept;
	};

	class collector
	{
	public:
		struct player
		{
			std::uintptr_t pawn{};
			std::uint32_t pawn_handle{};
			std::uintptr_t game_scene_node{};
			std::uintptr_t bone_cache{};
			math::vector3 origin{};
			std::string display_name{};
			std::int32_t team{};
			bool is_visible{};
			std::string model_name{};
			hitboxes::set hitboxes{};
		};

		void run( );

		[[nodiscard]] std::vector<player> players( ) const;

	private:
		void collect_players( const std::vector<entities::cached>& raw );

		std::vector<player> m_players{};
		mutable std::shared_mutex m_mutex{};
	};

	[[nodiscard]] math::vector3 visibility_eye_position( );
	[[nodiscard]] bool visibility_point_clear( const math::vector3& eye, const math::vector3& target );
	[[nodiscard]] bool visibility_check_player( const collector::player& player, const bones::data& bones );

	class bvh
	{
	public:
		struct surface_info
		{
			float penetration{};
			std::uint16_t surface_type{};
			std::uint8_t global_index{ 255 };
		};

		struct global_surface_entry
		{
			float unk_00{};
			float unk_04{};
			float penetration_mod{};
			float unk_0C{};
			float unk_10{};
			std::uint16_t surface_type{};
			std::uint16_t pad{};
			std::uint8_t pad2[ 8 ]{};
		};

		struct triangle
		{
			math::vector3 v0{};
			math::vector3 v1{};
			math::vector3 v2{};
			surface_info surface{};
		};

		struct trace_result
		{
			bool hit{};
			float fraction{};
			float distance{};
			math::vector3 end_pos{};
			math::vector3 normal{};
			surface_info surface{};
			std::int32_t triangle_index{ -1 };
		};

		void parse( );
		void clear( );

		[[nodiscard]] trace_result trace_ray( const math::vector3& start, const math::vector3& end, std::int32_t exclude_tri = -1 ) const;

		[[nodiscard]] const std::vector<triangle>& triangles( ) const;
		[[nodiscard]] std::size_t count( ) const;
		[[nodiscard]] bool valid( ) const;

	private:
		struct aabb
		{
			float mins[ 3 ]{ 1e12f, 1e12f, 1e12f };
			float maxs[ 3 ]{ -1e12f, -1e12f, -1e12f };

			void expand( const math::vector3& p );
			void expand( const aabb& o );
			[[nodiscard]] int longest_axis( ) const;
			[[nodiscard]] bool intersects_ray( const float origin[ 3 ], const float inv_dir[ 3 ], float max_t ) const;
		};

		struct bvh_node
		{
			aabb bounds{};
			std::int32_t left{ -1 };
			std::int32_t right{ -1 };
			std::int32_t tri_start{};
			std::int32_t tri_count{};
		};

		void rebuild_accel( );
		std::int32_t build_recursive( std::int32_t start, std::int32_t end, std::int32_t depth );

		std::vector<triangle> m_triangles{};
		mutable std::shared_mutex m_mutex{};

		std::vector<bvh_node> m_nodes{};
		std::vector<std::int32_t> m_indices{};
		std::vector<aabb> m_tri_bounds{};
		std::vector<float> m_centroids{};

		static constexpr auto k_max_leaf_tris{ 8 };
		static constexpr auto k_max_depth{ 48 };
	};

	inline convars g_convars{};
	inline schemas g_schemas{};
	inline entities g_entities{};
	inline local g_local{};
	inline view g_view{};
	inline bones g_bones{};
	inline bounds g_bounds{};
	inline hitboxes g_hitboxes{};
	inline collector g_collector{};
	inline bvh g_bvh{};

} // namespace systems

#define SCHEMA( class_name, field_hash ) \
	[]( ) -> std::int32_t { \
		static const auto val = systems::g_schemas.lookup( class_name, field_hash ); \
		return val; \
	}( )

#define CONVAR( name_hash ) \
	[]( ) -> std::uintptr_t { \
		static const auto val = systems::g_convars.find( name_hash ); \
		return val; \
	}( )
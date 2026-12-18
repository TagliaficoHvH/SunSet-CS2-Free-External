#include <stdafx.hpp>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <core/menu/chams_ui.hpp>

namespace chams_ui {

	namespace
	{
		bool g_ready{ false };
		bool g_open{ false };
		bool g_exit{ false };
		HWND g_hwnd{};

		bool g_mouse_l{};
		bool g_mouse_r{};
		bool g_insert_down{};

		bool color_edit_rgba( const char* label, zdraw::rgba& color )
		{
			float col[ 4 ]{
				color.r / 255.0f,
				color.g / 255.0f,
				color.b / 255.0f,
				color.a / 255.0f,
			};

			if ( !ImGui::ColorEdit4( label, col, ImGuiColorEditFlags_AlphaBar ) )
			{
				return false;
			}

			color.r = static_cast< std::uint8_t >( col[ 0 ] * 255.0f );
			color.g = static_cast< std::uint8_t >( col[ 1 ] * 255.0f );
			color.b = static_cast< std::uint8_t >( col[ 2 ] * 255.0f );
			color.a = static_cast< std::uint8_t >( col[ 3 ] * 255.0f );
			return true;
		}

		void feed_pointer_input( )
		{
			if ( !g_hwnd )
			{
				return;
			}

			POINT cursor{};
			if ( !::GetCursorPos( &cursor ) )
			{
				return;
			}

			::ScreenToClient( g_hwnd, &cursor );

			auto& io = ImGui::GetIO( );
			io.AddMousePosEvent( static_cast< float >( cursor.x ), static_cast< float >( cursor.y ) );

			const auto left_down = ( ::GetAsyncKeyState( VK_LBUTTON ) & 0x8000 ) != 0;
			const auto right_down = ( ::GetAsyncKeyState( VK_RBUTTON ) & 0x8000 ) != 0;

			if ( left_down != g_mouse_l )
			{
				io.AddMouseButtonEvent( 0, left_down );
				g_mouse_l = left_down;
			}

			if ( right_down != g_mouse_r )
			{
				io.AddMouseButtonEvent( 1, right_down );
				g_mouse_r = right_down;
			}
		}
	}

	void initialize( HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context )
	{
		if ( g_ready )
		{
			return;
		}

		g_hwnd = hwnd;

		IMGUI_CHECKVERSION( );
		ImGui::CreateContext( );

		auto& style = ImGui::GetStyle( );
		style.WindowRounding = 4.0f;
		style.FrameRounding = 3.0f;
		ImGui::StyleColorsDark( );

		auto& io = ImGui::GetIO( );
		io.IniFilename = nullptr;
		io.LogFilename = nullptr;
		io.ConfigWindowsMoveFromTitleBarOnly = true;

		ImGui_ImplWin32_EnableDpiAwareness( );
		ImGui_ImplWin32_Init( hwnd );
		ImGui_ImplDX11_Init( device, context );

		auto& colors = style.Colors;
		colors[ ImGuiCol_WindowBg ].w = 1.0f;

		g_ready = true;
	}

	void shutdown( )
	{
		if ( !g_ready )
		{
			return;
		}

		ImGui_ImplDX11_Shutdown( );
		ImGui_ImplWin32_Shutdown( );
		ImGui::DestroyContext( );

		g_hwnd = nullptr;
		g_ready = false;
	}

	void poll_hotkeys( ) noexcept
	{
		const auto insert_down = ( ::GetAsyncKeyState( VK_INSERT ) & 0x8000 ) != 0;

		if ( insert_down && !g_insert_down )
		{
			if ( !g_open )
			{
				::ClipCursor( nullptr );
			}

			g_open = !g_open;
		}

		g_insert_down = insert_down;
	}

	void toggle( ) noexcept
	{
		g_open = !g_open;
	}

	bool is_open( ) noexcept
	{
		return g_open;
	}

	void request_exit( ) noexcept
	{
		g_exit = true;
	}

	bool exit_requested( ) noexcept
	{
		return g_exit;
	}

	void on_device_resize( )
	{
		if ( !g_ready )
		{
			return;
		}

		ImGui_ImplDX11_InvalidateDeviceObjects( );
		ImGui_ImplDX11_CreateDeviceObjects( );
	}

	void draw( )
	{
		if ( !g_ready || !g_open )
		{
			return;
		}

		ImGui_ImplDX11_NewFrame( );
		ImGui_ImplWin32_NewFrame( );
		feed_pointer_input( );
		ImGui::NewFrame( );

		ImGui::SetNextWindowPos( ImVec2{ 80.0f, 80.0f }, ImGuiCond_FirstUseEver );
		ImGui::SetNextWindowSize( ImVec2{ 280.0f, 0.0f }, ImGuiCond_FirstUseEver );
		ImGui::Begin( "axum", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize );

		auto& cfg = settings::g_chams;

		if ( g::memory.attached( ) && g::memory.process_alive( ) )
		{
			ImGui::TextColored( ImVec4{ 0.4f, 0.9f, 0.5f, 1.0f }, "CS2 connected" );
		}
		else
		{
			ImGui::TextColored( ImVec4{ 0.95f, 0.55f, 0.35f, 1.0f }, "Waiting for CS2" );
		}

		ImGui::Checkbox( "enabled", &cfg.enabled );

		if ( cfg.enabled )
		{
			ImGui::Separator( );

			const char* mesh_renders[ ]{ "GPU", "CPU (slow)" };
			auto mesh_render = static_cast< int >( cfg.mesh_render );
			if ( ImGui::Combo( "mesh render", &mesh_render, mesh_renders, 2 ) )
			{
				cfg.mesh_render = static_cast< settings::chams::mesh_render_type >( mesh_render );
			}

			ImGui::SliderFloat( "mesh detail", &cfg.mesh_detail, 0.15f, 1.0f, "%.2f" );
			if ( ImGui::IsItemHovered( ) )
			{
				ImGui::SetTooltip( "Lower = fewer triangles." );
			}

			ImGui::Checkbox( "debug model (top-right)", &cfg.debug_model_overlay );
			ImGui::Checkbox( "wireframe", &cfg.wireframe );
			if ( cfg.wireframe )
			{
				ImGui::SliderFloat( "wire density", &cfg.wireframe_density, 0.0f, 1.0f, "%.2f" );
			}

			color_edit_rgba( "visible", cfg.visible_color );
			color_edit_rgba( "hidden", cfg.occluded_color );
		}

		ImGui::Separator( );
		ImGui::Checkbox( "chams only when CS2 focused", &settings::g_app.chams_only_when_cs2_focused );

		ImGui::Separator( );
		ImGui::SliderInt( "overlay fps", &settings::g_app.fps_limit, 60, 300 );
		ImGui::Checkbox( "limit fps", &settings::g_app.limit_fps );

		if ( systems::g_player_meshes.ready( ) )
		{
			ImGui::Text( "meshes: %zu", systems::g_player_meshes.loaded_count( ) );
		}
		else
		{
			ImGui::TextWrapped( "Copy meshes/ and meshes2/ next to axum.exe" );
		}

		ImGui::Separator( );
		if ( ImGui::Button( "exit", ImVec2{ -1.0f, 0.0f } ) )
		{
			request_exit( );
		}
		ImGui::TextDisabled( "END quit, INSERT menu" );

		ImGui::End( );

		ImGui::Render( );
		ImGui_ImplDX11_RenderDrawData( ImGui::GetDrawData( ) );
	}

} // namespace chams_ui

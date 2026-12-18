#include <stdafx.hpp>
#include <imgui.h>
#include <imgui_impl_win32.h>

namespace
{
	bool should_exit( )
	{
		if ( chams_ui::exit_requested( ) )
		{
			return true;
		}

		if ( GetAsyncKeyState( VK_END ) & 1 )
		{
			return true;
		}

		return false;
	}
}

bool render::initialize( )
{
	if ( !this->register_window_class( ) )
	{
		return false;
	}

	this->sync_overlay_bounds( );

	this->m_hwnd = ::CreateWindowExW(
		WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
		k_class_name, L"axum", WS_POPUP,
		0, 0, static_cast< int >( this->m_width ), static_cast< int >( this->m_height ),
		nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );

	if ( !this->m_hwnd )
	{
		return false;
	}

	::SetLayeredWindowAttributes( this->m_hwnd, 0, 255, LWA_ALPHA );
	ImGui_ImplWin32_EnableAlphaCompositing( this->m_hwnd );

	::ShowWindow( this->m_hwnd, SW_SHOWNOACTIVATE );
	::UpdateWindow( this->m_hwnd );

	if ( !this->setup_d3d( ) )
	{
		return false;
	}

	this->update_overlay_input_style( );
	this->sync_overlay_bounds( );

	this->run( );
	this->cleanup( );
	return true;
}

void render::sync_overlay_bounds( )
{
	RECT rect{};

	if ( !game::overlay_rect( rect ) )
	{
		rect.left = 0;
		rect.top = 0;
		rect.right = ::GetSystemMetrics( SM_CXSCREEN );
		rect.bottom = ::GetSystemMetrics( SM_CYSCREEN );
	}

	const auto width = std::max< LONG >( 1, rect.right - rect.left );
	const auto height = std::max< LONG >( 1, rect.bottom - rect.top );

	this->m_width = static_cast< UINT >( width );
	this->m_height = static_cast< UINT >( height );

	if ( !this->m_hwnd )
	{
		return;
	}

	::SetWindowPos(
		this->m_hwnd,
		HWND_TOPMOST,
		rect.left,
		rect.top,
		static_cast< int >( width ),
		static_cast< int >( height ),
		SWP_NOACTIVATE | SWP_SHOWWINDOW );
}

bool render::recreate_render_target( )
{
	if ( !this->m_swap_chain || !this->m_device || !this->m_context )
	{
		return false;
	}

	if ( this->m_rtv )
	{
		this->m_context->OMSetRenderTargets( 0, nullptr, nullptr );
		this->m_rtv->Release( );
		this->m_rtv = nullptr;
	}

	ID3D11Texture2D* back_buffer{};
	if ( FAILED( this->m_swap_chain->GetBuffer( 0, IID_PPV_ARGS( &back_buffer ) ) ) )
	{
		return false;
	}

	const auto hr = this->m_device->CreateRenderTargetView( back_buffer, nullptr, &this->m_rtv );

	D3D11_TEXTURE2D_DESC bb_desc{};
	back_buffer->GetDesc( &bb_desc );
	back_buffer->Release( );

	if ( FAILED( hr ) )
	{
		return false;
	}

	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast< float >( bb_desc.Width );
	viewport.Height = static_cast< float >( bb_desc.Height );
	viewport.MaxDepth = 1.0f;
	this->m_context->RSSetViewports( 1, &viewport );

	return true;
}

void render::resize_swap_chain( )
{
	if ( !this->m_swap_chain || !this->m_device || !this->m_context )
	{
		return;
	}

	static UINT last_width{};
	static UINT last_height{};

	if ( this->m_width == last_width && this->m_height == last_height && this->m_rtv )
	{
		return;
	}

	if ( this->m_rtv )
	{
		this->m_context->OMSetRenderTargets( 0, nullptr, nullptr );
		this->m_rtv->Release( );
		this->m_rtv = nullptr;
	}

	if ( FAILED( this->m_swap_chain->ResizeBuffers( 0, this->m_width, this->m_height, DXGI_FORMAT_UNKNOWN, 0 ) ) )
	{
		return;
	}

	if ( !this->recreate_render_target( ) )
	{
		return;
	}

	last_width = this->m_width;
	last_height = this->m_height;

	chams_ui::on_device_resize( );
}

bool render::register_window_class( )
{
	WNDCLASSEXW wc{};

	if ( !::GetClassInfoExW( ::GetModuleHandleW( nullptr ), k_class_name, &wc ) )
	{
		wc.cbSize = sizeof( WNDCLASSEXW );
		wc.style = CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = wnd_proc;
		wc.hInstance = ::GetModuleHandleW( nullptr );
		wc.hbrBackground = nullptr;
		wc.hCursor = ::LoadCursorW( nullptr, IDC_ARROW );
		wc.lpszClassName = k_class_name;

		this->m_atom = ::RegisterClassExW( &wc );
		return this->m_atom != 0;
	}

	return true;
}

void render::update_overlay_input_style( )
{
	if ( !this->m_hwnd )
	{
		return;
	}

	auto ex = ::GetWindowLongW( this->m_hwnd, GWL_EXSTYLE );
	const auto menu = chams_ui::is_open( );

	const auto want_transparent = !menu;
	const auto want_no_activate = !menu;

	const auto has_transparent = ( ex & WS_EX_TRANSPARENT ) != 0;
	const auto has_no_activate = ( ex & WS_EX_NOACTIVATE ) != 0;

	if ( want_transparent == has_transparent && want_no_activate == has_no_activate )
	{
		return;
	}

	ex |= WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW;

	if ( want_transparent )
	{
		ex |= WS_EX_TRANSPARENT;
	}
	else
	{
		ex &= ~WS_EX_TRANSPARENT;
	}

	if ( want_no_activate )
	{
		ex |= WS_EX_NOACTIVATE;
	}
	else
	{
		ex &= ~WS_EX_NOACTIVATE;
	}

	::SetWindowLongW( this->m_hwnd, GWL_EXSTYLE, ex );

	::SetWindowPos(
		this->m_hwnd,
		nullptr,
		0,
		0,
		0,
		0,
		SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED );
}

void render::run( )
{
	constexpr float clear[ 4 ]{ 0.0f, 0.0f, 0.0f, 0.0f };
	MSG msg{};

	while ( true )
	{
		if ( should_exit( ) )
		{
			::PostQuitMessage( 0 );
		}

		while ( ::PeekMessageW( &msg, nullptr, 0, 0, PM_REMOVE ) )
		{
			if ( msg.message == WM_QUIT )
			{
				return;
			}

			::TranslateMessage( &msg );
			::DispatchMessageW( &msg );
		}

		this->sync_overlay_bounds( );
		this->resize_swap_chain( );

		if ( !this->m_rtv )
		{
			std::this_thread::sleep_for( std::chrono::milliseconds( 16 ) );
			continue;
		}

		chams_ui::poll_hotkeys( );
		this->update_overlay_input_style( );

		this->m_context->OMSetRenderTargets( 1, &this->m_rtv, nullptr );
		this->m_context->ClearRenderTargetView( this->m_rtv, clear );

		zdraw::begin_frame( );
		{
			auto& draw_list = zdraw::get_draw_list( zdraw::draw_layer::background );

			if ( systems::g_local.valid( ) )
			{
				features::chams::g_renderer.on_render( draw_list );
			}
		}
		zdraw::end_frame( );

		chams_ui::draw( );

		if ( FAILED( this->m_swap_chain->Present( 0, 0 ) ) )
		{
			break;
		}

		if ( settings::g_app.limit_fps && settings::g_app.fps_limit > 0 )
		{
			static timing::limiter limiter{ 144 };
			limiter.set_target( static_cast< std::uint32_t >( settings::g_app.fps_limit ) );
			limiter.limit( );
		}
	}
}

void render::cleanup( )
{
	chams_ui::shutdown( );
	systems::g_player_meshes.shutdown( );

	if ( this->m_rtv )
	{
		this->m_rtv->Release( );
		this->m_rtv = nullptr;
	}

	if ( this->m_swap_chain )
	{
		this->m_swap_chain->Release( );
		this->m_swap_chain = nullptr;
	}

	if ( this->m_context )
	{
		this->m_context->Release( );
		this->m_context = nullptr;
	}

	if ( this->m_device )
	{
		this->m_device->Release( );
		this->m_device = nullptr;
	}

	if ( this->m_hwnd )
	{
		::DestroyWindow( this->m_hwnd );
		this->m_hwnd = nullptr;
	}
}

bool render::setup_d3d( )
{
	DXGI_SWAP_CHAIN_DESC desc{};
	desc.BufferCount = 2;
	desc.BufferDesc.Width = this->m_width;
	desc.BufferDesc.Height = this->m_height;
	desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.OutputWindow = this->m_hwnd;
	desc.SampleDesc.Count = 1;
	desc.Windowed = TRUE;
	desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	D3D_FEATURE_LEVEL levels[ ]{ D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
	D3D_FEATURE_LEVEL selected{};

	if ( FAILED( D3D11CreateDeviceAndSwapChain(
		nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
		D3D11_CREATE_DEVICE_SINGLETHREADED | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS,
		levels, 2, D3D11_SDK_VERSION,
		&desc, &this->m_swap_chain, &this->m_device, &selected, &this->m_context ) ) )
	{
		return false;
	}

	if ( !this->recreate_render_target( ) )
	{
		return false;
	}

	if ( !zdraw::initialize( this->m_device, this->m_context ) )
	{
		return false;
	}

	chams_ui::initialize( this->m_hwnd, this->m_device, this->m_context );
	return true;
}

LRESULT CALLBACK render::wnd_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
	switch ( msg )
	{
	case WM_MOUSEACTIVATE:
		return chams_ui::is_open( ) ? MA_ACTIVATE : MA_NOACTIVATE;
	case WM_CLOSE:
		chams_ui::request_exit( );
		::PostQuitMessage( 0 );
		return 0;
	case WM_DESTROY:
		::PostQuitMessage( 0 );
		return 0;
	default:
		break;
	}

	return ::DefWindowProcW( hwnd, msg, wp, lp );
}

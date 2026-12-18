#pragma once

class render
{
public:
	bool initialize( );

	[[nodiscard]] HWND hwnd( ) const { return this->m_hwnd; }
	[[nodiscard]] ID3D11Device* device( ) const { return this->m_device; }
	[[nodiscard]] ID3D11DeviceContext* context( ) const { return this->m_context; }
	[[nodiscard]] ID3D11RenderTargetView* rtv( ) const { return this->m_rtv; }
	[[nodiscard]] explicit operator bool( ) const { return this->m_hwnd != nullptr; }

private:
	void run( );
	void update_overlay_input_style( );
	void sync_overlay_bounds( );
	void resize_swap_chain( );
	bool recreate_render_target( );
	void cleanup( );
	bool setup_d3d( );
	bool register_window_class( );

	static LRESULT CALLBACK wnd_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp );

	HWND m_hwnd{};
	ATOM m_atom{};

	ID3D11Device* m_device{};
	ID3D11DeviceContext* m_context{};
	IDXGISwapChain* m_swap_chain{};
	ID3D11RenderTargetView* m_rtv{};

	UINT m_width{};
	UINT m_height{};

	static constexpr const wchar_t* k_class_name{ L"axum.overlay" };
};

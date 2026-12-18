#pragma once

namespace chams_ui {

	void initialize( HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context );
	void shutdown( );
	void draw( );

	void poll_hotkeys( ) noexcept;
	void toggle( ) noexcept;
	[[nodiscard]] bool is_open( ) noexcept;

	void request_exit( ) noexcept;
	[[nodiscard]] bool exit_requested( ) noexcept;
	void on_device_resize( );

} // namespace chams_ui

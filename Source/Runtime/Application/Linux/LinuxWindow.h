#pragma once

#include "Application/Window.h"

#if PLATFORM_LINUX

#include <xcb/xcb.h>

/// What GetHandle() points at on Linux. Win32 can get away with the HWND alone because the window
/// server is asked through global APIs, but XCB hands everything over through an explicit
/// connection - and that one is per window, so both halves travel together in here.
///
/// Anyone that needs them (the XCB surface creation above all) downcasts the opaque handle, or asks
/// LinuxWindow for them directly:
///   auto* Handle = static_cast<const LinuxWindowHandle*>(Window.GetHandle());
struct LinuxWindowHandle
{
	xcb_connection_t* Connection = nullptr;
	xcb_window_t Window = XCB_NONE;

	/// The window was realized on this screen, and every size or mode below is expressed within it.
	/// Owned by the server - it points into the reply of xcb_get_setup().
	xcb_screen_t* Screen = nullptr;

	/// Size the window had before going full screen: taking the state off again does not put it
	/// back, that is left to whoever asked for full screen in the first place.
	uint32_t WindowedWidth = 0u;
	uint32_t WindowedHeight = 0u;
};

/// The X11 implementation of Window.
///
/// Everything is expressed through XCB rather than Xlib: it is the same protocol without the global
/// implicit state, and it is what a Vulkan or D3D-style RHI needs to build a surface anyway.
class LinuxWindow final : public Window
{
public:
	LinuxWindow(uint32_t Width, uint32_t Height, const char* Title = nullptr);
	virtual ~LinuxWindow();

	virtual void SetMode(EWindowMode Mode) override final;

	virtual void OnResize(uint32_t Width, uint32_t Height) override final;

	virtual void SetTitle(const char* Title) override final;

	/// Density relative to a 100% display. Not part of Window yet: the base has no such query, and
	/// the Windows side has no implementation to compare against.
	float GetDpiScale() const override final;

	inline xcb_connection_t* GetConnection() const { return m_XcbHandle.Connection; }

	inline const LinuxWindowHandle& GetXcbHandle() const { return m_XcbHandle; }

	/// Atoms the event loop has to compare against when it verifies a client message: the close
	/// button arrives as WM_PROTOCOLS carrying WM_DELETE_WINDOW, both of which are just numbers.
	inline xcb_atom_t GetWmProtocolsAtom() const { return m_WmProtocols; }

	inline xcb_atom_t GetWmDeleteWindowAtom() const { return m_WmDeleteWindow; }

	/// Reads the size back out of the server instead of trusting what was configured: the window
	/// manager is free to hand out something else, and the one size everything else follows has to
	/// be the size the server ended up with.
	void UpdateSize(uint32_t Width = 0u, uint32_t Height = 0u);

private:
	void InitializeAtoms();

	void ApplyTitle(const char* Title);

	void ConfigureSize(uint32_t Width, uint32_t Height);

	void SendNetWmState(uint32_t Action, xcb_atom_t Property);

	LinuxWindowHandle m_XcbHandle{};

	xcb_atom_t m_WmProtocols = XCB_NONE;
	xcb_atom_t m_WmDeleteWindow = XCB_NONE;
	xcb_atom_t m_NetWmState = XCB_NONE;
	xcb_atom_t m_NetWmStateFullscreen = XCB_NONE;
	xcb_atom_t m_NetWmName = XCB_NONE;
	xcb_atom_t m_Utf8String = XCB_NONE;
	xcb_atom_t m_WmNormalHints = XCB_NONE;
	xcb_atom_t m_WmSizeHints = XCB_NONE;
};

#endif // PLATFORM_LINUX

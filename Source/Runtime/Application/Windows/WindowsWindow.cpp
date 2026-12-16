#include "Core/Definitions.h"

#if PLATFORM_WINDOWS

#include "Application/Windows/WindowsWindow.h"
#include "Application/Application.h"
#include "Core/SpdLogging.h"

namespace
{
	/// Density of a 100% display. Every layout below is authored in logical units at that density.
	static constexpr UINT kBaseDpi = 96u;

	/// Values of the Win32 DPI enums, spelled out so this compiles against any SDK version. Some of
	/// them are only exposed by recent headers and this engine targets older ones too.
	static constexpr intptr_t kAwarenessPerMonitorV2 = -4;  /// DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
	static constexpr int kAwarenessPerMonitorV1 = 2;        /// PROCESS_PER_MONITOR_DPI_AWARE

	/// Ask Windows for per monitor DPI scaling before the first window exists.
	void EnablePerMonitorDpiAwareness()
	{
		if (const ::HMODULE User32 = ::GetModuleHandleW(L"user32.dll"))
		{
			/// Windows 10 1607+: additionally scales the non-client area itself and sends
			/// WM_DPICHANGED when the window moves between monitors of another density.
			if (const auto SetDpiAwarenessContext = reinterpret_cast<BOOL(WINAPI*)(intptr_t)>(
				::GetProcAddress(User32, "SetProcessDpiAwarenessContext")))
			{
				if (SetDpiAwarenessContext(kAwarenessPerMonitorV2))
				{
					return;
				}
			}

			/// Windows 8.1: per monitor scaling of the client area only.
			if (const auto SetDpiAwareness = reinterpret_cast<HRESULT(WINAPI*)(int)>(
				::GetProcAddress(User32, "SetProcessDpiAwareness")))
			{
				if (SUCCEEDED(SetDpiAwareness(kAwarenessPerMonitorV1)))
				{
					return;
				}
			}
		}

		/// Windows Vista fallback: not per monitor, but at least no stretch by the shell.
		::SetProcessDPIAware();
	}

	float QueryDpiScale(::HWND Handle)
	{
		if (!Handle)
		{
			return 1.0f;
		}

		if (const ::HMODULE User32 = ::GetModuleHandleW(L"user32.dll"))
		{
			if (const auto GetDpiForWindowFn = reinterpret_cast<UINT(WINAPI*)(::HWND)>(
				::GetProcAddress(User32, "GetDpiForWindow")))
			{
				return static_cast<float>(GetDpiForWindowFn(Handle)) / static_cast<float>(kBaseDpi);
			}

			if (const auto GetDpiForMonitorFn = reinterpret_cast<HRESULT(WINAPI*)(::HMONITOR, int, UINT*, UINT*)>(
				::GetProcAddress(User32, "GetDpiForMonitor")))
			{
				const ::HMONITOR Monitor = ::MonitorFromWindow(Handle, MONITOR_DEFAULTTONEAREST);

				UINT DpiX = kBaseDpi;
				UINT DpiY = kBaseDpi;
				if (SUCCEEDED(GetDpiForMonitorFn(Monitor, 0 /* MDT_EFFECTIVE_DPI */, &DpiX, &DpiY)))
				{
					return static_cast<float>(DpiX) / static_cast<float>(kBaseDpi);
				}
			}
		}

		return 1.0f;
	}
}

void InitializeDpiAwareness()
{
	EnablePerMonitorDpiAwareness();
}

const std::wstring_view WindowsWindow::WindowClassName(L"RockCatWindow");

WindowsWindow::WindowsWindow(HINSTANCE HInstance, uint32_t Width, uint32_t Height, EWindowMode WindowMode, const char* Title)
	: Window(Width, Height, WindowMode, Title)
{
	assert(HInstance);

	::RECT Rect
	{ 
		0l, 
		0l, 
		static_cast<long>(this->Width), 
		static_cast<long>(this->Height) 
	};
	VERIFY_WITH_SYSTEM_MESSAGE(::AdjustWindowRect(&Rect, WS_OVERLAPPEDWINDOW, false) != 0);

	std::wstring WindowTitle = Title ? string(Title).to_wide() : WindowClassName.data();

	uint32_t ExtraWindowStyle = 0u;
	::HWND WindowHandle = ::CreateWindowExW(
		0,
		WindowClassName.data(),
		WindowTitle.c_str(),
		WS_OVERLAPPEDWINDOW ^ ExtraWindowStyle,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		Rect.right - Rect.left,
		Rect.bottom - Rect.top,
		nullptr,
		nullptr,
		HInstance,
		nullptr);
	VERIFY_WITH_SYSTEM_MESSAGE(WindowHandle);

	::ShowWindow(WindowHandle, SW_SHOWDEFAULT);
	VERIFY_WITH_SYSTEM_MESSAGE(::UpdateWindow(WindowHandle) != 0);

	this->Handle = reinterpret_cast<void*>(WindowHandle);

	Window::SetTitle(string::from_wide(WindowTitle).c_str());
	SetMode(Mode);
}

float WindowsWindow::GetDpiScale() const
{
	return QueryDpiScale(reinterpret_cast<::HWND>(Handle));
}

void WindowsWindow::SetTitle(const char* InTitle)
{
	if (InTitle)
	{
		std::wstring WindowTitle = string(InTitle).to_wide();
		if (!WindowTitle.empty())
		{
			VERIFY_WITH_SYSTEM_MESSAGE(::SetWindowTextW(reinterpret_cast<::HWND>(Handle), WindowTitle.c_str()));
			Window::SetTitle(InTitle);
		}
	}
}

void WindowsWindow::OnResize(uint32_t InWidth, uint32_t InHeight)
{
	if (InWidth == 0 || InHeight == 0)
	{
		::RECT Rect{};
		VERIFY_WITH_SYSTEM_MESSAGE(::GetClientRect(reinterpret_cast<::HWND>(Handle), &Rect) != 0);
		InWidth = Rect.right - Rect.left;
		InHeight = Rect.bottom - Rect.top;
	}

	if (this->Width != InWidth || this->Height != InHeight)
	{
		LOG_DEBUG(LogDefault, "Set window mode to \"{}\", Window resized from @{}x{} to @{}x{}", magic_enum::enum_name(Mode), this->Width, this->Height, InWidth, InHeight);
		this->Width = InWidth;
		this->Height = InHeight;
	}
}

void WindowsWindow::SetMode(EWindowMode InMode)
{
	if (this->Mode == InMode)
	{
		return;
	}

	static ::WINDOWPLACEMENT s_PreFullscreenWindowPlacement{};

	EWindowMode PreviousMode = this->Mode;
	this->Mode = InMode;

	::HWND hWnd = reinterpret_cast<::HWND>(Handle);
	const long WindowedStyle = WS_OVERLAPPEDWINDOW;
	const long FullscreenStyle = WS_POPUP;
	long WindowStyle = ::GetWindowLong(hWnd, GWL_STYLE);

	if (InMode == EWindowMode::Windowed)
	{
		WindowStyle &= ~FullscreenStyle;
		WindowStyle |= WindowedStyle;

		::SetWindowLong(hWnd, GWL_STYLE, WindowStyle);
		::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

		if (s_PreFullscreenWindowPlacement.length)
		{
			::SetWindowPlacement(hWnd, &s_PreFullscreenWindowPlacement);
		}

		if (HICON hIcon = (HICON)::GetClassLongPtr(hWnd, GCLP_HICON))
		{
			::SendMessageW(hWnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
		}

		OnResize(0u, 0u);
	}
	else if (InMode == EWindowMode::BorderlessFullscreen || InMode == EWindowMode::ExclusiveFullscreen)
	{
		if (PreviousMode == EWindowMode::Windowed)
		{
			s_PreFullscreenWindowPlacement.length = sizeof(::WINDOWPLACEMENT);
			::GetWindowPlacement(hWnd, &s_PreFullscreenWindowPlacement);
		}

		WindowStyle &= ~WindowedStyle;
		WindowStyle |= FullscreenStyle;

		::SetWindowLong(hWnd, GWL_STYLE, WindowStyle);
		::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

		if (InMode == EWindowMode::BorderlessFullscreen)
		{
			::ShowWindow(hWnd, SW_RESTORE);
		}

		::RECT ClientRect{};
		::GetClientRect(hWnd, &ClientRect);

		::HMONITOR Monitor = ::MonitorFromWindow(hWnd, InMode == EWindowMode::ExclusiveFullscreen ? MONITOR_DEFAULTTOPRIMARY : MONITOR_DEFAULTTONEAREST);
		::MONITORINFO MonitorInfo{ sizeof(::MONITORINFO) };
		::GetMonitorInfo(Monitor, &MonitorInfo);

		long MonitorWidth = MonitorInfo.rcMonitor.right - MonitorInfo.rcMonitor.left;
		long TargetClientWidth = InMode == EWindowMode::ExclusiveFullscreen ?
			std::min<long>(MonitorWidth, ClientRect.right - ClientRect.left) :
			MonitorWidth;

		long MonitorHeight = MonitorInfo.rcMonitor.bottom - MonitorInfo.rcMonitor.top;
		long TargetClientHeight = InMode == EWindowMode::ExclusiveFullscreen ?
			std::min<long>(MonitorHeight, ClientRect.bottom - ClientRect.top) :
			MonitorHeight;

		::SetWindowPos(hWnd, nullptr, MonitorInfo.rcMonitor.left, MonitorInfo.rcMonitor.top, TargetClientWidth, TargetClientHeight, 
			SWP_NOZORDER | SWP_NOACTIVATE | ((this->Mode == EWindowMode::ExclusiveFullscreen) ? SWP_NOSENDCHANGING : 0));

		OnResize(TargetClientWidth, TargetClientHeight);
	}
}

#endif // PLATFORM_WINDOWS

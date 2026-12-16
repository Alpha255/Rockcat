#pragma once

#include "Application/Window.h"

#if PLATFORM_WINDOWS

#include <Windows.h>

#ifdef CreateWindow
	#undef CreateWindow
#endif

#ifdef RegisterClass
	#undef RegisterClass
#endif

#ifdef GetEnvironmentVariable
	#undef GetEnvironmentVariable
#endif

#ifdef SetEnvironmentVariable
	#undef SetEnvironmentVariable
#endif

class WindowsWindow : public Window
{
public:
	WindowsWindow(HINSTANCE HInstance, uint32_t Width, uint32_t Height, EWindowMode WindowMode, const char* Title = nullptr);

	virtual float GetDpiScale() const override final;

	virtual void SetMode(EWindowMode InMode);

	virtual void OnResize(uint32_t InWidth, uint32_t InHeight);

	virtual void SetTitle(const char* InTitle);

	static const std::wstring_view WindowClassName;
};

#endif

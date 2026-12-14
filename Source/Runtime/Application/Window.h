#pragma once

#include "Core/String.h"

#define MINIMAL_WINDOW_SIZE 64u

enum class EWindowMode
{
	Windowed,
	BorderlessFullscreen,
	ExclusiveFullscreen
};

/// Must run once, before the first window is created: Windows fixes the DPI awareness of a process
/// the first time it is queried and never lets it be relaxed afterwards.
void InitializeDpiAwareness();

class Window
{
public:
	Window(uint32_t Width, uint32_t Height, EWindowMode WindowMode, const char* Title = nullptr)
		: m_Width(Width)
		, m_Height(Height)
		, m_Mode(WindowMode)
		, m_Handle(nullptr)
		, m_Title(Title ? Title : "")
	{
	}

	inline uint32_t GetWidth() const { return m_Width; }
	inline uint32_t GetHeight() const { return m_Height; }
	inline const void* GetHandle() const { return m_Handle; }

	/// Device pixels per logical pixel for this window, 1.0 at 96 DPI. Width/Height above already
	/// are device pixels, so this only feeds the UI density (see ImGuiConfiguration::SetDisplayScale).
	virtual float GetDpiScale() const { return 1.0f; }

	inline EWindowMode GetMode() const { return m_Mode; }
	virtual void SetMode(EWindowMode Mode) = 0;

	inline bool IsFullscreen() const { return m_Mode != EWindowMode::Windowed; }
	inline bool IsWindowed() const { return m_Mode == EWindowMode::Windowed; }

	virtual void OnResize(uint32_t Width, uint32_t Height) = 0;

	virtual void SetTitle(const char* Title) { m_Title = Title; }
	std::string_view GetTitle() const { return m_Title; }
protected:
	uint32_t m_Width;
	uint32_t m_Height;
	EWindowMode m_Mode;
	void* m_Handle;
	string m_Title;
};

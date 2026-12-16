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
		: Width(Width)
		, Height(Height)
		, Mode(WindowMode)
		, Handle(nullptr)
		, Title(Title ? Title : "")
	{
	}

	inline uint32_t GetWidth() const { return Width; }
	inline uint32_t GetHeight() const { return Height; }
	inline const void* GetHandle() const { return Handle; }

	/// Device pixels per logical pixel for this window, 1.0 at 96 DPI. Width/Height above already
	/// are device pixels, so this only feeds the UI density (see ImGuiConfiguration::SetDisplayScale).
	virtual float GetDpiScale() const { return 1.0f; }

	inline EWindowMode GetMode() const { return Mode; }
	virtual void SetMode(EWindowMode InMode) = 0;

	inline bool IsFullscreen() const { return Mode != EWindowMode::Windowed; }
	inline bool IsWindowed() const { return Mode == EWindowMode::Windowed; }

	virtual void OnResize(uint32_t InWidth, uint32_t InHeight) = 0;

	virtual void SetTitle(const char* InTitle) { this->Title = InTitle; }
	std::string_view GetTitle() const { return Title; }
protected:
	uint32_t Width;
	uint32_t Height;
	EWindowMode Mode;
	void* Handle;
	string Title;
};

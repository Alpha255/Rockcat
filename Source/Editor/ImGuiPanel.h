#pragma once

#include "Editor/ImGuiWidget.h"
#include "Editor/ImGuiConfiguration.h"

class ImGuiPanel : public ImGuiWidget
{
public:
	enum class EStatus : uint8_t
	{
		Opened = 1 << 0,
		Closed = 1 << 1,
		Docked = 1 << 2,
		Minimized = 1 << 3,
		Maximized = 1 << 4,
		Collapsed = 1 << 5,
		Locked = 1 << 6
	};

	ImGuiPanel(const char* Title, const char* Icon = nullptr, const ImGuiWidget* Parent = nullptr, int32_t WindowsFlags = 0, const char* Id = nullptr);

	bool IsOpened() const { return EnumHasAnyFlags(Status, EStatus::Opened); }
	bool IsClosed() const { return EnumHasAnyFlags(Status, EStatus::Closed); }
	bool IsDocked() const { return EnumHasAnyFlags(Status, EStatus::Docked); }
	bool IsMinimized() const { return EnumHasAnyFlags(Status, EStatus::Minimized); }
	bool IsMaximized() const { return EnumHasAnyFlags(Status, EStatus::Maximized); }
	bool IsCollapsed() const { return EnumHasAnyFlags(Status, EStatus::Collapsed); }
	bool IsLocked() const { return EnumHasAnyFlags(Status, EStatus::Locked); }

	virtual void OnOpen() {}
	virtual void OnClose() {}
	virtual void OnCollapse() {}
	virtual void OnMinimize() {}
	virtual void OnMaximize() {}

	void Draw() override;

	const char* const GetTitle() const { return Title.data(); }
	const char* const GetWindowName() const { return TitleWithIcon.c_str(); }
protected:
	virtual void OnDraw() {}
private:
	EStatus Status = EStatus::Opened;
	bool Show = true;
	int32_t WindowFlags = 0;
	std::string_view Title;
	string TitleWithIcon;
};

ENUM_FLAG_OPERATORS(ImGuiPanel::EStatus)

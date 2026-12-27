#include "Editor/ImGuiPanel.h"
#include "Editor/ImGuiUIStyle.h"
#include <imgui/imgui.h>
#include <algorithm>

namespace
{
	string MakeWindowName(const char* Title, const char* Icon, const char* Id)
	{
		const string WindowId = Id ? string(Id) : string(Title).lowercase();
		/// One leading space nudges the tab label (icon + title) right without moving the tab
		/// itself, keeping its flush-left edge while giving the glyphs some breathing room.
		return string::format(
			" {}{}{}###{}",
			Icon ? Icon : "",
			Icon ? " " : "",
			Title,
			WindowId.c_str());
	}
}

ImGuiPanel::ImGuiPanel(const char* Title, const char* Icon, const ImGuiWidget* Parent, int32_t WindowsFlags, const char* Id)
	: ImGuiWidget(Title, Parent)
	, WindowFlags(WindowsFlags | ImGuiWindowFlags_NoCollapse)
	, Title(Title)
	, TitleWithIcon(MakeWindowName(Title, Icon, Id))
{
}

void ImGuiPanel::Draw()
{
	const ImGuiUIStyle& UiStyle = ImGuiUIStyle::Get();
	const float UiScale = ImGui::GetFontSize() / UiStyle.UiScaleReferenceFontSize;
	const float TabPaddingY = std::max(0.0f, (UiStyle.PanelHeaderHeight * UiScale - ImGui::GetFontSize()) * 0.5f);
	/// Begin() computes the window's reserved title-bar height separately from the tab bar.
	/// Use the same temporary padding here so the panel content starts below the taller tabs,
	/// then restore normal widget padding before drawing the panel body.
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, TabPaddingY));
	const bool bOpen = ImGui::Begin(TitleWithIcon.c_str(), nullptr, WindowFlags);
	ImGui::PopStyleVar();
	/// Panels are managed by the editor layout; do not expose a per-tab close button.
	if (bOpen)
	{
		OnDraw();
	}
	ImGui::End();
}

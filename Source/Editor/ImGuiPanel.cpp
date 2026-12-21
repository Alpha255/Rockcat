#include "Editor/ImGuiPanel.h"
#include <imgui/imgui.h>

namespace
{
	string MakeWindowName(const char* Title, const char* Icon, const char* Id)
	{
		const string WindowId = Id ? string(Id) : string(Title).lowercase();
		return string::format(
			"{}{}{}###{}",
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
	if (ImGui::Begin(TitleWithIcon.c_str(), &Show, WindowFlags))
	{
		OnDraw();
	}
	ImGui::End();
}

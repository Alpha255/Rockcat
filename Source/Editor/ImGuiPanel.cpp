#include "Editor/ImGuiPanel.h"
#include <imgui/imgui.h>

ImGuiPanel::ImGuiPanel(const char* Title, const char* Icon, const ImGuiWidget* Parent, int32_t WindowsFlags)
	: ImGuiWidget(Title, Parent)
	, WindowFlags(WindowsFlags | ImGuiWindowFlags_NoCollapse)
	, Title(Title)
	, TitleWithIcon(string::format("{}{}{}###{}", Icon ? Icon : "", Icon ? " " : "", Title, string(Title).lowercase().c_str()))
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

#include "Editor/ImGuiExtensions.h"
#include "Editor/ImGuiConfiguration.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/ImGuiUIStyle.h"

namespace ImGui
{
	void DrawItemActivityOutline(float Rounding, bool DrawWhenInactive)
	{
		const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
		IImGuiDrawList& DrawList = ImGuiDrawList::Get();
		const ImRect ExpandedRect(
			ImGui::GetItemRectMin() - Ui.Chrome.OutlineExpand,
			ImGui::GetItemRectMax() + Ui.Chrome.OutlineExpand);
		
		if (ImGui::IsItemHovered() && !ImGui::IsItemActive())
		{
			DrawList.StrokeRect(
				ExpandedRect.Min,
				ExpandedRect.Max,
				ImGui::GetColorU32(Ui.Palette.OutlineHover),
				Rounding,
				Ui.Chrome.OutlineThickness);
		}
		
		if (ImGui::IsItemActive())
		{
			DrawList.StrokeRect(ExpandedRect.Min, ExpandedRect.Max, ImGui::GetColorU32(Ui.Palette.OutlineActive), Rounding);
		}
		else if (!ImGui::IsItemHovered() && DrawWhenInactive)
		{
			DrawList.StrokeRect(
				ExpandedRect.Min,
				ExpandedRect.Max,
				ImGui::GetColorU32(Ui.Palette.OutlineInactive),
				Rounding);
		}
	}

	void DrawToolTip(const char* Tip)
	{
		const float Padding = ImGuiUIStyle::Get().Chrome.TooltipPadding;
		IMGUI_SCOPED_STYLE(ImGuiStyleVar_WindowPadding, Math::Vector2(Padding, Padding));

		if (ImGui::IsItemHovered())
		{
			ImGui::BeginTooltip();
			ImGui::TextUnformatted(Tip);
			ImGui::EndTooltip();
		}
	}

	std::string AddLabelStressline(const char* Label)
	{
		std::string NewLabel;
		ImGuiWindow* Window = GetCurrentWindow();
		if (Window->SkipItems)
		{
			return NewLabel;
		}

		ImGuiContext& Context = *ImGui::GetCurrentContext();
		ImVec2 Pos = Window->DC.CursorPos;

		std::string MenuLabel(Label);
		NewLabel.reserve(MenuLabel.size());
		size_t Index = 0u;
		for (auto Char : MenuLabel)
		{
			if (Char == '^')
			{
				if (Index > 0u)
				{
					ImVec2 TextSize = ImGui::CalcTextSize(NewLabel.c_str(), NewLabel.c_str() + Index - 1u, true);
					ImVec2 CharSize = ImGui::CalcTextSize(Label + Index - 1u, Label + Index, true);

					const ImVec4& LineColor = ImGui::IsItemActivated() ? Context.Style.Colors[ImGuiCol_Text] : Context.Style.Colors[ImGuiCol_TextDisabled];
					float LineY = TextSize.y + Pos.y;
					const ImGuiChromeStyle& Chrome = ImGuiUIStyle::Get().Chrome;
					ImGuiDrawList::Get().DrawLine(
						ImVec2(Pos.x + TextSize.x, LineY),
						ImVec2(Pos.x + TextSize.x + CharSize.x * Chrome.StressLineWidthFactor, LineY),
						ImGui::GetColorU32(LineColor),
						Chrome.StressLineThickness);
				}
			}
			else
			{
				NewLabel.append(1u, Char);
				++Index;
			}
		}
		NewLabel.append(1u, '\0');

		return NewLabel;
	}

	bool BeginMenuWithStress(const char* Label, bool Enabled)
	{
		auto NewLabel = AddLabelStressline(Label);
		return ImGui::BeginMenu(NewLabel.empty() ? Label : NewLabel.c_str(), Enabled);
	}

	bool MenuItemWithStress(const char* Label, const char* Shortcut, bool Selected, bool Enabled)
	{
		auto NewLabel = AddLabelStressline(Label);
		return ImGui::MenuItem(NewLabel.empty() ? Label : NewLabel.c_str(), Shortcut, Selected, Enabled);
	}
}

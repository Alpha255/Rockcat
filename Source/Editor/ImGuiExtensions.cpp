#include "Editor/ImGuiExtensions.h"
#include "Editor/ImGuiConfiguration.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/ImGuiUIStyle.h"

#include <algorithm>
#include <cmath>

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

	bool SearchInputWithIcon(const char* Id, const char* Hint, const char* Icon, char* Buffer, int BufferSize, float Width)
	{
		const ImGuiStyle& Style = ImGui::GetStyle();
		const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
		const float FontSize = ImGui::GetFontSize();
		const float UiScale = FontSize / Ui.UiScaleReferenceFontSize;
		const float SearchHeight = std::max(Ui.AssetBrowser.ViewControlButtonSize, Ui.AssetBrowser.TextBarHeight) * UiScale;
		const float SearchRounding = Ui.AssetBrowser.SearchRoundingScale * UiScale;
		const float SearchPaddingY = std::max(0.0f, (SearchHeight - FontSize) * 0.5f);
		const float SearchIconSize = FontSize * 0.9f;
		const float SearchIconInset = Style.FramePadding.x + UiScale;
		const float SearchIconWidth = ImGui::GetFont()->CalcTextSizeA(SearchIconSize, FLT_MAX, 0.0f, Icon).x;
		const float SearchTextPaddingX = SearchIconInset + SearchIconWidth + Style.ItemSpacing.x;

		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(SearchTextPaddingX, SearchPaddingY));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, SearchRounding);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, Ui.Palette.FieldBackground);
		ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Ui.Palette.FieldBackground);
		ImGui::PushStyleColor(ImGuiCol_FrameBgActive, Ui.Palette.FieldBackground);
		ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, Ui.Palette.Accent);
		ImGui::SetNextItemWidth(Width);
		const bool Changed = ImGui::InputTextWithHint(Id, Hint, Buffer, BufferSize);
		const bool SearchActive = ImGui::IsItemActive();
		const bool SearchHovered = ImGui::IsItemHovered();
		const ImVec2 SearchMin = ImGui::GetItemRectMin();
		const ImVec2 SearchMax = ImGui::GetItemRectMax();
		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar(3);

		IImGuiDrawList& DrawList = ImGuiDrawList::Get();
		const ImVec4& BorderColor = SearchActive
			? Ui.Palette.AccentHovered
			: (SearchHovered ? Ui.Palette.Accent : Ui.Palette.WidgetBackground);
		DrawList.StrokeRect(SearchMin, SearchMax, ImGui::GetColorU32(BorderColor), SearchRounding, Ui.AssetBrowser.PathBorderThickness);

		ImFont* Font = ImGui::GetFont();
		ImFontBaked* Baked = Font->GetFontBaked(SearchIconSize);
		if (Baked)
		{
			unsigned int Codepoint = 0u;
			ImTextCharFromUtf8(&Codepoint, Icon, nullptr);
			ImFontGlyph* Glyph = Baked->FindGlyph(static_cast<ImWchar>(Codepoint));
			if (Glyph && Glyph->Visible)
			{
				const float GlyphScale = SearchIconSize / Baked->Size;
				const ImVec2 IconCenter(SearchMin.x + SearchIconInset + SearchIconWidth * 0.5f, (SearchMin.y + SearchMax.y) * 0.5f);
				const ImVec2 IconPos(
					std::floor(IconCenter.x - (Glyph->X0 + Glyph->X1) * 0.5f * GlyphScale + 0.5f),
					std::floor(IconCenter.y - (Glyph->Y0 + Glyph->Y1) * 0.5f * GlyphScale + 0.5f));
				const ImVec4& IconColor = (SearchActive || SearchHovered) ? Ui.Palette.White : Ui.Palette.Text;
				DrawList.DrawText(Font, SearchIconSize, IconPos, ImGui::GetColorU32(IconColor), Icon);
			}
		}

		return Changed;
	}
}

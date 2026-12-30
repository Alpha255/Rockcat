#include "Editor/ImGuiExtensions.h"
#include "Editor/ImGuiConfiguration.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/ImGuiUIStyle.h"
#include "Editor/Icons/Icons.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr float BlenderCheckboxRoundness = 0.2f;

	ImU32 GetBlenderCheckboxFillColor(const ImGuiUIPalette& Palette, bool Value, bool Hovered, bool Held)
	{
		return ImGui::GetColorU32(
			Held
				? (Value ? Palette.AccentActive : Palette.WidgetDark)
				: (Hovered
					? (Value ? Palette.AccentHovered : Palette.WidgetHovered)
					: (Value ? Palette.Accent : Palette.WidgetBackground)));
	}

	/// Blender 4.2-5.0's ROUNDBOX_TRIA_CHECK shader (gpu_shader_2D_widget_base_vert.glsl)
	/// draws the checkmark as two rotated rounded bars using an SDF. These six points are the
	/// silhouette of the union of those bars, normalized to the checkbox height with the origin
	/// at the checkbox center and Y pointing down.
	static constexpr float BlenderCheckMarkVertices[6][2] =
	{
		{ 0.24935f, -0.27153f },
		{ 0.34034f, -0.19520f },
		{ -0.04681f, 0.26625f },
		{ -0.30028f, 0.05359f },
		{ -0.22394f, -0.03740f },
		{ -0.06146f, 0.09892f },
	};

	void DrawBlenderCheckMark(IImGuiDrawList& DrawList, const ImVec2& Center, float BoxSize, ImU32 Color)
	{
		ImVec2 Points[6];
		for (int Index = 0; Index < 6; ++Index)
		{
			Points[Index] = ImVec2(
				Center.x + BlenderCheckMarkVertices[Index][0] * BoxSize,
				Center.y + BlenderCheckMarkVertices[Index][1] * BoxSize);
		}
		DrawList.FillConcavePolygon(Points, 6, Color);
	}

	void DrawBlenderCheckboxBox(
		IImGuiDrawList& DrawList,
		const ImVec2& BoxMin,
		const ImVec2& BoxMax,
		float Rounding,
		ImU32 FillColor,
		ImU32 OutlineColor)
	{
		/// Draw the outline as a filled rounded box and place the fill inside it. A separate
		/// stroked rectangle adds a second anti-aliased edge at the corners, which makes them
		/// look thicker and uneven at checkbox sizes.
		constexpr float Border = 1.0f;
		DrawList.FillRect(BoxMin, BoxMax, OutlineColor, Rounding);
		const float InnerRounding =
			std::max(0.0f, Rounding - Border * 2.0f * BlenderCheckboxRoundness);
		DrawList.FillRect(
			ImVec2(BoxMin.x + Border, BoxMin.y + Border),
			ImVec2(BoxMax.x - Border, BoxMax.y - Border),
			FillColor,
			InnerRounding);
	}
}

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

	bool BlenderCheckbox(const char* Label, bool& Value)
	{
		const ImGuiUIStyle& UiStyle = ImGuiUIStyle::Get();
		const ImGuiUIPalette& Palette = UiStyle.Palette;
		const float FrameHeight = ImGui::GetFrameHeight();
		const float BoxSize = ImGui::GetFontSize() * UiStyle.Checkbox.BoxSizeScale;
		const float LabelSpacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const ImVec2 LabelSize = ImGui::CalcTextSize(Label);
		const ImVec2 Start = ImGui::GetCursorScreenPos();
		const float Width = BoxSize + LabelSpacing + LabelSize.x;

		const bool Pressed = ImGui::InvisibleButton(Label, ImVec2(Width, FrameHeight));
		if (Pressed)
		{
			Value = !Value;
		}

		const bool Hovered = ImGui::IsItemHovered();
		const ImVec2 BoxMin(Start.x, Start.y + (FrameHeight - BoxSize) * 0.5f);
		const ImVec2 BoxMax(BoxMin.x + BoxSize, BoxMin.y + BoxSize);
		IImGuiDrawList& DrawList = ImGuiDrawList::Get();
		const bool Held = ImGui::IsItemActive();
		const ImU32 BoxColor = GetBlenderCheckboxFillColor(Palette, Value, Hovered, Held);
		/// Blender uses a corner radius proportional to the checkbox height. A fixed radius
		/// becomes almost square at larger sizes.
		const float Rounding = BoxSize * BlenderCheckboxRoundness;
		DrawBlenderCheckboxBox(
			DrawList,
			BoxMin,
			BoxMax,
			Rounding,
			BoxColor,
			ImGui::GetColorU32(Palette.WidgetDark));

		if (Value)
		{
			ImFont* Font = ImGui::GetFont();
			const float CheckSize = BoxSize * UiStyle.Checkbox.CheckScale;
			const ImVec2 CheckTextSize = Font->CalcTextSizeA(CheckSize, FLT_MAX, 0.0f, ICON_BLENDER_CHECKMARK);
			DrawList.DrawText(
				Font,
				CheckSize,
				ImVec2(BoxMin.x + (BoxSize - CheckTextSize.x) * 0.5f, BoxMin.y + (BoxSize - CheckTextSize.y) * 0.5f),
				ImGui::GetColorU32(Palette.White),
				ICON_BLENDER_CHECKMARK);
		}

		const ImVec4 UncheckedLabelColor(0.6f, 0.6f, 0.6f, 1.0f);
		DrawList.DrawText(
			ImVec2(Start.x + BoxSize + LabelSpacing, Start.y + (FrameHeight - LabelSize.y) * 0.5f),
			ImGui::GetColorU32(Value ? Palette.White : UncheckedLabelColor),
			Label);
		return Pressed;
	}

	bool BlenderCheckBox2(const char* Label, bool& Value)
	{
		const ImGuiUIStyle& UiStyle = ImGuiUIStyle::Get();
		const ImGuiUIPalette& Palette = UiStyle.Palette;
		const float FrameHeight = ImGui::GetFrameHeight();
		const float BoxSize = ImGui::GetFontSize() * UiStyle.Checkbox.BoxSizeScale;
		const float LabelSpacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const ImVec2 LabelSize = ImGui::CalcTextSize(Label);
		const ImVec2 Start = ImGui::GetCursorScreenPos();
		const float Width = BoxSize + LabelSpacing + LabelSize.x;

		const bool Pressed = ImGui::InvisibleButton(Label, ImVec2(Width, FrameHeight));
		if (Pressed)
		{
			Value = !Value;
		}

		const bool Hovered = ImGui::IsItemHovered();
		const ImVec2 BoxMin(Start.x, Start.y + (FrameHeight - BoxSize) * 0.5f);
		const ImVec2 BoxMax(BoxMin.x + BoxSize, BoxMin.y + BoxSize);
		IImGuiDrawList& DrawList = ImGuiDrawList::Get();
		const bool Held = ImGui::IsItemActive();
		const ImU32 BoxColor = GetBlenderCheckboxFillColor(Palette, Value, Hovered, Held);
		/// widget_optionbut() uses wcol_option.roundness (0.2 in Blender's default theme)
		/// relative to the height of the checkbox rectangle.
		const float Rounding = BoxSize * BlenderCheckboxRoundness;

		DrawBlenderCheckboxBox(
			DrawList,
			BoxMin,
			BoxMax,
			Rounding,
			BoxColor,
			ImGui::GetColorU32(Palette.WidgetDark));
		if (Value)
		{
			DrawBlenderCheckMark(
				DrawList,
				ImVec2(BoxMin.x + BoxSize * 0.5f, BoxMin.y + BoxSize * 0.5f),
				BoxSize,
				ImGui::GetColorU32(Palette.White));
		}

		const ImVec4 UncheckedLabelColor(0.6f, 0.6f, 0.6f, 1.0f);
		DrawList.DrawText(
			ImVec2(Start.x + BoxSize + LabelSpacing, Start.y + (FrameHeight - LabelSize.y) * 0.5f),
			ImGui::GetColorU32(Value ? Palette.White : UncheckedLabelColor),
			Label);
		return Pressed;
	}

	bool BlenderCheckBox2Svg(const char* Label, bool& Value, const BlenderCheckBoxIcons& Icons)
	{
		if (!Icons.Texture._TexData && Icons.Texture._TexID == ImTextureID_Invalid)
		{
			return BlenderCheckbox(Label, Value);
		}

		const ImGuiUIStyle& UiStyle = ImGuiUIStyle::Get();
		const ImGuiUIPalette& Palette = UiStyle.Palette;
		const float FrameHeight = ImGui::GetFrameHeight();
		const float BoxSize = ImGui::GetFontSize() * UiStyle.Checkbox.BoxSizeScale;
		const float LabelSpacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const ImVec2 LabelSize = ImGui::CalcTextSize(Label);
		const ImVec2 Start = ImGui::GetCursorScreenPos();
		const float Width = BoxSize + LabelSpacing + LabelSize.x;

		const bool Pressed = ImGui::InvisibleButton(Label, ImVec2(Width, FrameHeight));
		if (Pressed)
		{
			Value = !Value;
		}

		const bool Hovered = ImGui::IsItemHovered();
		const ImVec2 BoxMin(Start.x, Start.y + (FrameHeight - BoxSize) * 0.5f);
		const ImVec2 BoxMax(BoxMin.x + BoxSize, BoxMin.y + BoxSize);
		IImGuiDrawList& DrawList = ImGuiDrawList::Get();
		const bool Held = ImGui::IsItemActive();
		const ImU32 BoxColor = GetBlenderCheckboxFillColor(Palette, Value, Hovered, Held);
		/// Layer the generated masks: a dark outer box, the state-colored inner box (with a
		/// check cutout when checked), and a white checkmark on top. This avoids drawing a
		/// separate stroked outline and its extra anti-aliased edge at the corners.
		const ImVec2 InnerMin(BoxMin.x + 1.0f, BoxMin.y + 1.0f);
		const ImVec2 InnerMax(BoxMax.x - 1.0f, BoxMax.y - 1.0f);
		DrawList.DrawImage(
			Icons.Texture,
			BoxMin,
			BoxMax,
			Icons.UncheckedUvMin,
			Icons.UncheckedUvMax,
			ImGui::GetColorU32(Palette.WidgetDark));
		if (Value)
		{
			DrawList.DrawImage(
				Icons.Texture,
				InnerMin,
				InnerMax,
				Icons.CheckedUvMin,
				Icons.CheckedUvMax,
				BoxColor);
			DrawList.DrawImage(
				Icons.Texture,
				BoxMin,
				BoxMax,
				Icons.CheckmarkUvMin,
				Icons.CheckmarkUvMax,
				ImGui::GetColorU32(Palette.White));
		}
		else
		{
			DrawList.DrawImage(
				Icons.Texture,
				InnerMin,
				InnerMax,
				Icons.UncheckedUvMin,
				Icons.UncheckedUvMax,
				BoxColor);
		}

		const ImVec4 UncheckedLabelColor(0.6f, 0.6f, 0.6f, 1.0f);
		DrawList.DrawText(
			ImVec2(Start.x + BoxSize + LabelSpacing, Start.y + (FrameHeight - LabelSize.y) * 0.5f),
			ImGui::GetColorU32(Value ? Palette.White : UncheckedLabelColor),
			Label);
		return Pressed;
	}
}

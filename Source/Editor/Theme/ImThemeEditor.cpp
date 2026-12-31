#include "Editor/Theme/ImThemeEditor.h"
#include "Editor/Theme/ImTheme.h"

namespace
{
	constexpr ImGuiColorEditFlags ThemeColorEditFlags =
		ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf;

	bool DrawColor(const char* Label, ImVec4& Color)
	{
		return ImGui::ColorEdit4(Label, &Color.x, ThemeColorEditFlags);
	}

	bool DrawSliderFloat(const char* Label, float& Value, float Min, float Max, const char* Format = "%.3f")
	{
		return ImGui::SliderFloat(Label, &Value, Min, Max, Format);
	}

	bool DrawDragFloat(const char* Label, float& Value, float Speed, float Min, float Max, const char* Format = "%.3f")
	{
		return ImGui::DragFloat(Label, &Value, Speed, Min, Max, Format);
	}

	bool DrawSliderFloat2(const char* Label, ImVec2& Value, float Min, float Max, const char* Format = "%.2f")
	{
		return ImGui::SliderFloat2(Label, &Value.x, Min, Max, Format);
	}

	bool DrawDragFloat2(const char* Label, ImVec2& Value, float Speed, float Min, float Max, const char* Format = "%.2f")
	{
		return ImGui::DragFloat2(Label, &Value.x, Speed, Min, Max, Format);
	}

	bool DrawTooltipFlags(const char* Id, ImGuiHoveredFlags& Flags)
	{
		bool Changed = false;
		ImGui::PushID(Id);
		Changed |= ImGui::CheckboxFlags("DelayNone", reinterpret_cast<int*>(&Flags), ImGuiHoveredFlags_DelayNone);
		Changed |= ImGui::CheckboxFlags("DelayShort", reinterpret_cast<int*>(&Flags), ImGuiHoveredFlags_DelayShort);
		Changed |= ImGui::CheckboxFlags("DelayNormal", reinterpret_cast<int*>(&Flags), ImGuiHoveredFlags_DelayNormal);
		Changed |= ImGui::CheckboxFlags("Stationary", reinterpret_cast<int*>(&Flags), ImGuiHoveredFlags_Stationary);
		Changed |= ImGui::CheckboxFlags("NoSharedDelay", reinterpret_cast<int*>(&Flags), ImGuiHoveredFlags_NoSharedDelay);
		ImGui::PopID();
		return Changed;
	}
}

bool ImThemeEditor::Draw(ImTheme& Theme, bool* bOpen)
{
	bool Changed = false;

	ImGui::SetNextWindowSize(ImVec2(560.0f, 720.0f), ImGuiCond_FirstUseEver);
	if (!ImGui::Begin("Theme Editor###ImThemeEditor", bOpen))
	{
		ImGui::End();
		return false;
	}

	ImGuiStyle& Style = Theme;

	if (Theme.Name.empty())
	{
		ImGui::TextUnformatted("Theme: (unnamed)");
	}
	else
	{
		ImGui::Text("Theme: %s", Theme.Name.c_str());
	}
	ImGui::SameLine();
	ImGui::TextDisabled("Changes apply live and are saved with the theme file.");

	ImGui::PushItemWidth(ImGui::GetWindowWidth() * 0.55f);
	if (ImGui::BeginTabBar("##ImThemeEditorTabs"))
	{
		if (ImGui::BeginTabItem("General"))
		{
			ImGui::SeparatorText("Editor Layout");
			Changed |= DrawSliderFloat("UiScaleReferenceFontSize", Theme.UiScaleReferenceFontSize, 8.0f, 48.0f, "%.1f");
			Changed |= DrawDragFloat("PanelHeaderHeight", Theme.PanelHeaderHeight, 0.5f, 0.0f, 200.0f, "%.1f");
			Changed |= DrawDragFloat("BottomTabWidth", Theme.BottomTabWidth, 1.0f, 0.0f, 1000.0f, "%.1f");
			Changed |= DrawDragFloat("BottomTabSpacing", Theme.BottomTabSpacing, 0.1f, 0.0f, 50.0f, "%.2f");

			ImGui::SeparatorText("ImGui Style - General");
			Changed |= DrawSliderFloat("Alpha", Style.Alpha, 0.0f, 1.0f, "%.2f");
			Changed |= DrawSliderFloat("DisabledAlpha", Style.DisabledAlpha, 0.0f, 1.0f, "%.2f");
			Changed |= ImGui::Checkbox("AntiAliasedLines", &Style.AntiAliasedLines);
			Changed |= ImGui::Checkbox("AntiAliasedLinesUseTex", &Style.AntiAliasedLinesUseTex);
			Changed |= ImGui::Checkbox("AntiAliasedFill", &Style.AntiAliasedFill);
			Changed |= DrawDragFloat("CurveTessellationTol", Style.CurveTessellationTol, 0.01f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("CircleTessellationMaxError", Style.CircleTessellationMaxError, 0.01f, 0.0f, 2.0f);
			Changed |= DrawDragFloat("MouseCursorScale", Style.MouseCursorScale, 0.01f, 0.1f, 4.0f);
			Changed |= DrawDragFloat("HoverStationaryDelay", Style.HoverStationaryDelay, 0.005f, 0.0f, 2.0f);
			Changed |= DrawDragFloat("HoverDelayShort", Style.HoverDelayShort, 0.005f, 0.0f, 2.0f);
			Changed |= DrawDragFloat("HoverDelayNormal", Style.HoverDelayNormal, 0.005f, 0.0f, 2.0f);

			if (ImGui::TreeNodeEx("HoverFlagsForTooltipMouse", ImGuiTreeNodeFlags_DefaultOpen))
			{
				Changed |= DrawTooltipFlags("Mouse", Style.HoverFlagsForTooltipMouse);
				ImGui::TreePop();
			}
			if (ImGui::TreeNodeEx("HoverFlagsForTooltipNav", ImGuiTreeNodeFlags_DefaultOpen))
			{
				Changed |= DrawTooltipFlags("Nav", Style.HoverFlagsForTooltipNav);
				ImGui::TreePop();
			}

			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Style Sizes"))
		{
			ImGui::SeparatorText("Windows");
			Changed |= DrawSliderFloat2("WindowPadding", Style.WindowPadding, 0.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat("WindowRounding", Style.WindowRounding, 0.0f, 12.0f, "%.0f");
			Changed |= DrawSliderFloat("WindowBorderSize", Style.WindowBorderSize, 0.0f, 4.0f, "%.1f");
			Changed |= DrawDragFloat2("WindowMinSize", Style.WindowMinSize, 1.0f, 0.0f, 1024.0f, "%.0f");
			Changed |= DrawSliderFloat2("WindowTitleAlign", Style.WindowTitleAlign, 0.0f, 1.0f, "%.2f");
			{
				int Position = static_cast<int>(Style.WindowMenuButtonPosition) + 1;
				if (ImGui::Combo("WindowMenuButtonPosition", &Position, "None\0Left\0Right\0"))
				{
					Style.WindowMenuButtonPosition = static_cast<ImGuiDir>(Position - 1);
					Changed = true;
				}
			}
			Changed |= DrawSliderFloat("ChildRounding", Style.ChildRounding, 0.0f, 12.0f, "%.0f");
			Changed |= DrawSliderFloat("ChildBorderSize", Style.ChildBorderSize, 0.0f, 4.0f, "%.1f");
			Changed |= DrawSliderFloat("PopupRounding", Style.PopupRounding, 0.0f, 12.0f, "%.0f");
			Changed |= DrawSliderFloat("PopupBorderSize", Style.PopupBorderSize, 0.0f, 4.0f, "%.1f");

			ImGui::SeparatorText("Frames");
			Changed |= DrawSliderFloat2("FramePadding", Style.FramePadding, 0.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat("FrameRounding", Style.FrameRounding, 0.0f, 12.0f, "%.0f");
			Changed |= DrawSliderFloat("FrameBorderSize", Style.FrameBorderSize, 0.0f, 4.0f, "%.1f");
			Changed |= DrawSliderFloat2("ItemSpacing", Style.ItemSpacing, 0.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat2("ItemInnerSpacing", Style.ItemInnerSpacing, 0.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat2("CellPadding", Style.CellPadding, 0.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat2("TouchExtraPadding", Style.TouchExtraPadding, 0.0f, 10.0f, "%.0f");
			Changed |= DrawSliderFloat("IndentSpacing", Style.IndentSpacing, 0.0f, 30.0f, "%.0f");
			Changed |= DrawSliderFloat("ColumnsMinSpacing", Style.ColumnsMinSpacing, 0.0f, 20.0f, "%.0f");

			ImGui::SeparatorText("Scrollbar & Sliders");
			Changed |= DrawSliderFloat("ScrollbarSize", Style.ScrollbarSize, 1.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat("ScrollbarRounding", Style.ScrollbarRounding, 0.0f, 12.0f, "%.0f");
			Changed |= DrawSliderFloat("GrabMinSize", Style.GrabMinSize, 1.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat("GrabRounding", Style.GrabRounding, 0.0f, 12.0f, "%.0f");
			Changed |= DrawSliderFloat("LogSliderDeadzone", Style.LogSliderDeadzone, 0.0f, 12.0f, "%.0f");

			ImGui::SeparatorText("Tabs");
			Changed |= DrawSliderFloat("TabRounding", Style.TabRounding, 0.0f, 12.0f, "%.0f");
			Changed |= DrawSliderFloat("TabBorderSize", Style.TabBorderSize, 0.0f, 4.0f, "%.1f");
			Changed |= DrawDragFloat(
				"TabCloseButtonMinWidthSelected",
				Style.TabCloseButtonMinWidthSelected,
				0.5f,
				-1.0f,
				100.0f,
				Style.TabCloseButtonMinWidthSelected < 0.0f ? "%.0f (Always)" : "%.0f");
			Changed |= DrawDragFloat(
				"TabCloseButtonMinWidthUnselected",
				Style.TabCloseButtonMinWidthUnselected,
				0.5f,
				-1.0f,
				100.0f,
				Style.TabCloseButtonMinWidthUnselected < 0.0f ? "%.0f (Always)" : "%.0f");
			Changed |= DrawSliderFloat("TabBarBorderSize", Style.TabBarBorderSize, 0.0f, 4.0f, "%.1f");
			Changed |= DrawSliderFloat("TabBarOverlineSize", Style.TabBarOverlineSize, 0.0f, 3.0f, "%.1f");

			ImGui::SeparatorText("Tables");
			Changed |= ImGui::SliderAngle("TableAngledHeadersAngle", &Style.TableAngledHeadersAngle, -50.0f, 50.0f);
			Changed |= DrawSliderFloat2("TableAngledHeadersTextAlign", Style.TableAngledHeadersTextAlign, 0.0f, 1.0f, "%.2f");

			ImGui::SeparatorText("Widgets");
			{
				int Position = static_cast<int>(Style.ColorButtonPosition);
				if (ImGui::Combo("ColorButtonPosition", &Position, "Left\0Right\0"))
				{
					Style.ColorButtonPosition = static_cast<ImGuiDir>(Position);
					Changed = true;
				}
			}
			Changed |= DrawSliderFloat2("ButtonTextAlign", Style.ButtonTextAlign, 0.0f, 1.0f, "%.2f");
			Changed |= DrawSliderFloat2("SelectableTextAlign", Style.SelectableTextAlign, 0.0f, 1.0f, "%.2f");
			Changed |= DrawSliderFloat("SeparatorTextBorderSize", Style.SeparatorTextBorderSize, 0.0f, 10.0f, "%.0f");
			Changed |= DrawSliderFloat2("SeparatorTextAlign", Style.SeparatorTextAlign, 0.0f, 1.0f, "%.2f");
			Changed |= DrawSliderFloat2("SeparatorTextPadding", Style.SeparatorTextPadding, 0.0f, 40.0f, "%.0f");

			ImGui::SeparatorText("Misc");
			Changed |= DrawSliderFloat2("DisplayWindowPadding", Style.DisplayWindowPadding, 0.0f, 30.0f, "%.0f");
			Changed |= DrawSliderFloat2("DisplaySafeAreaPadding", Style.DisplaySafeAreaPadding, 0.0f, 30.0f, "%.0f");
			Changed |= DrawSliderFloat("DockingSeparatorSize", Style.DockingSeparatorSize, 0.0f, 12.0f, "%.0f");

			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Style Colors"))
		{
			ImGui::BeginChild("##ImGuiStyleColors", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_AlwaysVerticalScrollbar);
			for (int Index = 0; Index < ImGuiCol_COUNT; ++Index)
			{
				ImGui::PushID(Index);
				Changed |= ImGui::ColorEdit4(ImGui::GetStyleColorName(Index), &Style.Colors[Index].x, ThemeColorEditFlags);
				ImGui::PopID();
			}
			ImGui::EndChild();
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Palette"))
		{
			ImGui::BeginChild("##PaletteColors", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_AlwaysVerticalScrollbar);
			ImPalette& Palette = Theme.Palette;
			Changed |= DrawColor("Accent", Palette.Accent);
			Changed |= DrawColor("AccentHovered", Palette.AccentHovered);
			Changed |= DrawColor("AccentActive", Palette.AccentActive);
			Changed |= DrawColor("PanelHeaderBackground", Palette.PanelHeaderBackground);
			Changed |= DrawColor("MenuBackground", Palette.MenuBackground);
			Changed |= DrawColor("WidgetBackground", Palette.WidgetBackground);
			Changed |= DrawColor("WidgetHovered", Palette.WidgetHovered);
			Changed |= DrawColor("WidgetDark", Palette.WidgetDark);
			Changed |= DrawColor("Text", Palette.Text);
			Changed |= DrawColor("TextMuted", Palette.TextMuted);
			Changed |= DrawColor("TextDisabled", Palette.TextDisabled);
			Changed |= DrawColor("NavigationDisabled", Palette.NavigationDisabled);
			Changed |= DrawColor("Border", Palette.Border);
			Changed |= DrawColor("Separator", Palette.Separator);
			Changed |= DrawColor("ListBackground", Palette.ListBackground);
			Changed |= DrawColor("ListRowA", Palette.ListRowA);
			Changed |= DrawColor("ListRowB", Palette.ListRowB);
			Changed |= DrawColor("TableHeader", Palette.TableHeader);
			Changed |= DrawColor("FolderTint", Palette.FolderTint);
			Changed |= DrawColor("FieldBackground", Palette.FieldBackground);
			Changed |= DrawColor("LogBackground", Palette.LogBackground);
			Changed |= DrawColor("White", Palette.White);
			Changed |= DrawColor("ScrollbarBackground", Palette.ScrollbarBackground);
			Changed |= DrawColor("ViewportBackground", Palette.ViewportBackground);
			Changed |= DrawColor("SceneHeaderBackground", Palette.SceneHeaderBackground);
			Changed |= DrawColor("SceneHeaderBorder", Palette.SceneHeaderBorder);
			Changed |= DrawColor("SceneBorder", Palette.SceneBorder);
			Changed |= DrawColor("SceneButton", Palette.SceneButton);
			Changed |= DrawColor("SceneButtonHovered", Palette.SceneButtonHovered);
			Changed |= DrawColor("SceneButtonActive", Palette.SceneButtonActive);
			Changed |= DrawColor("SceneHeader", Palette.SceneHeader);
			Changed |= DrawColor("ScenePopup", Palette.ScenePopup);
			Changed |= DrawColor("SceneFrame", Palette.SceneFrame);
			Changed |= DrawColor("SceneFrameHovered", Palette.SceneFrameHovered);
			Changed |= DrawColor("SceneFrameActive", Palette.SceneFrameActive);
			Changed |= DrawColor("SceneSeparator", Palette.SceneSeparator);
			Changed |= DrawColor("SceneSecondaryText", Palette.SceneSecondaryText);
			Changed |= DrawColor("ViewLabelShadow", Palette.ViewLabelShadow);
			Changed |= DrawColor("ToolStripBackground", Palette.ToolStripBackground);
			Changed |= DrawColor("ToolHover", Palette.ToolHover);
			Changed |= DrawColor("ToolActive", Palette.ToolActive);
			Changed |= DrawColor("NavigatorHoverFill", Palette.NavigatorHoverFill);
			Changed |= DrawColor("GizmoAxisX", Palette.GizmoAxisX);
			Changed |= DrawColor("GizmoAxisY", Palette.GizmoAxisY);
			Changed |= DrawColor("GizmoAxisZ", Palette.GizmoAxisZ);
			Changed |= DrawColor("GizmoLabelShadow", Palette.GizmoLabelShadow);
			Changed |= DrawColor("OutlineHover", Palette.OutlineHover);
			Changed |= DrawColor("OutlineInactive", Palette.OutlineInactive);
			Changed |= DrawColor("OutlineActive", Palette.OutlineActive);
			ImGui::EndChild();
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Topbar"))
		{
			ImTopbarStyle& Topbar = Theme.Topbar;
			Changed |= DrawDragFloat("TopbarSectionSpacing", Topbar.TopbarSectionSpacing, 0.5f, 0.0f, 200.0f, "%.1f");
			Changed |= DrawDragFloat("TopbarSeparatorInset", Topbar.TopbarSeparatorInset, 0.5f, 0.0f, 100.0f, "%.1f");
			Changed |= DrawDragFloat("TopbarSeparatorWidth", Topbar.TopbarSeparatorWidth, 0.5f, 0.0f, 50.0f, "%.1f");
			Changed |= DrawDragFloat("TopbarSeparatorThickness", Topbar.TopbarSeparatorThickness, 0.1f, 0.0f, 20.0f, "%.2f");
			Changed |= DrawDragFloat("TopbarTabsSpacing", Topbar.TopbarTabsSpacing, 0.5f, 0.0f, 100.0f, "%.1f");
			Changed |= DrawDragFloat("TopbarTabsEndGap", Topbar.TopbarTabsEndGap, 0.5f, 0.0f, 100.0f, "%.1f");
			Changed |= DrawColor("TopbarSeparatorColor", Topbar.TopbarSeparatorColor);
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Menubar"))
		{
			ImMenubarStyle& Menubar = Theme.Menubar;
			Changed |= DrawColor("MenuBarBackground", Menubar.MenuBarBackground);
			Changed |= DrawColor("MenuBarText", Menubar.MenuBarText);
			Changed |= DrawColor("MenuBarTextDisabled", Menubar.MenuBarTextDisabled);
			Changed |= DrawColor("MenuHeader", Menubar.MenuHeader);
			Changed |= DrawColor("MenuHeaderHovered", Menubar.MenuHeaderHovered);
			Changed |= DrawColor("MenuHeaderActive", Menubar.MenuHeaderActive);
			Changed |= DrawColor("MenuPopupBackground", Menubar.MenuPopupBackground);
			Changed |= DrawColor("MenuFrameBackground", Menubar.MenuFrameBackground);
			Changed |= DrawColor("MenuFrameBackgroundHovered", Menubar.MenuFrameBackgroundHovered);
			Changed |= DrawColor("MenuFrameBackgroundActive", Menubar.MenuFrameBackgroundActive);
			Changed |= DrawColor("MenuBorder", Menubar.MenuBorder);
			Changed |= DrawColor("MenuSeparator", Menubar.MenuSeparator);
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Dock"))
		{
			ImDockStyle& Dock = Theme.Dock;
			Changed |= DrawSliderFloat2("PanelWindowPadding", Dock.PanelWindowPadding, 0.0f, 20.0f, "%.0f");
			Changed |= DrawSliderFloat("InspectorSplit", Dock.InspectorSplit, 0.0f, 1.0f, "%.3f");
			Changed |= DrawSliderFloat("BottomSplit", Dock.BottomSplit, 0.0f, 1.0f, "%.3f");
			Changed |= DrawSliderFloat("AssetBrowserSplit", Dock.AssetBrowserSplit, 0.0f, 1.0f, "%.3f");
			Changed |= DrawSliderFloat("DockSpaceWindowRounding", Dock.DockSpaceWindowRounding, 0.0f, 12.0f, "%.1f");
			Changed |= DrawSliderFloat("DockSpaceWindowBorderSize", Dock.DockSpaceWindowBorderSize, 0.0f, 4.0f, "%.1f");
			Changed |= DrawSliderFloat2("DockSpaceWindowPadding", Dock.DockSpaceWindowPadding, 0.0f, 20.0f, "%.0f");
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Tab"))
		{
			ImTabStyle& Tab = Theme.Tab;
			Changed |= DrawDragFloat("WorkspaceTabPaddingX", Tab.WorkspaceTabPaddingX, 0.5f, 0.0f, 100.0f, "%.1f");
			Changed |= DrawDragFloat("WorkspaceTabSpacing", Tab.WorkspaceTabSpacing, 0.5f, 0.0f, 100.0f, "%.1f");
			Changed |= DrawSliderFloat("WorkspaceTabRounding", Tab.WorkspaceTabRounding, 0.0f, 12.0f, "%.1f");
			Changed |= DrawColor("WorkspaceTabActiveBackground", Tab.WorkspaceTabActiveBackground);
			Changed |= DrawColor("WorkspaceTabHoveredBackground", Tab.WorkspaceTabHoveredBackground);
			Changed |= DrawColor("WorkspaceTabActiveText", Tab.WorkspaceTabActiveText);
			Changed |= DrawColor("WorkspaceTabHoveredText", Tab.WorkspaceTabHoveredText);
			Changed |= DrawColor("WorkspaceTabText", Tab.WorkspaceTabText);
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Checkbox"))
		{
			ImCheckboxStyle& Checkbox = Theme.Checkbox;
			Changed |= DrawSliderFloat("BoxSizeScale", Checkbox.BoxSizeScale, 0.1f, 4.0f, "%.2f");
			Changed |= DrawSliderFloat("CheckScale", Checkbox.CheckScale, 0.0f, 2.0f, "%.2f");
			Changed |= DrawSliderFloat("Rounding", Checkbox.Rounding, 0.0f, 12.0f, "%.1f");
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Asset Browser"))
		{
			ImAssetBrowserStyle& AssetBrowser = Theme.AssetBrowser;
			ImGui::SeparatorText("Tree & Splitter");
			Changed |= DrawDragFloat("ScrollbarWidthFactor", AssetBrowser.ScrollbarWidthFactor, 0.01f, 0.0f, 2.0f);
			Changed |= DrawDragFloat("SplitterWidthScale", AssetBrowser.SplitterWidthScale, 0.01f, 0.0f, 5.0f);
			Changed |= DrawDragFloat("MinTreeWidthScale", AssetBrowser.MinTreeWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("MinContentWidthScale", AssetBrowser.MinContentWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("DefaultTreeWidthScale", AssetBrowser.DefaultTreeWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawSliderFloat("DefaultTreeWidthFraction", AssetBrowser.DefaultTreeWidthFraction, 0.0f, 1.0f, "%.3f");
			Changed |= DrawDragFloat("SplitterActiveLineWidth", AssetBrowser.SplitterActiveLineWidth, 0.05f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("SplitterLineWidth", AssetBrowser.SplitterLineWidth, 0.05f, 0.0f, 10.0f);

			ImGui::SeparatorText("Search & View Controls");
			Changed |= DrawDragFloat("SearchMinWidthScale", AssetBrowser.SearchMinWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawSliderFloat("SearchWidthFraction", AssetBrowser.SearchWidthFraction, 0.0f, 1.0f, "%.3f");
			Changed |= DrawDragFloat("ViewControlButtonSize", AssetBrowser.ViewControlButtonSize, 0.5f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("TextBarHeight", AssetBrowser.TextBarHeight, 0.5f, 0.0f, 100.0f);
			Changed |= DrawSliderFloat("ViewControlIconSizeScale", AssetBrowser.ViewControlIconSizeScale, 0.0f, 3.0f, "%.2f");
			Changed |= DrawSliderFloat("ViewControlRoundingFactor", AssetBrowser.ViewControlRoundingFactor, 0.0f, 1.0f, "%.2f");
			Changed |= DrawDragFloat("ViewControlDividerInset", AssetBrowser.ViewControlDividerInset, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("ViewControlBorderThickness", AssetBrowser.ViewControlBorderThickness, 0.05f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("PopupRoundingScale", AssetBrowser.PopupRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("ViewOptionsLabelWidthScale", AssetBrowser.ViewOptionsLabelWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ViewOptionsItemSpacingY", AssetBrowser.ViewOptionsItemSpacingY, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("ViewOptionsPadding", AssetBrowser.ViewOptionsPadding, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ViewOptionsWidth", AssetBrowser.ViewOptionsWidth, 1.0f, 0.0f, 1000.0f);
			Changed |= DrawDragFloat("ViewOptionsPopupGap", AssetBrowser.ViewOptionsPopupGap, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("SelectionRoundingScale", AssetBrowser.SelectionRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("SearchRoundingScale", AssetBrowser.SearchRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("PathRoundingScale", AssetBrowser.PathRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("NavigationGapScale", AssetBrowser.NavigationGapScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawSliderFloat("NavigationGlyphScale", AssetBrowser.NavigationGlyphScale, 0.0f, 2.0f, "%.2f");

			ImGui::SeparatorText("Path Bar");
			Changed |= DrawDragFloat("PathTextPaddingXScale", AssetBrowser.PathTextPaddingXScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("PathClipInsetScale", AssetBrowser.PathClipInsetScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("PathSegmentPaddingXScale", AssetBrowser.PathSegmentPaddingXScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("PathSegmentPaddingYScale", AssetBrowser.PathSegmentPaddingYScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("PathSegmentRoundingScale", AssetBrowser.PathSegmentRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("PathSeparatorWidthScale", AssetBrowser.PathSeparatorWidthScale, 0.01f, 0.0f, 5.0f);
			Changed |= DrawDragFloat("PathSeparatorGapScale", AssetBrowser.PathSeparatorGapScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawSliderFloat("PathSeparatorHalfWidthScale", AssetBrowser.PathSeparatorHalfWidthScale, 0.0f, 2.0f, "%.2f");
			Changed |= DrawSliderFloat("PathSeparatorHalfHeightScale", AssetBrowser.PathSeparatorHalfHeightScale, 0.0f, 2.0f, "%.2f");
			Changed |= DrawDragFloat("PathSeparatorThicknessScale", AssetBrowser.PathSeparatorThicknessScale, 0.01f, 0.0f, 2.0f);
			Changed |= DrawDragFloat("PathHistoryItemSpacingScale", AssetBrowser.PathHistoryItemSpacingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("PathBorderThickness", AssetBrowser.PathBorderThickness, 0.05f, 0.0f, 10.0f);

			ImGui::SeparatorText("List / Vertical Layout");
			Changed |= DrawSliderFloat("ListItemHeightScale", AssetBrowser.ListItemHeightScale, 0.1f, 5.0f, "%.2f");
			Changed |= DrawDragFloat("ListIconSlotWidthScale", AssetBrowser.ListIconSlotWidthScale, 0.05f, 0.0f, 5.0f);
			Changed |= DrawDragFloat("ListIconGapScale", AssetBrowser.ListIconGapScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ListRowPaddingXScale", AssetBrowser.ListRowPaddingXScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ListDateWidthScale", AssetBrowser.ListDateWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ListSizeWidthScale", AssetBrowser.ListSizeWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ListNameRightPaddingScale", AssetBrowser.ListNameRightPaddingScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("VerticalOuterPaddingX", AssetBrowser.VerticalOuterPaddingX, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("VerticalOuterPaddingTop", AssetBrowser.VerticalOuterPaddingTop, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ContentIndent", AssetBrowser.ContentIndent, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("VerticalHeaderPaddingYScale", AssetBrowser.VerticalHeaderPaddingYScale, 0.1f, 0.0f, 50.0f);

			ImGui::SeparatorText("Horizontal Layout");
			Changed |= DrawDragFloat("HorizontalCellPaddingYScale", AssetBrowser.HorizontalCellPaddingYScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HorizontalTileWidth", AssetBrowser.HorizontalTileWidth, 1.0f, 0.0f, 2000.0f);
			Changed |= DrawDragFloat("HorizontalColumnPaddingXScale", AssetBrowser.HorizontalColumnPaddingXScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HorizontalSizeWidthScale", AssetBrowser.HorizontalSizeWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HorizontalDateGapScale", AssetBrowser.HorizontalDateGapScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HorizontalRightPaddingScale", AssetBrowser.HorizontalRightPaddingScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HorizontalOuterPaddingXScale", AssetBrowser.HorizontalOuterPaddingXScale, 0.01f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("HorizontalOuterPaddingTopScale", AssetBrowser.HorizontalOuterPaddingTopScale, 0.01f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("HorizontalMinOuterPadding", AssetBrowser.HorizontalMinOuterPadding, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HorizontalNameClipGapScale", AssetBrowser.HorizontalNameClipGapScale, 0.1f, 0.0f, 50.0f);

			ImGui::SeparatorText("Thumbnails");
			Changed |= DrawDragFloat("ThumbnailGapScale", AssetBrowser.ThumbnailGapScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("ThumbnailTargetWidthScale", AssetBrowser.ThumbnailTargetWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ThumbnailOuterPaddingXScale", AssetBrowser.ThumbnailOuterPaddingXScale, 0.01f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("ThumbnailOuterPaddingTopScale", AssetBrowser.ThumbnailOuterPaddingTopScale, 0.01f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("ThumbnailTextLines", AssetBrowser.ThumbnailTextLines, 0.05f, 0.0f, 10.0f, "%.2f");
			Changed |= DrawSliderFloat("ThumbnailPreviewPaddingFraction", AssetBrowser.ThumbnailPreviewPaddingFraction, 0.0f, 1.0f, "%.3f");
			Changed |= DrawDragFloat("ThumbnailLabelInsetScale", AssetBrowser.ThumbnailLabelInsetScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawSliderFloat("ThumbnailFolderFallbackScale", AssetBrowser.ThumbnailFolderFallbackScale, 0.0f, 2.0f, "%.2f");
			Changed |= DrawSliderFloat("ThumbnailFileFallbackScale", AssetBrowser.ThumbnailFileFallbackScale, 0.0f, 2.0f, "%.2f");
			Changed |= DrawSliderFloat("ThumbnailCellPaddingFactor", AssetBrowser.ThumbnailCellPaddingFactor, 0.0f, 2.0f, "%.2f");
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Log"))
		{
			ImLogStyle& Log = Theme.Log;
			Changed |= DrawDragFloat("SearchMinWidthScale", Log.SearchMinWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("PopupRoundingScale", Log.PopupRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("FilterFramePaddingYScale", Log.FilterFramePaddingYScale, 0.05f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("ItemSpacingYScale", Log.ItemSpacingYScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("WindowPaddingXScale", Log.WindowPaddingXScale, 0.1f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("WindowPaddingYScale", Log.WindowPaddingYScale, 0.1f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("ActivityOutlineRounding", Log.ActivityOutlineRounding, 0.1f, 0.0f, 20.0f);
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Scene View"))
		{
			ImSceneViewStyle& SceneView = Theme.SceneView;
			ImGui::SeparatorText("Header");
			Changed |= DrawDragFloat("HeaderExtraHeightScale", SceneView.HeaderExtraHeightScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HeaderBorderThickness", SceneView.HeaderBorderThickness, 0.05f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("HeaderPaddingXScale", SceneView.HeaderPaddingXScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("HeaderModeGapScale", SceneView.HeaderModeGapScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ModelWidthScale", SceneView.ModelWidthScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ModelMinGapScale", SceneView.ModelMinGapScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("FrameRoundingScale", SceneView.FrameRoundingScale, 0.1f, 0.0f, 20.0f);

			ImGui::SeparatorText("Toolbar");
			Changed |= DrawDragFloat("ToolIconSizeScale", SceneView.ToolIconSizeScale, 0.5f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("ToolButtonWidthScale", SceneView.ToolButtonWidthScale, 0.5f, 0.0f, 200.0f);
			Changed |= DrawDragFloat("ToolButtonHeightScale", SceneView.ToolButtonHeightScale, 0.5f, 0.0f, 200.0f);
			Changed |= DrawDragFloat("ToolStripOffsetXScale", SceneView.ToolStripOffsetXScale, 0.1f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("ToolStripOffsetYScale", SceneView.ToolStripOffsetYScale, 0.1f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("ToolStripPaddingXScale", SceneView.ToolStripPaddingXScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ToolStripPaddingYScale", SceneView.ToolStripPaddingYScale, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("ToolStripRoundingScale", SceneView.ToolStripRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("ToolButtonRoundingScale", SceneView.ToolButtonRoundingScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawDragFloat("ToolButtonSpacingScale", SceneView.ToolButtonSpacingScale, 0.1f, 0.0f, 50.0f);

			ImGui::SeparatorText("View Label");
			Changed |= DrawDragFloat("ViewLabelOffsetXScale", SceneView.ViewLabelOffsetXScale, 0.1f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("ViewLabelOffsetYScale", SceneView.ViewLabelOffsetYScale, 0.1f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("ViewLabelShadowOffset", SceneView.ViewLabelShadowOffset, 0.05f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("ViewLabelLineGapScale", SceneView.ViewLabelLineGapScale, 0.1f, 0.0f, 50.0f);

			ImGui::SeparatorText("Gizmo");
			Changed |= DrawDragFloat("GizmoWidgetRadiusScale", SceneView.GizmoWidgetRadiusScale, 0.5f, 0.0f, 200.0f);
			Changed |= DrawSliderFloat("GizmoAxisHandleSize", SceneView.GizmoAxisHandleSize, 0.0f, 1.0f, "%.2f");
			Changed |= DrawDragFloat("GizmoCornerInsetScale", SceneView.GizmoCornerInsetScale, 0.5f, 0.0f, 200.0f);
			Changed |= DrawDragFloat("GizmoLineThicknessScale", SceneView.GizmoLineThicknessScale, 0.1f, 0.0f, 20.0f);
			Changed |= DrawSliderFloat("GizmoDepthScaleMin", SceneView.GizmoDepthScaleMin, 0.0f, 2.0f, "%.2f");
			Changed |= DrawSliderFloat("GizmoDepthScaleRange", SceneView.GizmoDepthScaleRange, 0.0f, 2.0f, "%.2f");
			Changed |= DrawDragFloat("GizmoNegativeRingThicknessScale", SceneView.GizmoNegativeRingThicknessScale, 0.01f, 0.0f, 5.0f);
			Changed |= DrawSliderFloat("GizmoAxisRingAlpha", SceneView.GizmoAxisRingAlpha, 0.0f, 1.0f, "%.2f");
			Changed |= DrawSliderFloat("GizmoAxisFillAlpha", SceneView.GizmoAxisFillAlpha, 0.0f, 1.0f, "%.2f");
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Scene Outliner"))
		{
			Changed |= DrawDragFloat(
				"PropertyColumnWidthScale",
				Theme.SceneOutliner.PropertyColumnWidthScale,
				0.1f,
				0.0f,
				50.0f);
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Icon Window"))
		{
			ImIconWindowStyle& IconWindow = Theme.IconWindow;
			Changed |= DrawDragFloat("ButtonSize", IconWindow.ButtonSize, 0.5f, 1.0f, 256.0f);
			Changed |= DrawDragFloat("ButtonSpacing", IconWindow.ButtonSpacing, 0.1f, 0.0f, 100.0f);
			Changed |= DrawDragFloat("DefaultWidth", IconWindow.DefaultWidth, 1.0f, 100.0f, 4000.0f);
			Changed |= DrawDragFloat("DefaultHeight", IconWindow.DefaultHeight, 1.0f, 100.0f, 4000.0f);
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Chrome"))
		{
			ImChromeStyle& Chrome = Theme.Chrome;
			Changed |= DrawDragFloat("OutlineExpand", Chrome.OutlineExpand, 0.05f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("OutlineThickness", Chrome.OutlineThickness, 0.05f, 0.0f, 10.0f);
			Changed |= DrawDragFloat("TooltipPadding", Chrome.TooltipPadding, 0.1f, 0.0f, 50.0f);
			Changed |= DrawDragFloat("StressLineWidthFactor", Chrome.StressLineWidthFactor, 0.01f, 0.0f, 5.0f);
			Changed |= DrawDragFloat("StressLineThickness", Chrome.StressLineThickness, 0.05f, 0.0f, 10.0f);
			ImGui::EndTabItem();
		}

		ImGui::EndTabBar();
	}
	ImGui::PopItemWidth();

	ImGui::End();
	return Changed;
}

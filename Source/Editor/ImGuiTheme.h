#pragma once

#include "Editor/ImGuiExtensions.h"
#include "Asset/JsonAsset.h"
#include "Core/String.h"

/// Editor chrome values that live outside the standard ImGuiStyle properties. The values are
/// stored in every theme file so the menu bar, workspace tabs and default dock layout can be
/// tuned without recompiling the editor.
struct ImGuiEditorStyle
{
	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(PanelWindowPadding),
			CEREAL_NVP(InspectorSplit),
			CEREAL_NVP(BottomSplit),
			CEREAL_NVP(AssetBrowserSplit),
			CEREAL_NVP(DockSpaceWindowRounding),
			CEREAL_NVP(DockSpaceWindowBorderSize),
			CEREAL_NVP(DockSpaceWindowPadding),
			CEREAL_NVP(UiScaleReferenceFontSize),
			CEREAL_NVP(SceneSelectorWidth),
			CEREAL_NVP(ViewLayerSelectorWidth),
			CEREAL_NVP(SelectorSpacing),
			CEREAL_NVP(TopbarSelectorMinStart),
			CEREAL_NVP(TopbarSectionSpacing),
			CEREAL_NVP(TopbarSeparatorInset),
			CEREAL_NVP(TopbarSeparatorWidth),
			CEREAL_NVP(TopbarSeparatorThickness),
			CEREAL_NVP(TopbarTabsSpacing),
			CEREAL_NVP(TopbarTabsEndGap),
			CEREAL_NVP(MenuBarBackground),
			CEREAL_NVP(MenuBarText),
			CEREAL_NVP(MenuBarTextDisabled),
			CEREAL_NVP(MenuHeader),
			CEREAL_NVP(MenuHeaderHovered),
			CEREAL_NVP(MenuHeaderActive),
			CEREAL_NVP(MenuPopupBackground),
			CEREAL_NVP(MenuFrameBackground),
			CEREAL_NVP(MenuFrameBackgroundHovered),
			CEREAL_NVP(MenuFrameBackgroundActive),
			CEREAL_NVP(MenuBorder),
			CEREAL_NVP(MenuSeparator),
			CEREAL_NVP(TopbarSeparatorColor),
			CEREAL_NVP(WorkspaceTabPaddingX),
			CEREAL_NVP(WorkspaceTabSpacing),
			CEREAL_NVP(WorkspaceTabRounding),
			CEREAL_NVP(WorkspaceTabActiveBackground),
			CEREAL_NVP(WorkspaceTabHoveredBackground),
			CEREAL_NVP(WorkspaceTabActiveText),
			CEREAL_NVP(WorkspaceTabHoveredText),
			CEREAL_NVP(WorkspaceTabText)
		);
	}

	ImVec2 PanelWindowPadding = ImVec2(0.0f, 2.0f);
	/// Kept under its former name for existing theme files; width fraction of the Scene Outliner pane.
	float InspectorSplit = 0.24f;
	float BottomSplit = 0.30f;
	float AssetBrowserSplit = 0.45f;
	float DockSpaceWindowRounding = 0.0f;
	float DockSpaceWindowBorderSize = 0.0f;
	ImVec2 DockSpaceWindowPadding = ImVec2(0.0f, 0.0f);

	float UiScaleReferenceFontSize = 12.0f;
	float SceneSelectorWidth = 82.0f;
	float ViewLayerSelectorWidth = 108.0f;
	float SelectorSpacing = 4.0f;
	float TopbarSelectorMinStart = 170.0f;
	float TopbarSectionSpacing = 6.0f;
	float TopbarSeparatorInset = 4.0f;
	float TopbarSeparatorWidth = 1.0f;
	float TopbarSeparatorThickness = 1.0f;
	float TopbarTabsSpacing = 8.0f;
	float TopbarTabsEndGap = 8.0f;

	ImVec4 MenuBarBackground = ImVec4(0.0941176f, 0.0941176f, 0.0941176f, 1.0f);
	ImVec4 MenuBarText = ImVec4(0.9019608f, 0.9019608f, 0.9019608f, 1.0f);
	ImVec4 MenuBarTextDisabled = ImVec4(0.5019608f, 0.5019608f, 0.5019608f, 1.0f);
	ImVec4 MenuHeader = ImVec4(0.1882353f, 0.1882353f, 0.1882353f, 1.0f);
	ImVec4 MenuHeaderHovered = ImVec4(0.2784314f, 0.4470588f, 0.7019608f, 1.0f);
	ImVec4 MenuHeaderActive = ImVec4(0.2156863f, 0.3529412f, 0.5529412f, 1.0f);
	ImVec4 MenuPopupBackground = ImVec4(0.1372549f, 0.1372549f, 0.1372549f, 0.9803922f);
	ImVec4 MenuFrameBackground = ImVec4(0.1450980f, 0.1450980f, 0.1450980f, 1.0f);
	ImVec4 MenuFrameBackgroundHovered = ImVec4(0.1882353f, 0.1882353f, 0.1882353f, 1.0f);
	ImVec4 MenuFrameBackgroundActive = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 MenuBorder = ImVec4(0.0705882f, 0.0705882f, 0.0705882f, 1.0f);
	ImVec4 MenuSeparator = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 TopbarSeparatorColor = ImVec4(0.2745098f, 0.2745098f, 0.2745098f, 1.0f);

	float WorkspaceTabPaddingX = 8.0f;
	float WorkspaceTabSpacing = 3.0f;
	float WorkspaceTabRounding = 4.0f;
	ImVec4 WorkspaceTabActiveBackground = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 WorkspaceTabHoveredBackground = ImVec4(0.1686275f, 0.1686275f, 0.1686275f, 1.0f);
	ImVec4 WorkspaceTabActiveText = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
	ImVec4 WorkspaceTabHoveredText = ImVec4(0.9019608f, 0.9019608f, 0.9019608f, 1.0f);
	ImVec4 WorkspaceTabText = ImVec4(0.7215686f, 0.7215686f, 0.7215686f, 1.0f);
};

struct ImGuiTheme : public ImGuiStyle, public JsonAsset<ImGuiTheme>
{
    using BaseClass::BaseClass;

	ImGuiTheme(const std::filesystem::path& Path, const ImGuiStyle& Style)
		: JsonAsset<ImGuiTheme>(Path)
        , ImGuiStyle(Style)
	{
	}

    ~ImGuiTheme()
    {
        Save<ImGuiTheme>(true);
    }

    string Name;
	ImGuiEditorStyle EditorStyle;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
            CEREAL_BASE(BaseClass),
            CEREAL_NVP(Alpha),
            CEREAL_NVP(DisabledAlpha),
            CEREAL_NVP(WindowPadding),
            CEREAL_NVP(WindowRounding),
            CEREAL_NVP(WindowBorderSize),
            CEREAL_NVP(WindowMinSize),
            CEREAL_NVP(WindowTitleAlign),
            CEREAL_NVP(WindowMenuButtonPosition),
            CEREAL_NVP(ChildRounding),
            CEREAL_NVP(ChildBorderSize),
            CEREAL_NVP(PopupRounding),
            CEREAL_NVP(PopupBorderSize),
            CEREAL_NVP(FramePadding),
            CEREAL_NVP(FrameRounding),
            CEREAL_NVP(FrameBorderSize),
            CEREAL_NVP(ItemSpacing),
            CEREAL_NVP(ItemInnerSpacing),
            CEREAL_NVP(CellPadding),
            CEREAL_NVP(TouchExtraPadding),
            CEREAL_NVP(IndentSpacing),
            CEREAL_NVP(ColumnsMinSpacing),
            CEREAL_NVP(ScrollbarSize),
            CEREAL_NVP(ScrollbarRounding),
            CEREAL_NVP(GrabMinSize),
            CEREAL_NVP(GrabRounding),
            CEREAL_NVP(LogSliderDeadzone),
            CEREAL_NVP(TabRounding),
            CEREAL_NVP(TabBorderSize),
            CEREAL_NVP(TabCloseButtonMinWidthSelected),
            CEREAL_NVP(TabCloseButtonMinWidthUnselected),
            CEREAL_NVP(TabBarBorderSize),
            CEREAL_NVP(TabBarOverlineSize),
            CEREAL_NVP(TableAngledHeadersAngle),
            CEREAL_NVP(TableAngledHeadersTextAlign),
            CEREAL_NVP(ColorButtonPosition),
            CEREAL_NVP(ButtonTextAlign),
            CEREAL_NVP(SelectableTextAlign),
            CEREAL_NVP(SeparatorTextBorderSize),
            CEREAL_NVP(SeparatorTextAlign),
            CEREAL_NVP(SeparatorTextPadding),
            CEREAL_NVP(DisplayWindowPadding),
            CEREAL_NVP(DisplaySafeAreaPadding),
            CEREAL_NVP(DockingSeparatorSize),
            CEREAL_NVP(MouseCursorScale),
            CEREAL_NVP(AntiAliasedLines),
            CEREAL_NVP(AntiAliasedLinesUseTex),
            CEREAL_NVP(AntiAliasedFill),
            CEREAL_NVP(CurveTessellationTol),
            CEREAL_NVP(CircleTessellationMaxError),
            CEREAL_NVP(Colors),
            CEREAL_NVP(HoverStationaryDelay),
            CEREAL_NVP(HoverDelayShort),
			CEREAL_NVP(HoverDelayNormal),
			CEREAL_NVP(HoverFlagsForTooltipMouse),
			CEREAL_NVP(HoverFlagsForTooltipNav),
			CEREAL_NVP(EditorStyle)
		);
	}
};

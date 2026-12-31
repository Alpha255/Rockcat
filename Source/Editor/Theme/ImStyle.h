#pragma once

#include "Editor/ImGuiExtensions.h"

/// Colors shared by the custom-drawn editor panels.
struct ImPalette
{
	ImVec4 Accent = ImVec4(0.278431f, 0.447059f, 0.701961f, 1.0f);
	ImVec4 AccentHovered = ImVec4(0.337255f, 0.521569f, 0.768627f, 1.0f);
	ImVec4 AccentActive = ImVec4(0.250980f, 0.368627f, 0.549020f, 1.0f);
	ImVec4 PanelHeaderBackground = ImVec4(0.1882353f, 0.1882353f, 0.1882353f, 1.0f);
	ImVec4 MenuBackground = ImVec4(0.094118f, 0.094118f, 0.094118f, 1.0f);
	ImVec4 WidgetBackground = ImVec4(0.329412f, 0.329412f, 0.329412f, 1.0f);
	ImVec4 WidgetHovered = ImVec4(0.411765f, 0.411765f, 0.411765f, 1.0f);
	ImVec4 WidgetDark = ImVec4(0.239216f, 0.239216f, 0.239216f, 1.0f);
	ImVec4 Text = ImVec4(0.901961f, 0.901961f, 0.901961f, 1.0f);
	ImVec4 TextMuted = ImVec4(0.705882f, 0.705882f, 0.705882f, 1.0f);
	ImVec4 TextDisabled = ImVec4(0.501961f, 0.501961f, 0.501961f, 1.0f);
	ImVec4 NavigationDisabled = ImVec4(0.420000f, 0.420000f, 0.420000f, 1.0f);
	ImVec4 Border = ImVec4(0.062745f, 0.062745f, 0.062745f, 1.0f);
	ImVec4 Separator = ImVec4(0.235294f, 0.235294f, 0.235294f, 1.0f);
	ImVec4 ListBackground = ImVec4(0.156863f, 0.156863f, 0.156863f, 1.0f);
	ImVec4 ListRowA = ImVec4(0.156863f, 0.156863f, 0.156863f, 1.0f);
	ImVec4 ListRowB = ImVec4(0.168627f, 0.168627f, 0.168627f, 1.0f);
	ImVec4 TableHeader = ImVec4(0.200000f, 0.200000f, 0.200000f, 1.0f);
	ImVec4 FolderTint = ImVec4(0.800000f, 0.678431f, 0.388235f, 1.0f);
	ImVec4 FieldBackground = ImVec4(0.113725f, 0.113725f, 0.113725f, 1.0f);
	ImVec4 LogBackground = ImVec4(0.117647f, 0.117647f, 0.117647f, 1.0f);
	ImVec4 White = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
	ImVec4 ScrollbarBackground = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

	ImVec4 ViewportBackground = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 SceneHeaderBackground = ImVec4(0.1882353f, 0.1882353f, 0.1882353f, 0.7019608f);
	ImVec4 SceneHeaderBorder = ImVec4(0.0941176f, 0.0941176f, 0.0941176f, 1.0f);
	ImVec4 SceneBorder = ImVec4(0.0705882f, 0.0705882f, 0.0705882f, 1.0f);
	ImVec4 SceneButton = ImVec4(0.1450980f, 0.1450980f, 0.1450980f, 1.0f);
	ImVec4 SceneButtonHovered = ImVec4(0.1882353f, 0.1882353f, 0.1882353f, 1.0f);
	ImVec4 SceneButtonActive = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 SceneHeader = ImVec4(0.1882353f, 0.1882353f, 0.1882353f, 1.0f);
	ImVec4 ScenePopup = ImVec4(0.1372549f, 0.1372549f, 0.1372549f, 0.9803922f);
	ImVec4 SceneFrame = ImVec4(0.1450980f, 0.1450980f, 0.1450980f, 1.0f);
	ImVec4 SceneFrameHovered = ImVec4(0.1882353f, 0.1882353f, 0.1882353f, 1.0f);
	ImVec4 SceneFrameActive = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 SceneSeparator = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 SceneSecondaryText = ImVec4(0.7843137f, 0.7843137f, 0.7843137f, 1.0f);
	ImVec4 ViewLabelShadow = ImVec4(0.0f, 0.0f, 0.0f, 0.7058824f);

	ImVec4 ToolStripBackground = ImVec4(0.1647059f, 0.1647059f, 0.1647059f, 0.8431373f);
	ImVec4 ToolHover = ImVec4(0.2784314f, 0.4470588f, 0.7019608f, 1.0f);
	ImVec4 ToolActive = ImVec4(0.2156863f, 0.3529412f, 0.5529412f, 1.0f);
	ImVec4 NavigatorHoverFill = ImVec4(0.5019608f, 0.5019608f, 0.5019608f, 0.5019608f);
	ImVec4 GizmoAxisX = ImVec4(1.0f, 0.2f, 0.3215686f, 1.0f);
	ImVec4 GizmoAxisY = ImVec4(0.5450980f, 0.8627451f, 0.0f, 1.0f);
	ImVec4 GizmoAxisZ = ImVec4(0.1568627f, 0.5647059f, 1.0f, 1.0f);
	ImVec4 GizmoLabelShadow = ImVec4(0.0f, 0.0f, 0.0f, 0.9019608f);

	ImVec4 OutlineHover = ImVec4(0.2352941f, 0.2352941f, 0.2352941f, 1.0f);
	ImVec4 OutlineInactive = ImVec4(0.1960784f, 0.1960784f, 0.1960784f, 1.0f);
	ImVec4 OutlineActive = ImVec4(0.3137255f, 0.3137255f, 0.3137255f, 1.0f);

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Accent), CEREAL_NVP(AccentHovered), CEREAL_NVP(AccentActive), CEREAL_NVP(PanelHeaderBackground),
			CEREAL_NVP(MenuBackground), CEREAL_NVP(WidgetBackground), CEREAL_NVP(WidgetHovered),
			CEREAL_NVP(WidgetDark), CEREAL_NVP(Text), CEREAL_NVP(TextMuted), CEREAL_NVP(TextDisabled), CEREAL_NVP(NavigationDisabled),
			CEREAL_NVP(Border), CEREAL_NVP(Separator), CEREAL_NVP(ListBackground), CEREAL_NVP(ListRowA),
			CEREAL_NVP(ListRowB), CEREAL_NVP(TableHeader), CEREAL_NVP(FolderTint), CEREAL_NVP(FieldBackground),
			CEREAL_NVP(LogBackground), CEREAL_NVP(White), CEREAL_NVP(ScrollbarBackground),
			CEREAL_NVP(ViewportBackground), CEREAL_NVP(SceneHeaderBackground), CEREAL_NVP(SceneHeaderBorder),
			CEREAL_NVP(SceneBorder), CEREAL_NVP(SceneButton), CEREAL_NVP(SceneButtonHovered),
			CEREAL_NVP(SceneButtonActive), CEREAL_NVP(SceneHeader), CEREAL_NVP(ScenePopup),
			CEREAL_NVP(SceneFrame), CEREAL_NVP(SceneFrameHovered), CEREAL_NVP(SceneFrameActive),
			CEREAL_NVP(SceneSeparator), CEREAL_NVP(SceneSecondaryText), CEREAL_NVP(ViewLabelShadow),
			CEREAL_NVP(ToolStripBackground), CEREAL_NVP(ToolHover), CEREAL_NVP(ToolActive),
			CEREAL_NVP(NavigatorHoverFill), CEREAL_NVP(GizmoAxisX), CEREAL_NVP(GizmoAxisY),
			CEREAL_NVP(GizmoAxisZ), CEREAL_NVP(GizmoLabelShadow), CEREAL_NVP(OutlineHover),
			CEREAL_NVP(OutlineInactive), CEREAL_NVP(OutlineActive));
	}
};

/// Metrics of the topbar that sits to the right of the main menu bar.
struct ImTopbarStyle
{
	float TopbarSectionSpacing = 24.0f;
	float TopbarSeparatorInset = 4.0f;
	float TopbarSeparatorWidth = 1.0f;
	float TopbarSeparatorThickness = 1.0f;
	float TopbarTabsSpacing = 8.0f;
	float TopbarTabsEndGap = 8.0f;
	ImVec4 TopbarSeparatorColor = ImVec4(0.2745098f, 0.2745098f, 0.2745098f, 1.0f);

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(TopbarSectionSpacing),
			CEREAL_NVP(TopbarSeparatorInset),
			CEREAL_NVP(TopbarSeparatorWidth),
			CEREAL_NVP(TopbarSeparatorThickness),
			CEREAL_NVP(TopbarTabsSpacing),
			CEREAL_NVP(TopbarTabsEndGap),
			CEREAL_NVP(TopbarSeparatorColor));
	}
};

/// Colors and metrics of the main menu bar and its popup menus.
struct ImMenubarStyle
{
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

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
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
			CEREAL_NVP(MenuSeparator));
	}
};

/// Metrics of the editor dock space and its default layout.
struct ImDockStyle
{
	ImVec2 PanelWindowPadding = ImVec2(0.0f, 2.0f);
	/// Kept under its former name for existing theme files; width fraction of the Scene Outliner pane.
	float InspectorSplit = 0.24f;
	float BottomSplit = 0.30f;
	float AssetBrowserSplit = 0.45f;
	float DockSpaceWindowRounding = 0.0f;
	float DockSpaceWindowBorderSize = 0.0f;
	ImVec2 DockSpaceWindowPadding = ImVec2(0.0f, 0.0f);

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
			CEREAL_NVP(DockSpaceWindowPadding));
	}
};

/// Colors and metrics of the workspace tabs in the topbar.
struct ImTabStyle
{
	float WorkspaceTabPaddingX = 8.0f;
	float WorkspaceTabSpacing = 3.0f;
	float WorkspaceTabRounding = 4.0f;
	ImVec4 WorkspaceTabActiveBackground = ImVec4(0.2392157f, 0.2392157f, 0.2392157f, 1.0f);
	ImVec4 WorkspaceTabHoveredBackground = ImVec4(0.1686275f, 0.1686275f, 0.1686275f, 1.0f);
	ImVec4 WorkspaceTabActiveText = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
	ImVec4 WorkspaceTabHoveredText = ImVec4(0.9019608f, 0.9019608f, 0.9019608f, 1.0f);
	ImVec4 WorkspaceTabText = ImVec4(0.7215686f, 0.7215686f, 0.7215686f, 1.0f);

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(WorkspaceTabPaddingX),
			CEREAL_NVP(WorkspaceTabSpacing),
			CEREAL_NVP(WorkspaceTabRounding),
			CEREAL_NVP(WorkspaceTabActiveBackground),
			CEREAL_NVP(WorkspaceTabHoveredBackground),
			CEREAL_NVP(WorkspaceTabActiveText),
			CEREAL_NVP(WorkspaceTabHoveredText),
			CEREAL_NVP(WorkspaceTabText));
	}
};

struct ImCheckboxStyle
{
	float BoxSizeScale = 1.0f;
	float CheckScale = 0.9f;
	float Rounding = 2.0f;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(CEREAL_NVP(BoxSizeScale), CEREAL_NVP(CheckScale), CEREAL_NVP(Rounding));
	}
};

struct ImAssetBrowserStyle
{
	float ScrollbarWidthFactor = 0.5f;
	float SplitterWidthScale = 0.45f;
	float MinTreeWidthScale = 6.0f;
	float MinContentWidthScale = 8.0f;
	float DefaultTreeWidthScale = 10.0f;
	float DefaultTreeWidthFraction = 0.45f;
	float SplitterActiveLineWidth = 2.0f;
	float SplitterLineWidth = 1.0f;
	float SearchMinWidthScale = 6.0f;
	float SearchWidthFraction = 0.24f;
	float ViewControlButtonSize = 28.0f;
	float TextBarHeight = 26.0f;
	float ViewControlIconSizeScale = 1.3f;
	float ViewControlRoundingFactor = 0.125f;
	float ViewControlDividerInset = 1.0f;
	float ViewControlBorderThickness = 1.0f;
	float PopupRoundingScale = 4.0f;
	float ViewOptionsLabelWidthScale = 6.0f;
	float ViewOptionsItemSpacingY = 1.0f;
	float ViewOptionsPadding = 8.0f;
	float ViewOptionsWidth = 280.0f;
	float ViewOptionsPopupGap = 4.0f;
	float SelectionRoundingScale = 2.0f;
	float SearchRoundingScale = 5.0f;
	float PathRoundingScale = 5.0f;
	float NavigationGapScale = 4.0f;
	float NavigationGlyphScale = 0.78f;
	float PathTextPaddingXScale = 8.0f;
	float PathClipInsetScale = 3.0f;
	float PathSegmentPaddingXScale = 3.0f;
	float PathSegmentPaddingYScale = 2.0f;
	float PathSegmentRoundingScale = 2.0f;
	float PathSeparatorWidthScale = 0.55f;
	float PathSeparatorGapScale = 4.0f;
	float PathSeparatorHalfWidthScale = 0.16f;
	float PathSeparatorHalfHeightScale = 0.22f;
	float PathSeparatorThicknessScale = 0.08f;
	float PathHistoryItemSpacingScale = 2.0f;
	float PathBorderThickness = 1.0f;
	float ListItemHeightScale = 1.35f;
	float ListIconSlotWidthScale = 1.1f;
	float ListIconGapScale = 4.0f;
	float ListRowPaddingXScale = 2.0f;
	float ListDateWidthScale = 8.5f;
	float ListSizeWidthScale = 4.5f;
	float ListNameRightPaddingScale = 4.0f;
	float VerticalOuterPaddingX = 7.0f;
	float VerticalOuterPaddingTop = 0.0f;
	float ContentIndent = 8.0f;
	float VerticalHeaderPaddingYScale = 3.75f;
	float HorizontalCellPaddingYScale = 2.0f;
	float HorizontalTileWidth = 500.0f;
	float HorizontalColumnPaddingXScale = 8.0f;
	float HorizontalSizeWidthScale = 4.0f;
	float HorizontalDateGapScale = 4.0f;
	float HorizontalRightPaddingScale = 1.5f;
	float HorizontalOuterPaddingXScale = 0.375f;
	float HorizontalOuterPaddingTopScale = 0.25f;
	float HorizontalMinOuterPadding = 2.0f;
	float HorizontalNameClipGapScale = 3.0f;
	float ThumbnailGapScale = 1.0f;
	float ThumbnailTargetWidthScale = 8.1f;
	float ThumbnailOuterPaddingXScale = 0.5f;
	float ThumbnailOuterPaddingTopScale = 0.1f;
	float ThumbnailTextLines = 2.0f;
	float ThumbnailPreviewPaddingFraction = 0.05f;
	float ThumbnailLabelInsetScale = 4.0f;
	float ThumbnailFolderFallbackScale = 0.8f;
	float ThumbnailFileFallbackScale = 0.55f;
	float ThumbnailCellPaddingFactor = 0.5f;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(ScrollbarWidthFactor), CEREAL_NVP(SplitterWidthScale),
			CEREAL_NVP(MinTreeWidthScale), CEREAL_NVP(MinContentWidthScale),
			CEREAL_NVP(DefaultTreeWidthScale), CEREAL_NVP(DefaultTreeWidthFraction),
			CEREAL_NVP(SplitterActiveLineWidth), CEREAL_NVP(SplitterLineWidth),
			CEREAL_NVP(SearchMinWidthScale), CEREAL_NVP(SearchWidthFraction),
			CEREAL_NVP(ViewControlButtonSize), CEREAL_NVP(TextBarHeight),
			CEREAL_NVP(ViewControlIconSizeScale), CEREAL_NVP(ViewControlRoundingFactor),
			CEREAL_NVP(ViewControlDividerInset), CEREAL_NVP(ViewControlBorderThickness),
			CEREAL_NVP(PopupRoundingScale), CEREAL_NVP(ViewOptionsLabelWidthScale),
			CEREAL_NVP(ViewOptionsItemSpacingY), CEREAL_NVP(ViewOptionsPadding),
			CEREAL_NVP(ViewOptionsWidth), CEREAL_NVP(ViewOptionsPopupGap),
			CEREAL_NVP(SelectionRoundingScale), CEREAL_NVP(SearchRoundingScale),
			CEREAL_NVP(PathRoundingScale), CEREAL_NVP(NavigationGapScale),
			CEREAL_NVP(NavigationGlyphScale),
			CEREAL_NVP(PathTextPaddingXScale), CEREAL_NVP(PathClipInsetScale),
			CEREAL_NVP(PathSegmentPaddingXScale), CEREAL_NVP(PathSegmentPaddingYScale),
			CEREAL_NVP(PathSegmentRoundingScale), CEREAL_NVP(PathSeparatorWidthScale),
			CEREAL_NVP(PathSeparatorGapScale), CEREAL_NVP(PathSeparatorHalfWidthScale),
			CEREAL_NVP(PathSeparatorHalfHeightScale), CEREAL_NVP(PathSeparatorThicknessScale),
			CEREAL_NVP(PathHistoryItemSpacingScale), CEREAL_NVP(PathBorderThickness), CEREAL_NVP(ListItemHeightScale),
			CEREAL_NVP(ListIconSlotWidthScale), CEREAL_NVP(ListIconGapScale),
			CEREAL_NVP(ListRowPaddingXScale), CEREAL_NVP(ListDateWidthScale),
			CEREAL_NVP(ListSizeWidthScale), CEREAL_NVP(ListNameRightPaddingScale),
			CEREAL_NVP(VerticalOuterPaddingX), CEREAL_NVP(VerticalOuterPaddingTop),
			CEREAL_NVP(ContentIndent),
			CEREAL_NVP(VerticalHeaderPaddingYScale), CEREAL_NVP(HorizontalCellPaddingYScale),
			CEREAL_NVP(HorizontalTileWidth), CEREAL_NVP(HorizontalColumnPaddingXScale),
			CEREAL_NVP(HorizontalSizeWidthScale), CEREAL_NVP(HorizontalDateGapScale),
			CEREAL_NVP(HorizontalRightPaddingScale), CEREAL_NVP(HorizontalOuterPaddingXScale),
			CEREAL_NVP(HorizontalOuterPaddingTopScale), CEREAL_NVP(HorizontalMinOuterPadding),
			CEREAL_NVP(HorizontalNameClipGapScale), CEREAL_NVP(ThumbnailGapScale),
			CEREAL_NVP(ThumbnailTargetWidthScale), CEREAL_NVP(ThumbnailOuterPaddingXScale),
			CEREAL_NVP(ThumbnailOuterPaddingTopScale), CEREAL_NVP(ThumbnailTextLines),
			CEREAL_NVP(ThumbnailPreviewPaddingFraction), CEREAL_NVP(ThumbnailLabelInsetScale),
			CEREAL_NVP(ThumbnailFolderFallbackScale), CEREAL_NVP(ThumbnailFileFallbackScale),
			CEREAL_NVP(ThumbnailCellPaddingFactor));
	}
};

struct ImLogStyle
{
	float SearchMinWidthScale = 5.0f;
	float PopupRoundingScale = 4.0f;
	float FilterFramePaddingYScale = 1.25f;
	float ItemSpacingYScale = 0.0f;
	float WindowPaddingXScale = 12.0f;
	float WindowPaddingYScale = 4.0f;
	float ActivityOutlineRounding = 2.0f;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(SearchMinWidthScale), CEREAL_NVP(PopupRoundingScale),
			CEREAL_NVP(FilterFramePaddingYScale), CEREAL_NVP(ItemSpacingYScale),
			CEREAL_NVP(WindowPaddingXScale), CEREAL_NVP(WindowPaddingYScale),
			CEREAL_NVP(ActivityOutlineRounding));
	}
};

struct ImSceneViewStyle
{
	float HeaderExtraHeightScale = 4.0f;
	float HeaderBorderThickness = 1.0f;
	float HeaderPaddingXScale = 4.0f;
	float HeaderModeGapScale = 6.0f;
	float ModelWidthScale = 10.0f;
	float ModelMinGapScale = 6.0f;
	float FrameRoundingScale = 4.0f;
	float ToolIconSizeScale = 32.0f;
	float ToolButtonWidthScale = 40.0f;
	float ToolButtonHeightScale = 35.0f;
	float ToolStripOffsetXScale = 6.0f;
	float ToolStripOffsetYScale = 8.0f;
	float ToolStripPaddingXScale = 8.0f;
	float ToolStripPaddingYScale = 4.0f;
	float ToolStripRoundingScale = 4.0f;
	float ToolButtonRoundingScale = 4.0f;
	float ToolButtonSpacingScale = 0.0f;
	float ViewLabelOffsetXScale = 10.0f;
	float ViewLabelOffsetYScale = 12.0f;
	float ViewLabelShadowOffset = 1.0f;
	float ViewLabelLineGapScale = 3.0f;
	float GizmoWidgetRadiusScale = 40.0f;
	float GizmoAxisHandleSize = 0.20f;
	float GizmoCornerInsetScale = 50.0f;
	float GizmoLineThicknessScale = 2.0f;
	float GizmoDepthScaleMin = 0.92f;
	float GizmoDepthScaleRange = 0.08f;
	float GizmoNegativeRingThicknessScale = 1.333f;
	float GizmoAxisRingAlpha = 0.9019608f;
	float GizmoAxisFillAlpha = 0.2509804f;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(HeaderExtraHeightScale), CEREAL_NVP(HeaderBorderThickness),
			CEREAL_NVP(HeaderPaddingXScale), CEREAL_NVP(HeaderModeGapScale),
			CEREAL_NVP(ModelWidthScale), CEREAL_NVP(ModelMinGapScale), CEREAL_NVP(FrameRoundingScale),
			CEREAL_NVP(ToolIconSizeScale), CEREAL_NVP(ToolButtonWidthScale),
			CEREAL_NVP(ToolButtonHeightScale), CEREAL_NVP(ToolStripOffsetXScale),
			CEREAL_NVP(ToolStripOffsetYScale), CEREAL_NVP(ToolStripPaddingXScale),
			CEREAL_NVP(ToolStripPaddingYScale), CEREAL_NVP(ToolStripRoundingScale),
			CEREAL_NVP(ToolButtonRoundingScale), CEREAL_NVP(ToolButtonSpacingScale),
			CEREAL_NVP(ViewLabelOffsetXScale), CEREAL_NVP(ViewLabelOffsetYScale),
			CEREAL_NVP(ViewLabelShadowOffset), CEREAL_NVP(ViewLabelLineGapScale),
			CEREAL_NVP(GizmoWidgetRadiusScale), CEREAL_NVP(GizmoAxisHandleSize),
			CEREAL_NVP(GizmoCornerInsetScale), CEREAL_NVP(GizmoLineThicknessScale),
			CEREAL_NVP(GizmoDepthScaleMin), CEREAL_NVP(GizmoDepthScaleRange),
			CEREAL_NVP(GizmoNegativeRingThicknessScale), CEREAL_NVP(GizmoAxisRingAlpha),
			CEREAL_NVP(GizmoAxisFillAlpha));
	}
};

struct ImSceneOutlinerStyle
{
	float PropertyColumnWidthScale = 6.0f;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(CEREAL_NVP(PropertyColumnWidthScale));
	}
};

struct ImIconWindowStyle
{
	float ButtonSize = 32.0f;
	float ButtonSpacing = 4.0f;
	float DefaultWidth = 480.0f;
	float DefaultHeight = 420.0f;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(CEREAL_NVP(ButtonSize), CEREAL_NVP(ButtonSpacing),
			CEREAL_NVP(DefaultWidth), CEREAL_NVP(DefaultHeight));
	}
};

struct ImChromeStyle
{
	float OutlineExpand = 1.0f;
	float OutlineThickness = 1.5f;
	float TooltipPadding = 5.0f;
	float StressLineWidthFactor = 0.6f;
	float StressLineThickness = 1.0f;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(CEREAL_NVP(OutlineExpand), CEREAL_NVP(OutlineThickness), CEREAL_NVP(TooltipPadding),
			CEREAL_NVP(StressLineWidthFactor), CEREAL_NVP(StressLineThickness));
	}
};

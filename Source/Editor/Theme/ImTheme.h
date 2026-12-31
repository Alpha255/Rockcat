#pragma once

#include "Editor/Theme/ImStyle.h"
#include "Editor/ImGuiExtensions.h"
#include "Asset/JsonAsset.h"
#include "Core/String.h"

#include <cassert>

/// Everything that makes up an editor theme: the stock ImGui style plus all editor-specific
/// styles and palette colors. Stored in a single file under Configs/EditorThemes.
struct ImTheme : public ImGuiStyle, public JsonAsset<ImTheme>
{
	using BaseClass = JsonAsset<ImTheme>;
	using BaseClass::BaseClass;

	ImTheme(const std::filesystem::path& Path, const ImGuiStyle& Style)
		: JsonAsset<ImTheme>(Path)
		, ImGuiStyle(Style)
	{
	}

	~ImTheme()
	{
		Save<ImTheme>(true);
	}

	/// Theme currently applied by ImGuiConfiguration. Lets custom-drawn widgets read theme values
	/// without needing a reference to the configuration.
	static const ImTheme& Get()
	{
		assert(Current != nullptr);
		return *Current;
	}

	static void SetCurrent(const ImTheme* InTheme)
	{
		Current = InTheme;
	}

	string Name;

	float UiScaleReferenceFontSize = 18.0f;
	float PanelHeaderHeight = 34.0f;
	float BottomTabWidth = 160.0f;
	float BottomTabSpacing = 2.0f;

	ImPalette Palette;
	ImTopbarStyle Topbar;
	ImMenubarStyle Menubar;
	ImDockStyle Dock;
	ImTabStyle Tab;
	ImCheckboxStyle Checkbox;
	ImAssetBrowserStyle AssetBrowser;
	ImLogStyle Log;
	ImSceneViewStyle SceneView;
	ImSceneOutlinerStyle SceneOutliner;
	ImIconWindowStyle IconWindow;
	ImChromeStyle Chrome;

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
			CEREAL_NVP(UiScaleReferenceFontSize),
			CEREAL_NVP(PanelHeaderHeight),
			CEREAL_NVP(BottomTabWidth),
			CEREAL_NVP(BottomTabSpacing),
			CEREAL_NVP(Palette),
			CEREAL_NVP(Topbar),
			CEREAL_NVP(Menubar),
			CEREAL_NVP(Dock),
			CEREAL_NVP(Tab),
			CEREAL_NVP(Checkbox),
			CEREAL_NVP(AssetBrowser),
			CEREAL_NVP(Log),
			CEREAL_NVP(SceneView),
			CEREAL_NVP(SceneOutliner),
			CEREAL_NVP(IconWindow),
			CEREAL_NVP(Chrome)
		);
	}

private:
	inline static const ImTheme* Current = nullptr;
};

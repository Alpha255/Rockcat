#include "Editor/Panels/AssetBrowserPanel.h"
#include "Editor/Icons/Icons.h"
#include "Core/Definitions.h"
#include "Paths.h"

#include <algorithm>
#include <chrono>

namespace
{
	std::string PathToUtf8(const std::filesystem::path& Path, bool Generic = false)
	{
#if defined(__cpp_char8_t)
		const std::u8string Utf8 = Generic ? Path.generic_u8string() : Path.u8string();
		return std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
#else
		return Generic ? Path.generic_u8string() : Path.u8string();
#endif
	}

	void DrawBreadcrumbSeparator()
	{
		const float FontSize = ImGui::GetFontSize();
		const float LineHeight = ImGui::GetTextLineHeight();
		const float Width = FontSize * 0.5f;
		const ImVec2 Pos = ImGui::GetCursorScreenPos();
		const float CenterY = Pos.y + LineHeight * 0.5f;
		const float HalfHeight = FontSize * 0.28f;
		const float X0 = Pos.x + Width * 0.2f;
		const float X1 = Pos.x + Width * 0.8f;
		const float Thickness = std::max(1.0f, FontSize * 0.09f);
		ImDrawList* DrawList = ImGui::GetWindowDrawList();
		const ImU32 Color = ImGui::GetColorU32(ImGuiCol_Text, 0.75f);
		DrawList->AddLine(ImVec2(X0, CenterY - HalfHeight), ImVec2(X1, CenterY), Color, Thickness);
		DrawList->AddLine(ImVec2(X1, CenterY), ImVec2(X0, CenterY + HalfHeight), Color, Thickness);
		ImGui::Dummy(ImVec2(Width, LineHeight));
	}

	namespace BlenderPalette
	{
		/// Default Blender dark theme colors sampled from Blender's file browser controls.
		const ImVec4 Accent(0.278431f, 0.447059f, 0.701961f, 1.0f);
		const ImVec4 AccentHovered(0.337255f, 0.521569f, 0.768627f, 1.0f);
		const ImVec4 AccentActive(0.250980f, 0.368627f, 0.549020f, 1.0f);
		const ImVec4 MenuBackground(0.094118f, 0.094118f, 0.094118f, 1.0f);
		const ImVec4 WidgetBackground(0.329412f, 0.329412f, 0.329412f, 1.0f);
		const ImVec4 WidgetHovered(0.411765f, 0.411765f, 0.411765f, 1.0f);
		const ImVec4 WidgetDark(0.239216f, 0.239216f, 0.239216f, 1.0f);
		const ImVec4 Text(0.901961f, 0.901961f, 0.901961f, 1.0f);
		const ImVec4 TextMuted(0.705882f, 0.705882f, 0.705882f, 1.0f);
		const ImVec4 Border(0.062745f, 0.062745f, 0.062745f, 1.0f);
		const ImVec4 Separator(0.235294f, 0.235294f, 0.235294f, 1.0f);
		const ImVec4 ListBackground(0.156863f, 0.156863f, 0.156863f, 1.0f);
		const ImVec4 ListRowA(0.156863f, 0.156863f, 0.156863f, 1.0f);
		const ImVec4 ListRowB(0.168627f, 0.168627f, 0.168627f, 1.0f);
		const ImVec4 TableHeader(0.200000f, 0.200000f, 0.200000f, 1.0f);
	}

	ImWchar DecodeFirstCodepoint(const char* Text)
	{
		const unsigned char* Bytes = reinterpret_cast<const unsigned char*>(Text);
		if (Bytes[0] < 0x80u)
		{
			return static_cast<ImWchar>(Bytes[0]);
		}
		if ((Bytes[0] & 0xE0u) == 0xC0u)
		{
			return static_cast<ImWchar>(((Bytes[0] & 0x1Fu) << 6) | (Bytes[1] & 0x3Fu));
		}
		if ((Bytes[0] & 0xF0u) == 0xE0u)
		{
			return static_cast<ImWchar>(((Bytes[0] & 0x0Fu) << 12) | ((Bytes[1] & 0x3Fu) << 6) | (Bytes[2] & 0x3Fu));
		}
		if ((Bytes[0] & 0xF8u) == 0xF0u)
		{
			return static_cast<ImWchar>(
				((Bytes[0] & 0x07u) << 18) | ((Bytes[1] & 0x3Fu) << 12) | ((Bytes[2] & 0x3Fu) << 6) | (Bytes[3] & 0x3Fu));
		}
		return 0;
	}

	void DrawCenteredGlyph(ImDrawList* DrawList, const char* GlyphText, const ImVec2& ButtonMin, const ImVec2& ButtonMax, ImU32 Color)
	{
		ImFont* Font = ImGui::GetFont();
		const float FontSize = ImGui::GetFontSize();
		ImFontBaked* Baked = Font->GetFontBaked(FontSize);
		if (!Baked)
		{
			return;
		}

		ImFontGlyph* Glyph = Baked->FindGlyph(DecodeFirstCodepoint(GlyphText));
		if (!Glyph || !Glyph->Visible)
		{
			return;
		}

		/// ImGui centers text by advance box; icon glyphs have asymmetric ink bounds, so center
		/// their tight glyph rectangle in the button and snap it to a pixel for crisp strokes.
		const ImVec2 Center((ButtonMin.x + ButtonMax.x) * 0.5f, (ButtonMin.y + ButtonMax.y) * 0.5f);
		const ImVec2 Position(
			std::floor(Center.x - (Glyph->X0 + Glyph->X1) * 0.5f + 0.5f),
			std::floor(Center.y - (Glyph->Y0 + Glyph->Y1) * 0.5f + 0.5f));
		DrawList->AddText(Font, FontSize, Position, Color, GlyphText);
	}

	bool BlenderCheckbox(const char* Label, bool& Value)
	{
		const float FrameHeight = ImGui::GetFrameHeight();
		const float BoxSize = ImGui::GetFontSize() * 0.85f;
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
		ImDrawList* DrawList = ImGui::GetWindowDrawList();
		const ImU32 BoxColor = Hovered
			? ImGui::GetColorU32(ImGuiCol_FrameBgHovered)
			: ImGui::GetColorU32(ImGuiCol_FrameBg);
		DrawList->AddRectFilled(BoxMin, BoxMax, BoxColor, 2.0f);

		if (Value)
		{
			ImFont* Font = ImGui::GetFont();
			const float CheckSize = BoxSize * 0.9f;
			const ImVec2 CheckTextSize = Font->CalcTextSizeA(CheckSize, FLT_MAX, 0.0f, ICON_BLENDER_CHECKMARK);
			DrawList->AddText(
				Font,
				CheckSize,
				ImVec2(BoxMin.x + (BoxSize - CheckTextSize.x) * 0.5f, BoxMin.y + (BoxSize - CheckTextSize.y) * 0.5f),
				ImGui::GetColorU32(ImGuiCol_CheckMark),
				ICON_BLENDER_CHECKMARK);
		}

		DrawList->AddText(
			ImVec2(Start.x + BoxSize + LabelSpacing, Start.y + (FrameHeight - LabelSize.y) * 0.5f),
			ImGui::GetColorU32(ImGuiCol_Text),
			Label);
		return Pressed;
	}

	string GetDirectoryName(const std::filesystem::path& Directory)
	{
		const string Name(PathToUtf8(Directory.filename()));
		return Name.empty() ? string(PathToUtf8(Directory, true)) : Name;
	}

	bool IsStbImageExtension(const string& Extension)
	{
		return Extension == "jpg" || Extension == "jpeg" || Extension == "jpe" || Extension == "png" ||
			Extension == "bmp" || Extension == "tga" || Extension == "psd" ||
			Extension == "gif" || Extension == "hdr" || Extension == "pic" ||
			Extension == "pnm" || Extension == "ppm" || Extension == "pgm";
	}

	const char* GetEntryIcon(bool IsDirectory, const string& Extension)
	{
		if (IsDirectory)
		{
			return ICON_ASSET_FOLDER;
		}

		if (Extension == "png" || Extension == "jpg" || Extension == "jpeg" || Extension == "jpe" || Extension == "bmp" ||
			Extension == "tga" || Extension == "dds" || Extension == "ktx" || Extension == "ktx2" ||
			Extension == "hdr" || Extension == "exr" || Extension == "webp" || Extension == "gif" ||
			Extension == "psd" || Extension == "pic" || Extension == "pnm" || Extension == "ppm" || Extension == "pgm")
		{
			return ICON_ASSET_IMAGE;
		}

		if (Extension == "gltf" || Extension == "glb" || Extension == "obj" || Extension == "fbx")
		{
			return ICON_ASSET_MODEL;
		}

		if (Extension == "json")
		{
			return ICON_ASSET_JSON;
		}

		if (Extension == "hlsl" || Extension == "vert" || Extension == "frag" || Extension == "comp" || Extension == "geom")
		{
			return ICON_ASSET_SHADER;
		}

		if (Extension == "ttf" || Extension == "otf")
		{
			return ICON_ASSET_FONT;
		}

		return ICON_ASSET_FILE;
	}

	string FormatByteSize(uint64_t Size)
	{
		constexpr uint64_t KiB = 1024u;
		constexpr uint64_t MiB = KiB * 1024u;
		constexpr uint64_t GiB = MiB * 1024u;

		if (Size < KiB)
		{
			return string::format("{} B", Size);
		}
		if (Size < MiB)
		{
			return string::format("{:.1f} KiB", static_cast<double>(Size) / static_cast<double>(KiB));
		}
		if (Size < GiB)
		{
			return string::format("{:.1f} MiB", static_cast<double>(Size) / static_cast<double>(MiB));
		}
		return string::format("{:.1f} GiB", static_cast<double>(Size) / static_cast<double>(GiB));
	}

	std::chrono::system_clock::time_point FileTimeToSystemTime(const std::filesystem::file_time_type& FileTime)
	{
#if defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L
		return std::chrono::clock_cast<std::chrono::system_clock>(FileTime);
#else
		constexpr auto EpochOffset = std::chrono::seconds(11644473600LL);
		return std::chrono::system_clock::time_point(
			std::chrono::duration_cast<std::chrono::system_clock::duration>(FileTime.time_since_epoch() - EpochOffset));
#endif
	}

	string FormatModifiedTime(const std::filesystem::file_time_type& FileTime, bool HasFileTime)
	{
		if (!HasFileTime)
		{
			return string();
		}

		return string(Utils::GetTimepointString(FileTimeToSystemTime(FileTime), "%Y-%m-%d %H:%M"));
	}
}

AssetBrowserPanel::AssetBrowserPanel(FAssetThumbnailProvider InThumbnailProvider)
	: ImGuiPanel("Assets", ICON_ASSET_BROWSER)
	, ThumbnailProvider(std::move(InThumbnailProvider))
	, RootDirectory(Paths::AssetPath().lexically_normal())
	, CurrentDirectory(RootDirectory)
{
}

void AssetBrowserPanel::SetOnSelectionChanged(FOnSelectionChanged&& Callback)
{
	OnSelectionChanged = std::move(Callback);
}

void AssetBrowserPanel::OnDraw()
{
	if (DirectoryDirty)
	{
		RefreshDirectory();
		DirectoryDirty = false;
	}

	DrawToolBar();
	DrawBreadcrumb();
	ImGui::Separator();

	const float AvailableWidth = ImGui::GetContentRegionAvail().x;
	const float SplitterWidth = ImGui::GetFontSize() * 0.45f;
	const float MinTreeWidth = ImGui::GetFontSize() * 6.0f;
	const float MinContentWidth = ImGui::GetFontSize() * 8.0f;
	const float MaxTreeWidth = std::max(MinTreeWidth, AvailableWidth - SplitterWidth - MinContentWidth);
	if (DirectoryTreeWidth <= 0.0f)
	{
		DirectoryTreeWidth = std::min(ImGui::GetFontSize() * 10.0f, AvailableWidth * 0.45f);
	}
	DirectoryTreeWidth = std::clamp(DirectoryTreeWidth, std::min(MinTreeWidth, MaxTreeWidth), MaxTreeWidth);

	ImGui::PushStyleColor(ImGuiCol_ChildBg, BlenderPalette::ListBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, BlenderPalette::Border);
	if (ImGui::BeginChild("AssetBrowserTree", ImVec2(DirectoryTreeWidth, 0.0f), ImGuiChildFlags_Borders))
	{
		DrawDirectoryTree();
	}
	ImGui::EndChild();

	ImGui::SameLine(0.0f, 0.0f);
	DrawSplitter(DirectoryTreeWidth, MinTreeWidth, MaxTreeWidth);
	ImGui::SameLine(0.0f, 0.0f);

	if (ImGui::BeginChild("AssetBrowserContent", ImVec2(0.0f, 0.0f)))
	{
		DrawContent();
	}
	ImGui::EndChild();
	ImGui::PopStyleColor(2);
}

void AssetBrowserPanel::DrawSplitter(float& LeftWidth, float MinWidth, float MaxWidth)
{
	const float Width = ImGui::GetFontSize() * 0.45f;
	const float Height = ImGui::GetContentRegionAvail().y;
	const ImVec2 Min = ImGui::GetCursorScreenPos();
	const ImVec2 Max(Min.x + Width, Min.y + Height);

	ImGui::InvisibleButton("##AssetBrowserSplitter", ImVec2(Width, Height));
	const bool Hovered = ImGui::IsItemHovered();
	const bool Active = ImGui::IsItemActive();
	if (Hovered || Active)
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
	}
	if (Active)
	{
		LeftWidth = std::clamp(LeftWidth + ImGui::GetIO().MouseDelta.x, MinWidth, MaxWidth);
	}

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	const ImU32 Color = ImGui::GetColorU32(
		Active ? ImGuiCol_SeparatorActive
			: (Hovered ? ImGuiCol_SeparatorHovered : ImGuiCol_Separator));
	const float LineWidth = Active ? 2.0f : 1.0f;
	const float CenterX = Min.x + Width * 0.5f;
	DrawList->AddRectFilled(
		ImVec2(CenterX - LineWidth * 0.5f, Min.y),
		ImVec2(CenterX + LineWidth * 0.5f, Max.y),
		Color);
}

void AssetBrowserPanel::DrawToolBar()
{
	ImGui::AlignTextToFramePadding();

	ImGui::BeginDisabled(CurrentDirectory == RootDirectory);
	if (ImGui::Button(ICON_ASSET_UP))
	{
		NavigateTo(CurrentDirectory.parent_path());
	}
	ImGui::EndDisabled();
	ImGui::DrawToolTip("Up");

	ImGui::SameLine();
	if (ImGui::Button(ICON_ASSET_REFRESH))
	{
		DirectoryDirty = true;
	}
	ImGui::DrawToolTip("Refresh");

	const ImGuiStyle& Style = ImGui::GetStyle();
	const float ButtonSize = ImGui::GetFrameHeight();
	const float ControlsWidth = ButtonSize * 4.0f;

	ImGui::SameLine();
	const float SearchWidth = std::max(
		ImGui::GetFontSize() * 6.0f,
		ImGui::GetContentRegionAvail().x - ControlsWidth - Style.ItemSpacing.x);
	ImGui::SetNextItemWidth(SearchWidth);
	if (ImGui::InputTextWithHint("###AssetSearch", "Search...", SearchFilter.InputBuf, sizeof(SearchFilter.InputBuf)))
	{
		SearchFilter.Build();
	}

	ImGui::SameLine();
	DrawViewControls();
}

void AssetBrowserPanel::DrawViewControls()
{
	const ImVec2 ButtonSize(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
	const float UiScale = ImGui::GetFontSize() / 12.0f;
	const float Rounding = ButtonSize.y * 0.125f;

	struct ViewButton
	{
		EViewMode Mode;
		const char* Icon;
		const char* Tooltip;
	};
	static const ViewButton Buttons[] =
	{
		{ EViewMode::VerticalList, ICON_ASSET_VIEW_VERTICAL_LIST, "Vertical List" },
		{ EViewMode::HorizontalList, ICON_ASSET_VIEW_HORIZONTAL_LIST, "Horizontal List" },
		{ EViewMode::Thumbnails, ICON_ASSET_VIEW_THUMBNAILS, "Thumbnails" },
	};
	constexpr int32_t ViewButtonCount = static_cast<int32_t>(std::size(Buttons));
	constexpr int32_t ButtonCount = ViewButtonCount + 1;
	const ImVec2 GroupMin = ImGui::GetCursorScreenPos();
	const ImVec2 GroupMax(GroupMin.x + ButtonSize.x * static_cast<float>(ButtonCount), GroupMin.y + ButtonSize.y);
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	const ImU32 BorderColor = ImGui::GetColorU32(BlenderPalette::WidgetDark);
	bool OpenOptions = false;

	ImGui::BeginGroup();
	for (int32_t Index = 0; Index < ButtonCount; ++Index)
	{
		if (Index > 0)
		{
			ImGui::SameLine(0.0f, 0.0f);
		}

		const bool IsOptions = Index == ViewButtonCount;
		const bool IsActive = !IsOptions && ViewMode == Buttons[Index].Mode;
		const char* Icon = IsOptions ? ICON_ASSET_VIEW_OPTIONS : Buttons[Index].Icon;
		const char* Tooltip = IsOptions ? "View Options" : Buttons[Index].Tooltip;

		ImGui::PushID(Index);
		const bool Pressed = ImGui::InvisibleButton("##ViewButton", ButtonSize);
		const bool Hovered = ImGui::IsItemHovered();
		const bool Held = ImGui::IsItemActive();
		ImGui::PopID();

		if (Pressed)
		{
			if (IsOptions)
			{
				OpenOptions = true;
			}
			else
			{
				ViewMode = Buttons[Index].Mode;
			}
		}

		ImVec4 FillColor;
		if (IsOptions)
		{
			FillColor = Held ? BlenderPalette::AccentActive : Hovered ? BlenderPalette::WidgetDark : BlenderPalette::ListBackground;
		}
		else if (IsActive)
		{
			FillColor = Held ? BlenderPalette::AccentActive : Hovered ? BlenderPalette::AccentHovered : BlenderPalette::Accent;
		}
		else
		{
			FillColor = Held ? BlenderPalette::WidgetDark : Hovered ? BlenderPalette::WidgetHovered : BlenderPalette::WidgetBackground;
		}

		const ImVec2 ButtonMin(GroupMin.x + ButtonSize.x * static_cast<float>(Index), GroupMin.y);
		const ImVec2 ButtonMax(ButtonMin.x + ButtonSize.x, GroupMin.y + ButtonSize.y);
		ImDrawFlags RoundFlags = ImDrawFlags_None;
		if (Index == 0)
		{
			RoundFlags |= ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundBottomLeft;
		}
		if (Index == ButtonCount - 1)
		{
			RoundFlags |= ImDrawFlags_RoundTopRight | ImDrawFlags_RoundBottomRight;
		}
		DrawList->AddRectFilled(ButtonMin, ButtonMax, ImGui::GetColorU32(FillColor), Rounding, RoundFlags);

		const ImVec4 IconColor = IsActive ? ImVec4(1.0f, 1.0f, 1.0f, 1.0f) : BlenderPalette::Text;
		DrawCenteredGlyph(DrawList, Icon, ButtonMin, ButtonMax, ImGui::GetColorU32(IconColor));
		ImGui::DrawToolTip(Tooltip);
	}
	ImGui::EndGroup();

	for (int32_t Index = 1; Index < ButtonCount; ++Index)
	{
		const float BoundaryX = std::floor(GroupMin.x + ButtonSize.x * static_cast<float>(Index));
		DrawList->AddRectFilled(
			ImVec2(BoundaryX, GroupMin.y + 1.0f),
			ImVec2(BoundaryX + 1.0f, GroupMax.y - 1.0f),
			BorderColor);
	}
	DrawList->AddRect(GroupMin, GroupMax, BorderColor, Rounding, 1.0f);

	if (OpenOptions)
	{
		ImGui::OpenPopup("##AssetViewOptions");
	}

	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f * UiScale);
	ImGui::PushStyleColor(ImGuiCol_Text, BlenderPalette::Text);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, BlenderPalette::MenuBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, BlenderPalette::Border);
	ImGui::PushStyleColor(ImGuiCol_Header, BlenderPalette::Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, BlenderPalette::AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, BlenderPalette::AccentActive);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, BlenderPalette::WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, BlenderPalette::WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, BlenderPalette::WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_Button, BlenderPalette::WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, BlenderPalette::WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, BlenderPalette::AccentActive);
	ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_Separator, BlenderPalette::Separator);
	ImGui::PushStyleColor(ImGuiCol_TextDisabled, BlenderPalette::TextMuted);
	if (ImGui::BeginPopup("##AssetViewOptions"))
	{
		DrawViewOptionsMenu();
		ImGui::EndPopup();
	}
	ImGui::PopStyleColor(15);
	ImGui::PopStyleVar();
}

void AssetBrowserPanel::DrawViewOptionsMenu()
{
	if (ImGui::MenuItem(ICON_BLENDER_LONGDISPLAY " Vertical List", nullptr, ViewMode == EViewMode::VerticalList))
	{
		ViewMode = EViewMode::VerticalList;
	}
	if (ImGui::MenuItem(ICON_BLENDER_SHORTDISPLAY " Horizontal List", nullptr, ViewMode == EViewMode::HorizontalList))
	{
		ViewMode = EViewMode::HorizontalList;
	}
	if (ImGui::MenuItem(ICON_BLENDER_IMGDISPLAY " Thumbnails", nullptr, ViewMode == EViewMode::Thumbnails))
	{
		ViewMode = EViewMode::Thumbnails;
	}
	ImGui::Separator();

	const ImGuiStyle& Style = ImGui::GetStyle();
	const float LabelWidth = ImGui::GetFontSize() * 5.8f;
	if (ImGui::BeginTable("##AssetViewOptionsLayout", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings))
	{
		ImGui::TableSetupColumn("##Labels", ImGuiTableColumnFlags_WidthFixed, LabelWidth);
		ImGui::TableSetupColumn("##Values", ImGuiTableColumnFlags_WidthStretch);

		auto NextRow = [](const char* Label, bool AlignToFrame = true)
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			if (Label && *Label)
			{
				if (AlignToFrame)
				{
					ImGui::AlignTextToFramePadding();
				}
				ImGui::TextColored(BlenderPalette::TextMuted, "%s", Label);
			}
			ImGui::TableSetColumnIndex(1);
		};

		NextRow("Columns");
		BlenderCheckbox("Size", ShowSizeColumn);
		ImGui::SameLine();
		BlenderCheckbox("Date", ShowDateColumn);

		NextRow("Recursions");
		static const char* RecursionLabels[] = { "None", "One Level", "Two Levels", "Three Levels" };
		const int32_t SafeRecursionDepth = std::clamp(RecursionDepth, 0, 3);
		const ImVec2 ComboMin = ImGui::GetCursorScreenPos();
		const float ComboWidth = ImGui::GetContentRegionAvail().x;
		ImGui::SetNextItemWidth(ComboWidth);
		if (ImGui::BeginCombo(
			"##AssetRecursions",
			RecursionLabels[SafeRecursionDepth],
			ImGuiComboFlags_NoArrowButton | ImGuiComboFlags_HeightSmall))
		{
			for (int32_t Depth = 0; Depth <= 3; ++Depth)
			{
				const bool IsSelected = Depth == SafeRecursionDepth;
				if (ImGui::Selectable(RecursionLabels[Depth], IsSelected))
				{
					RecursionDepth = Depth;
					RecursiveCacheDirty = true;
				}
				if (IsSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}
		const ImVec2 ArrowTextSize = ImGui::CalcTextSize(ICON_BLENDER_DISCLOSURE_TRI_DOWN);
		const ImVec2 ArrowPos(
			ComboMin.x + ComboWidth - ArrowTextSize.x - Style.FramePadding.x,
			ComboMin.y + (ImGui::GetFrameHeight() - ArrowTextSize.y) * 0.5f);
		ImGui::GetWindowDrawList()->AddText(
			ArrowPos,
			ImGui::GetColorU32(ImGuiCol_Text),
			ICON_BLENDER_DISCLOSURE_TRI_DOWN);

		NextRow("Sort By", false);
		struct SortOption
		{
			ESortField Field;
			const char* Label;
		};
		static const SortOption SortOptions[] =
		{
			{ ESortField::Name, ICON_BLENDER_SORTALPHA " Name" },
			{ ESortField::Extension, ICON_BLENDER_SORTBYEXT " Extension" },
			{ ESortField::ModifiedDate, ICON_BLENDER_SORTTIME " Modified Date" },
			{ ESortField::Size, ICON_BLENDER_SORTSIZE " Size" },
		};
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Style.ItemSpacing.x, 1.0f));
		for (const SortOption& Option : SortOptions)
		{
			if (ImGui::Selectable(Option.Label, SortField == Option.Field))
			{
				SortField = Option.Field;
			}
		}
		ImGui::PopStyleVar();

		NextRow("", false);
		BlenderCheckbox("Reverse Sorting", ReverseSorting);
		ImGui::EndTable();
	}
}

void AssetBrowserPanel::DrawBreadcrumb()
{
	const ImGuiStyle& Style = ImGui::GetStyle();
	const ImVec2 CompactFramePadding(0.0f, Style.FramePadding.y);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, CompactFramePadding);

	const string RootName = GetDirectoryName(RootDirectory);
	if (ImGui::SmallButton(RootName.c_str()))
	{
		NavigateTo(RootDirectory);
	}

	std::error_code Error;
	const std::filesystem::path RelativePath = std::filesystem::relative(CurrentDirectory, RootDirectory, Error);
	if (!Error && !RelativePath.empty() && RelativePath != ".")
	{
		std::filesystem::path AccumulatedPath = RootDirectory;
		int32_t ComponentIndex = 0;
		for (const std::filesystem::path& Part : RelativePath)
		{
			AccumulatedPath /= Part;

			ImGui::SameLine(0.0f, 0.0f);
			DrawBreadcrumbSeparator();
			ImGui::SameLine(0.0f, 0.0f);

			IMGUI_SCOPED_ID(ComponentIndex++);
			const string PartName(PathToUtf8(Part));
			if (ImGui::SmallButton(PartName.c_str()))
			{
				NavigateTo(AccumulatedPath);
			}
		}
	}

	ImGui::PopStyleVar();
}

void AssetBrowserPanel::DrawDirectoryTree()
{
	DrawDirectoryNode(RootDirectory);
}

void AssetBrowserPanel::DrawDirectoryNode(const std::filesystem::path& Directory)
{
	ImGuiTreeNodeFlags NodeFlags = ImGuiTreeNodeFlags_OpenOnArrow |
		ImGuiTreeNodeFlags_OpenOnDoubleClick |
		ImGuiTreeNodeFlags_SpanAvailWidth;
	if (Directory == CurrentDirectory)
	{
		NodeFlags |= ImGuiTreeNodeFlags_Selected;
	}
	if (IsDescendantOf(CurrentDirectory, Directory) && CurrentDirectory != Directory)
	{
		ImGui::SetNextItemOpen(true);
	}

	const std::vector<std::filesystem::path>& ChildDirectories = GetSubDirectories(Directory);
	if (ChildDirectories.empty())
	{
		NodeFlags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	}

	const string Label = string::format("{} {}", ICON_ASSET_FOLDER, GetDirectoryName(Directory).c_str());
	const bool IsOpen = ImGui::TreeNodeEx(Label.c_str(), NodeFlags);
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
	{
		NavigateTo(Directory);
	}

	if (IsOpen && !ChildDirectories.empty())
	{
		for (const std::filesystem::path& SubDirectory : ChildDirectories)
		{
			DrawDirectoryNode(SubDirectory);
		}
		ImGui::TreePop();
	}
}

void AssetBrowserPanel::DrawContent()
{
	if (RecursionDepth > 0 &&
		(RecursiveCacheDirty || RecursiveCacheDepth != RecursionDepth || RecursiveCacheDirectory != CurrentDirectory))
	{
		RefreshRecursiveEntries();
	}

	std::vector<const DirectoryEntry*> VisibleEntries;
	CollectVisibleEntries(VisibleEntries);

	ImGui::PushStyleColor(ImGuiCol_Text, BlenderPalette::Text);
	ImGui::PushStyleColor(ImGuiCol_Header, BlenderPalette::Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, BlenderPalette::AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, BlenderPalette::AccentActive);
	ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, BlenderPalette::TableHeader);
	ImGui::PushStyleColor(ImGuiCol_TableRowBg, BlenderPalette::ListRowA);
	ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, BlenderPalette::ListRowB);
	ImGui::PushStyleVar(ImGuiStyleVar_SelectableRounding, 2.0f * (ImGui::GetFontSize() / 12.0f));

	switch (ViewMode)
	{
	case EViewMode::VerticalList:
		DrawVerticalList(VisibleEntries);
		break;
	case EViewMode::HorizontalList:
		DrawHorizontalList(VisibleEntries);
		break;
	case EViewMode::Thumbnails:
		DrawThumbnails(VisibleEntries);
		break;
	}

	if (VisibleEntries.empty())
	{
		ImGui::TextDisabled("%s", SearchFilter.IsActive() ? "No matching assets." : "This folder is empty.");
	}
	ImGui::PopStyleVar();
	ImGui::PopStyleColor(7);
}

void AssetBrowserPanel::DrawVerticalList(const std::vector<const DirectoryEntry*>& VisibleEntries)
{
	int32_t ColumnCount = 1;
	if (ShowDateColumn)
	{
		++ColumnCount;
	}
	if (ShowSizeColumn)
	{
		++ColumnCount;
	}

	if (!ImGui::BeginTable("AssetBrowserEntries", ColumnCount,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingStretchProp |
		ImGuiTableFlags_ScrollY))
	{
		return;
	}

	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
	if (ShowDateColumn)
	{
		ImGui::TableSetupColumn("Date Modified", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 8.5f);
	}
	if (ShowSizeColumn)
	{
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 4.5f);
	}
	ImGui::TableHeadersRow();

	bool Navigated = false;
	for (size_t Index = 0u; Index < VisibleEntries.size(); ++Index)
	{
		const DirectoryEntry& Entry = *VisibleEntries[Index];
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		IMGUI_SCOPED_ID(static_cast<int32_t>(Index));

		const bool IsSelected = Entry.Path == SelectedPath;
		const string Label = string::format("{} {}", GetEntryIcon(Entry.IsDirectory, Entry.Extension), Entry.Name.c_str());
		if (ImGui::Selectable(Label.c_str(), IsSelected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
		{
			Select(Entry.Path);
			if (Entry.IsDirectory && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			{
				NavigateTo(Entry.Path);
				Navigated = true;
			}
		}
		DrawEntryToolTip(Entry);

		int32_t ColumnIndex = 1;
		if (ShowDateColumn)
		{
			ImGui::TableSetColumnIndex(ColumnIndex++);
			const string TimeText = FormatModifiedTime(Entry.ModifiedTime, Entry.HasModifiedTime);
			ImGui::TextUnformatted(TimeText.c_str());
		}
		if (ShowSizeColumn)
		{
			ImGui::TableSetColumnIndex(ColumnIndex++);
			if (!Entry.IsDirectory)
			{
				const string SizeText = FormatByteSize(Entry.Size);
				ImGui::TextUnformatted(SizeText.c_str());
			}
		}

		if (Navigated)
		{
			break;
		}
	}

	ImGui::EndTable();
}

void AssetBrowserPanel::DrawHorizontalList(const std::vector<const DirectoryEntry*>& VisibleEntries)
{
	const float CellWidth = ImGui::GetFontSize() * 11.0f;
	const float AvailableWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x);
	const int32_t ColumnCount = std::max(1, static_cast<int32_t>(AvailableWidth / CellWidth));

	if (!ImGui::BeginTable("AssetBrowserHorizontalList", ColumnCount,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingStretchSame |
		ImGuiTableFlags_ScrollY))
	{
		return;
	}

	for (int32_t ColumnIndex = 0; ColumnIndex < ColumnCount; ++ColumnIndex)
	{
		ImGui::TableSetupColumn("##AssetHorizontalCell", ImGuiTableColumnFlags_WidthStretch);
	}

	bool Navigated = false;
	for (size_t Index = 0u; Index < VisibleEntries.size(); ++Index)
	{
		ImGui::TableNextColumn();
		const DirectoryEntry& Entry = *VisibleEntries[Index];
		IMGUI_SCOPED_ID(static_cast<int32_t>(Index));

		const bool IsSelected = Entry.Path == SelectedPath;
		const string Label = string::format("{} {}", GetEntryIcon(Entry.IsDirectory, Entry.Extension), Entry.Name.c_str());
		if (ImGui::Selectable(Label.c_str(), IsSelected, ImGuiSelectableFlags_AllowDoubleClick))
		{
			Select(Entry.Path);
			if (Entry.IsDirectory && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			{
				NavigateTo(Entry.Path);
				Navigated = true;
			}
		}
		DrawEntryToolTip(Entry);

		if (Navigated)
		{
			break;
		}
	}

	ImGui::EndTable();
}

void AssetBrowserPanel::DrawThumbnails(const std::vector<const DirectoryEntry*>& VisibleEntries)
{
	const float CellWidth = ImGui::GetFontSize() * 8.5f;
	const float AvailableWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x);
	const int32_t ColumnCount = std::max(1, static_cast<int32_t>(AvailableWidth / CellWidth));
	const float TileWidth = std::max(1.0f, AvailableWidth / ColumnCount - ImGui::GetStyle().CellPadding.x * 2.0f);
	const float TileHeight = TileWidth * 0.82f;

	if (!ImGui::BeginTable("AssetBrowserThumbnails", ColumnCount,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_SizingStretchSame |
		ImGuiTableFlags_ScrollY))
	{
		return;
	}

	for (int32_t ColumnIndex = 0; ColumnIndex < ColumnCount; ++ColumnIndex)
	{
		ImGui::TableSetupColumn("##AssetThumbnailCell", ImGuiTableColumnFlags_WidthStretch);
	}

	ImFont* Font = ImGui::GetFont();
	const float FontSize = ImGui::GetFontSize();
	const float IconSize = FontSize * 2.2f;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	bool Navigated = false;

	for (size_t Index = 0u; Index < VisibleEntries.size(); ++Index)
	{
		ImGui::TableNextColumn();
		const DirectoryEntry& Entry = *VisibleEntries[Index];
		IMGUI_SCOPED_ID(static_cast<int32_t>(Index));

		const ImVec2 TileMin = ImGui::GetCursorScreenPos();
		const ImVec2 TileMax(TileMin.x + TileWidth, TileMin.y + TileHeight);
		const bool IsSelected = Entry.Path == SelectedPath;
		const bool Pressed = ImGui::Selectable(
			"##AssetThumbnail",
			IsSelected,
			ImGuiSelectableFlags_AllowDoubleClick,
			ImVec2(TileWidth, TileHeight));

		AssetThumbnail Thumbnail;
		if (ImGui::IsRectVisible(TileMin, TileMax) &&
			!Entry.IsDirectory && ThumbnailProvider && IsStbImageExtension(Entry.Extension))
		{
			Thumbnail = ThumbnailProvider(Entry.Path);
		}
		const bool HasThumbnail = Thumbnail.TextureId != 0u;
		const ImU32 TextColor = ImGui::GetColorU32(ImGuiCol_Text);

		ImGui::PushClipRect(TileMin, TileMax, true);
		if (HasThumbnail)
		{
			const float ImagePadding = std::max(2.0f, FontSize * 0.25f);
			const ImVec2 ImageBoxMin(TileMin.x + ImagePadding, TileMin.y + ImagePadding);
			const ImVec2 ImageBoxMax(TileMax.x - ImagePadding, TileMin.y + TileHeight * 0.64f);
			const float BoxWidth = std::max(1.0f, ImageBoxMax.x - ImageBoxMin.x);
			const float BoxHeight = std::max(1.0f, ImageBoxMax.y - ImageBoxMin.y);
			const float AspectRatio = Thumbnail.AspectRatio > 0.0f ? Thumbnail.AspectRatio : 1.0f;
			float DrawWidth = BoxWidth;
			float DrawHeight = DrawWidth / AspectRatio;
			if (DrawHeight > BoxHeight)
			{
				DrawHeight = BoxHeight;
				DrawWidth = DrawHeight * AspectRatio;
			}
			const ImVec2 ImageMin(
				ImageBoxMin.x + (BoxWidth - DrawWidth) * 0.5f,
				ImageBoxMin.y + (BoxHeight - DrawHeight) * 0.5f);
			const ImVec2 ImageMax(ImageMin.x + DrawWidth, ImageMin.y + DrawHeight);
			const ImTextureRef TextureRef(static_cast<ImTextureID>(Thumbnail.TextureId));
			DrawList->AddImage(TextureRef, ImageMin, ImageMax);
		}
		else
		{
			const string Icon = GetEntryIcon(Entry.IsDirectory, Entry.Extension);
			const ImVec2 IconTextSize = Font->CalcTextSizeA(IconSize, FLT_MAX, 0.0f, Icon.c_str());
			const ImVec2 IconPos(
				TileMin.x + (TileWidth - IconTextSize.x) * 0.5f,
				TileMin.y + FontSize * 0.45f);
			DrawList->AddText(Font, IconSize, IconPos, TextColor, Icon.c_str());
		}

		const ImVec4 NameClipRect(
			TileMin.x + 4.0f,
			TileMin.y + TileHeight * (HasThumbnail ? 0.68f : 0.58f),
			TileMax.x - 4.0f,
			TileMax.y - 2.0f);
		DrawList->AddText(
			Font,
			FontSize,
			ImVec2(NameClipRect.x, NameClipRect.y),
			TextColor,
			Entry.Name.c_str(),
			nullptr,
			TileWidth - 8.0f,
			&NameClipRect);
		ImGui::PopClipRect();

		if (Pressed)
		{
			Select(Entry.Path);
			if (Entry.IsDirectory && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			{
				NavigateTo(Entry.Path);
				Navigated = true;
			}
		}
		DrawEntryToolTip(Entry);

		if (Navigated)
		{
			break;
		}
	}

	ImGui::EndTable();
}

void AssetBrowserPanel::DrawEntryToolTip(const DirectoryEntry& Entry)
{
	const string EntryPath(PathToUtf8(Entry.Path, true));
	ImGui::DrawToolTip(EntryPath.c_str());
}

void AssetBrowserPanel::CollectVisibleEntries(std::vector<const DirectoryEntry*>& OutEntries)
{
	OutEntries.clear();
	const std::vector<DirectoryEntry>& Source = RecursionDepth > 0 ? RecursiveEntries : Entries;
	for (const DirectoryEntry& Entry : Source)
	{
		if (SearchFilter.IsActive() && !SearchFilter.PassFilter(Entry.Name.c_str()))
		{
			continue;
		}
		OutEntries.push_back(&Entry);
	}

	std::sort(OutEntries.begin(), OutEntries.end(), [this](const DirectoryEntry* Left, const DirectoryEntry* Right)
	{
		if (Left->IsDirectory != Right->IsDirectory)
		{
			return Left->IsDirectory;
		}

		const std::string& LeftName = Left->Name;
		const std::string& RightName = Right->Name;
		int32_t Result = 0;
		switch (SortField)
		{
		case ESortField::Name:
			Result = LeftName.compare(RightName);
			break;
		case ESortField::Extension:
			Result = static_cast<const std::string&>(Left->Extension).compare(Right->Extension);
			if (Result == 0)
			{
				Result = LeftName.compare(RightName);
			}
			break;
		case ESortField::ModifiedDate:
			if (Left->ModifiedTime < Right->ModifiedTime)
			{
				Result = -1;
			}
			else if (Right->ModifiedTime < Left->ModifiedTime)
			{
				Result = 1;
			}
			if (Result == 0)
			{
				Result = LeftName.compare(RightName);
			}
			break;
		case ESortField::Size:
			if (Left->Size < Right->Size)
			{
				Result = -1;
			}
			else if (Right->Size < Left->Size)
			{
				Result = 1;
			}
			if (Result == 0)
			{
				Result = LeftName.compare(RightName);
			}
			break;
		}
		return ReverseSorting ? Result > 0 : Result < 0;
	});
}

void AssetBrowserPanel::RefreshDirectory()
{
	SubDirectories.clear();

	std::error_code Error;
	if (!std::filesystem::is_directory(CurrentDirectory, Error))
	{
		CurrentDirectory = RootDirectory;
	}

	if (!std::filesystem::is_directory(CurrentDirectory, Error))
	{
		Entries.clear();
		RecursiveEntries.clear();
		RecursiveCacheDirty = true;
		if (!SelectedPath.empty())
		{
			SelectedPath.clear();
			NotifySelectionChanged();
		}
		return;
	}

	std::vector<DirectoryEntry> DirectoryEntries;
	std::vector<DirectoryEntry> FileEntries;
	std::filesystem::directory_iterator Iterator(CurrentDirectory, std::filesystem::directory_options::skip_permission_denied, Error);
	const std::filesystem::directory_iterator End;
	while (!Error && Iterator != End)
	{
		DirectoryEntry Entry;
		if (CreateDirectoryEntry(*Iterator, Entry))
		{
			if (Entry.IsDirectory)
			{
				DirectoryEntries.push_back(std::move(Entry));
			}
			else
			{
				FileEntries.push_back(std::move(Entry));
			}
		}

		Iterator.increment(Error);
	}

	auto SortEntries = [](std::vector<DirectoryEntry>& Entries)
	{
		std::sort(Entries.begin(), Entries.end(), [](const DirectoryEntry& Left, const DirectoryEntry& Right)
		{
			return Left.Name < Right.Name;
		});
	};
	SortEntries(DirectoryEntries);
	SortEntries(FileEntries);

	Entries.clear();
	Entries.reserve(DirectoryEntries.size() + FileEntries.size());
	for (auto& Entry : DirectoryEntries)
	{
		Entries.push_back(std::move(Entry));
	}
	for (auto& Entry : FileEntries)
	{
		Entries.push_back(std::move(Entry));
	}
	RecursiveCacheDirty = true;

	if (!SelectedPath.empty())
	{
		std::error_code SelectedError;
		if (!std::filesystem::exists(SelectedPath, SelectedError) ||
			(RecursionDepth == 0 && SelectedPath.parent_path() != CurrentDirectory))
		{
			SelectedPath.clear();
			NotifySelectionChanged();
		}
	}
}

void AssetBrowserPanel::RefreshRecursiveEntries()
{
	RecursiveEntries.clear();

	std::error_code Error;
	std::filesystem::recursive_directory_iterator Iterator(
		CurrentDirectory,
		std::filesystem::directory_options::skip_permission_denied,
		Error);
	const std::filesystem::recursive_directory_iterator End;
	while (!Error && Iterator != End)
	{
		if (Iterator.depth() >= RecursionDepth)
		{
			Iterator.disable_recursion_pending();
		}

		DirectoryEntry Entry;
		if (CreateDirectoryEntry(*Iterator, Entry))
		{
			RecursiveEntries.push_back(std::move(Entry));
		}

		Iterator.increment(Error);
	}

	RecursiveCacheDirectory = CurrentDirectory;
	RecursiveCacheDepth = RecursionDepth;
	RecursiveCacheDirty = false;
}

void AssetBrowserPanel::NavigateTo(const std::filesystem::path& Directory)
{
	const std::filesystem::path NormalizedDirectory = Directory.lexically_normal();
	if (NormalizedDirectory == CurrentDirectory)
	{
		return;
	}

	CurrentDirectory = NormalizedDirectory;
	DirectoryDirty = true;
	RecursiveCacheDirty = true;

	if (!SelectedPath.empty())
	{
		SelectedPath.clear();
		NotifySelectionChanged();
	}
}

void AssetBrowserPanel::Select(const std::filesystem::path& Path)
{
	if (SelectedPath == Path)
	{
		return;
	}

	SelectedPath = Path;
	NotifySelectionChanged();
}

void AssetBrowserPanel::NotifySelectionChanged()
{
	if (OnSelectionChanged)
	{
		OnSelectionChanged(SelectedPath);
	}
}

const std::vector<std::filesystem::path>& AssetBrowserPanel::GetSubDirectories(const std::filesystem::path& Directory)
{
	if (const auto It = this->SubDirectories.find(Directory); It != this->SubDirectories.end())
	{
		return It->second;
	}

	std::vector<std::filesystem::path> ChildDirectories;
	std::error_code Error;
	std::filesystem::directory_iterator Iterator(Directory, std::filesystem::directory_options::skip_permission_denied, Error);
	const std::filesystem::directory_iterator End;
	while (!Error && Iterator != End)
	{
		std::error_code EntryError;
		if (Iterator->is_directory(EntryError) && !EntryError)
		{
			ChildDirectories.push_back(Iterator->path());
		}
		Iterator.increment(Error);
	}

	std::sort(ChildDirectories.begin(), ChildDirectories.end(), [](const std::filesystem::path& Left, const std::filesystem::path& Right)
	{
		return PathToUtf8(Left.filename()) < PathToUtf8(Right.filename());
	});

	return this->SubDirectories.emplace(Directory, std::move(ChildDirectories)).first->second;
}

bool AssetBrowserPanel::CreateDirectoryEntry(const std::filesystem::directory_entry& Entry, DirectoryEntry& Result) const
{
	std::error_code Error;
	Result.Path = Entry.path();
	Result.Name = string(PathToUtf8(Result.Path.filename()));
	Result.IsDirectory = Entry.is_directory(Error);
	if (Error)
	{
		return false;
	}

	std::error_code TimeError;
	Result.ModifiedTime = Entry.last_write_time(TimeError);
	Result.HasModifiedTime = !TimeError;

	if (!Result.IsDirectory)
	{
		string Extension(PathToUtf8(Result.Path.extension()));
		Extension.tolower();
		if (!Extension.empty() && Extension.front() == '.')
		{
			Extension.erase(0u, 1u);
		}
		Result.Extension = std::move(Extension);

		Result.Size = static_cast<uint64_t>(Entry.file_size(Error));
		if (Error)
		{
			Result.Size = 0u;
		}
	}

	return true;
}

bool AssetBrowserPanel::IsDescendantOf(const std::filesystem::path& Path, const std::filesystem::path& Ancestor) const
{
	const std::string PathString = PathToUtf8(Path.lexically_normal(), true);
	const std::string AncestorString = PathToUtf8(Ancestor.lexically_normal(), true);
	if (PathString == AncestorString)
	{
		return true;
	}

	if (!AncestorString.empty() && AncestorString.back() == '/')
	{
		return PathString.compare(0u, AncestorString.size(), AncestorString) == 0;
	}

	return PathString.size() > AncestorString.size() &&
		PathString.compare(0u, AncestorString.size(), AncestorString) == 0 &&
		PathString[AncestorString.size()] == '/';
}

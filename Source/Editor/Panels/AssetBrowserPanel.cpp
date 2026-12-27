#include "Editor/Panels/AssetBrowserPanel.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/ImGuiUIStyle.h"
#include "Editor/Icons/Icons.h"
#include "Core/Definitions.h"
#include "Paths.h"

#include <algorithm>
#include <chrono>
#include <cstring>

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

	std::filesystem::path Utf8ToPath(const std::string& Text)
	{
#if defined(__cpp_char8_t)
		return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(Text.data()), Text.size()));
#else
		return std::filesystem::u8path(Text);
#endif
	}

	std::string TrimAscii(const std::string& Text)
	{
		const auto IsSpace = [](const char Character)
		{
			return Character == ' ' || Character == '\t' || Character == '\r' || Character == '\n';
		};
		size_t Begin = 0u;
		size_t End = Text.size();
		while (Begin < End && IsSpace(Text[Begin]))
		{
			++Begin;
		}
		while (End > Begin && IsSpace(Text[End - 1u]))
		{
			--End;
		}
		return Text.substr(Begin, End - Begin);
	}

	const ImGuiUIStyle& UIStyle()
	{
		return ImGuiUIStyle::Get();
	}

	constexpr int32_t AssetViewControlCount = 4;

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

	void DrawCenteredGlyph(IImGuiDrawList& DrawList, const char* GlyphText, const ImVec2& ButtonMin, const ImVec2& ButtonMax, ImU32 Color)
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
		/// RenderText scales baked glyph metrics by FontSize / Baked->Size, so mirror that scale.
		const float GlyphScale = FontSize / Baked->Size;
		const ImVec2 Center((ButtonMin.x + ButtonMax.x) * 0.5f, (ButtonMin.y + ButtonMax.y) * 0.5f);
		const ImVec2 Position(
			std::floor(Center.x - (Glyph->X0 + Glyph->X1) * 0.5f * GlyphScale + 0.5f),
			std::floor(Center.y - (Glyph->Y0 + Glyph->Y1) * 0.5f * GlyphScale + 0.5f));
		DrawList.DrawText(Font, FontSize, Position, Color, GlyphText);
	}

	void DrawCenteredGlyph(
		IImGuiDrawList& DrawList,
		ImFont* Font,
		float GlyphSize,
		const char* GlyphText,
		const ImVec2& ButtonMin,
		const ImVec2& ButtonMax,
		ImU32 Color)
	{
		ImFontBaked* Baked = Font->GetFontBaked(GlyphSize);
		if (!Baked)
		{
			return;
		}

		ImFontGlyph* Glyph = Baked->FindGlyph(DecodeFirstCodepoint(GlyphText));
		if (!Glyph || !Glyph->Visible)
		{
			return;
		}

		const float GlyphScale = GlyphSize / Baked->Size;
		const ImVec2 Center((ButtonMin.x + ButtonMax.x) * 0.5f, (ButtonMin.y + ButtonMax.y) * 0.5f);
		const ImVec2 Position(
			std::floor(Center.x - (Glyph->X0 + Glyph->X1) * 0.5f * GlyphScale + 0.5f),
			std::floor(Center.y - (Glyph->Y0 + Glyph->Y1) * 0.5f * GlyphScale + 0.5f));
		DrawList.DrawText(Font, GlyphSize, Position, Color, GlyphText);
	}

	void DrawContainedImage(IImGuiDrawList& DrawList, const AssetThumbnail& Thumbnail, const ImVec2& BoxMin, const ImVec2& BoxMax)
	{
		if (Thumbnail.TextureId == 0u)
		{
			return;
		}

		const float BoxWidth = std::max(1.0f, BoxMax.x - BoxMin.x);
		const float BoxHeight = std::max(1.0f, BoxMax.y - BoxMin.y);
		const float AspectRatio = Thumbnail.AspectRatio > 0.0f ? Thumbnail.AspectRatio : 1.0f;
		float DrawWidth = BoxWidth;
		float DrawHeight = DrawWidth / AspectRatio;
		if (DrawHeight > BoxHeight)
		{
			DrawHeight = BoxHeight;
			DrawWidth = DrawHeight * AspectRatio;
		}

		const ImVec2 ImageMin(
			BoxMin.x + (BoxWidth - DrawWidth) * 0.5f,
			BoxMin.y + (BoxHeight - DrawHeight) * 0.5f);
		const ImTextureRef TextureRef(static_cast<ImTextureID>(Thumbnail.TextureId));
		DrawList.DrawImage(TextureRef, ImageMin, ImVec2(ImageMin.x + DrawWidth, ImageMin.y + DrawHeight));
	}

	void DrawCenteredWrappedText(
		IImGuiDrawList& DrawList,
		ImFont* Font,
		float FontSize,
		const ImVec2& TopLeft,
		float Width,
		float LineHeight,
		int32_t MaxLines,
		const char* Text,
		ImU32 Color)
	{
		const char* const TextEnd = Text + std::strlen(Text);
		const char* LineStart = Text;
		float LineTop = TopLeft.y;
		for (int32_t Line = 0; Line < MaxLines && LineStart < TextEnd; ++Line)
		{
			const char* LineEnd = Font->CalcWordWrapPosition(FontSize, LineStart, TextEnd, Width);
			if (LineEnd <= LineStart)
			{
				LineEnd = TextEnd;
			}

			const std::string LineText(LineStart, LineEnd);
			const float TextWidth = Font->CalcTextSizeA(FontSize, FLT_MAX, 0.0f, LineText.c_str()).x;
			DrawList.DrawText(
				Font,
				FontSize,
				ImVec2(TopLeft.x + std::max(0.0f, (Width - TextWidth) * 0.5f), LineTop),
				Color,
				LineText.c_str());

			LineStart = LineEnd;
			while (LineStart < TextEnd && *LineStart == ' ')
			{
				++LineStart;
			}
			LineTop += LineHeight;
		}
	}

	bool BlenderCheckbox(const char* Label, bool& Value)
	{
		const ImGuiUIStyle& UiStyle = UIStyle();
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
		const ImU32 BoxColor = ImGui::GetColorU32(
			Held
				? (Value ? Palette.AccentActive : Palette.WidgetDark)
				: (Hovered
					? (Value ? Palette.AccentHovered : Palette.WidgetHovered)
					: (Value ? Palette.Accent : Palette.WidgetBackground)));
		DrawList.FillRect(BoxMin, BoxMax, BoxColor, UiStyle.Checkbox.Rounding);
		DrawList.StrokeRect(BoxMin, BoxMax, ImGui::GetColorU32(Palette.WidgetDark), UiStyle.Checkbox.Rounding);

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

AssetBrowserPanel::AssetBrowserPanel(FAssetThumbnailProvider InThumbnailProvider, float InSavedTreeWidthFraction)
	: ImGuiPanel("Asset Browser", ICON_ASSET_BROWSER, nullptr, 0, "assets")
	, ThumbnailProvider(std::move(InThumbnailProvider))
	, RootDirectory(Paths::AssetPath().lexically_normal())
	, CurrentDirectory(RootDirectory)
	, SavedTreeWidthFraction(std::clamp(InSavedTreeWidthFraction, 0.0f, 1.0f))
{
	RememberNavigationPath(CurrentDirectory);
}

void AssetBrowserPanel::MeasureListColumnWidths(
	const std::vector<const DirectoryEntry*>& VisibleEntries,
	float& OutDateTextWidth,
	float& OutSizeTextWidth) const
{
	/// Measure the real rendered strings instead of deriving fixed widths from font-size
	/// multipliers. This keeps the three list columns correct for every font, DPI scale and
	/// locale-formatted date or file size.
	OutDateTextWidth = ImGui::CalcTextSize("Date Modified").x;
	OutSizeTextWidth = ImGui::CalcTextSize("Size").x;

	for (const DirectoryEntry* Entry : VisibleEntries)
	{
		if (!Entry)
		{
			continue;
		}

		if (ShowDateColumn)
		{
			const string TimeText = FormatModifiedTime(Entry->ModifiedTime, Entry->HasModifiedTime);
			OutDateTextWidth = std::max(OutDateTextWidth, ImGui::CalcTextSize(TimeText.c_str()).x);
		}

		if (ShowSizeColumn && !Entry->IsDirectory)
		{
			const string SizeText = FormatByteSize(Entry->Size);
			OutSizeTextWidth = std::max(OutSizeTextWidth, ImGui::CalcTextSize(SizeText.c_str()).x);
		}
	}
}

void AssetBrowserPanel::ResolveFolderIcons()
{
	if (FolderIconsResolved)
	{
		return;
	}
	FolderIconsResolved = true;
	if (!ThumbnailProvider)
	{
		return;
	}

	/// Colorized from Blender's release/datafiles/icons_svg/file_folder(.svg / _large.svg).
	const std::filesystem::path IconDirectory = Paths::AssetPath() / "Icons" / "FileBrowser";
	FolderLargeIcon = ThumbnailProvider(IconDirectory / "FolderLarge.png");
	FolderSmallIcon = ThumbnailProvider(IconDirectory / "Folder.png");
}

bool AssetBrowserPanel::RegisterDirectoryClick(const DirectoryEntry& Entry)
{
	if (!Entry.IsDirectory)
	{
		LastDirectoryClickPath.clear();
		return false;
	}

	/// The input is trickled across frames at low frame rates, so ImGui's frame-time double-click
	/// window can expire between two clicks. Keep the folder activation tolerant across that delay.
	const std::chrono::steady_clock::time_point Now = std::chrono::steady_clock::now();
	const bool IsRepeatedClick =
		!LastDirectoryClickPath.empty() &&
		LastDirectoryClickPath == Entry.Path &&
		Now - LastDirectoryClickTime <= std::chrono::milliseconds(1000);
	LastDirectoryClickPath = Entry.Path;
	LastDirectoryClickTime = Now;
	return IsRepeatedClick;
}

void AssetBrowserPanel::RememberNavigationPath(const std::filesystem::path& Directory)
{
	const std::filesystem::path NormalizedDirectory = Directory.lexically_normal();
	const auto Existing = std::find(NavigationHistory.begin(), NavigationHistory.end(), NormalizedDirectory);
	if (Existing != NavigationHistory.end())
	{
		NavigationHistory.erase(Existing);
	}
	NavigationHistory.insert(NavigationHistory.begin(), NormalizedDirectory);
	constexpr size_t MaxHistory = 16u;
	if (NavigationHistory.size() > MaxHistory)
	{
		NavigationHistory.resize(MaxHistory);
	}
}

void AssetBrowserPanel::SetOnSelectionChanged(FOnSelectionChanged&& Callback)
{
	OnSelectionChanged = std::move(Callback);
}

void AssetBrowserPanel::SetOnTreeWidthChanged(FOnTreeWidthChanged&& Callback)
{
	OnTreeWidthChanged = std::move(Callback);
}

void AssetBrowserPanel::OnDraw()
{
	if (DirectoryDirty)
	{
		RefreshDirectory();
		DirectoryDirty = false;
	}

	ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, ImGui::GetStyle().ScrollbarSize * UIStyle().AssetBrowser.ScrollbarWidthFactor);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, UIStyle().Palette.ScrollbarBackground);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, UIStyle().Palette.AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, UIStyle().Palette.AccentActive);

	/// Match the vertical gap used below the toolbar row at the top.
	const float TopGapAdjustment = std::max(
		0.0f,
		ImGui::GetStyle().ItemSpacing.y + UIStyle().AssetBrowser.PathBorderThickness - ImGui::GetStyle().WindowPadding.y - 1.0f);
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + TopGapAdjustment);

	const ImGuiStyle& Style = ImGui::GetStyle();
	const float FontSize = ImGui::GetFontSize();
	const float UiScale = FontSize / UIStyle().UiScaleReferenceFontSize;
	const float ControlsWidth = UIStyle().AssetBrowser.ViewControlButtonSize * UiScale * static_cast<float>(AssetViewControlCount);
	const float SearchLeftInset = std::max(2.0f, Style.FramePadding.x * 0.5f) * UiScale;
	const float ToolbarGap = Style.ItemSpacing.x;
	const float FullRowWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x);
	const float DesiredSearchWidth = std::max(
		FontSize * UIStyle().AssetBrowser.SearchMinWidthScale,
		FullRowWidth * UIStyle().AssetBrowser.SearchWidthFraction);
	const float ReservedRightWidth = ToolbarGap + SearchLeftInset + DesiredSearchWidth + Style.ItemSpacing.x + ControlsWidth;
	DrawBreadcrumb(ReservedRightWidth);
	ImGui::SameLine(0.0f, ToolbarGap);
	DrawToolBar();
	ImGui::Separator();

	const float AvailableWidth = ImGui::GetContentRegionAvail().x;
	const float SplitterWidth = ImGui::GetFontSize() * UIStyle().AssetBrowser.SplitterWidthScale;
	const float MinTreeWidth = ImGui::GetFontSize() * UIStyle().AssetBrowser.MinTreeWidthScale;
	const float MinContentWidth = ImGui::GetFontSize() * UIStyle().AssetBrowser.MinContentWidthScale;
	const float MaxTreeWidth = std::max(MinTreeWidth, AvailableWidth - SplitterWidth - MinContentWidth);
	const bool TreeLayoutValid = AvailableWidth >= (MinTreeWidth + SplitterWidth + MinContentWidth);
	if (TreeLayoutValid)
	{
		if (SavedTreeWidthFraction <= 0.0f)
		{
			const float DefaultTreeWidth = std::min(
				ImGui::GetFontSize() * UIStyle().AssetBrowser.DefaultTreeWidthScale,
				AvailableWidth * UIStyle().AssetBrowser.DefaultTreeWidthFraction);
			SavedTreeWidthFraction = DefaultTreeWidth / AvailableWidth;
		}
		DirectoryTreeWidth = std::clamp(AvailableWidth * SavedTreeWidthFraction, MinTreeWidth, MaxTreeWidth);
	}
	else
	{
		/// Docking layout can be smaller during the first frame. Do not turn that transient
		/// width into the persisted splitter ratio.
		DirectoryTreeWidth = std::clamp(DirectoryTreeWidth, 1.0f, std::max(1.0f, AvailableWidth));
	}

	ImGui::PushStyleColor(ImGuiCol_ChildBg, UIStyle().Palette.TableHeader);
	ImGui::PushStyleColor(ImGuiCol_Border, UIStyle().Palette.Border);
	if (ImGui::BeginChild("AssetBrowserTree", ImVec2(DirectoryTreeWidth, 0.0f), ImGuiChildFlags_None))
	{
		DrawDirectoryTree();
	}
	ImGui::EndChild();

	ImGui::SameLine(0.0f, 0.0f);
	DrawSplitter(DirectoryTreeWidth, MinTreeWidth, MaxTreeWidth);
	ImGui::SameLine(0.0f, 0.0f);

	/// Persist the splitter as a fraction of the available width so it survives restarts and
	/// scales with the window/font size instead of being reset to the default every launch.
	if (TreeLayoutValid && AvailableWidth > 0.0f)
	{
		const float TreeWidthFraction = DirectoryTreeWidth / AvailableWidth;
		if (std::fabs(TreeWidthFraction - SavedTreeWidthFraction) > 0.0001f)
		{
			SavedTreeWidthFraction = TreeWidthFraction;
			if (OnTreeWidthChanged)
			{
				OnTreeWidthChanged(TreeWidthFraction);
			}
		}
	}

	if (ImGui::BeginChild("AssetBrowserContent", ImVec2(0.0f, 0.0f)))
	{
		DrawContent();
	}
	ImGui::EndChild();
	ImGui::PopStyleColor(2);
	ImGui::PopStyleColor(4);
	ImGui::PopStyleVar();
}

void AssetBrowserPanel::DrawSplitter(float& LeftWidth, float MinWidth, float MaxWidth)
{
	const float Width = ImGui::GetFontSize() * UIStyle().AssetBrowser.SplitterWidthScale;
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

	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	const ImU32 Color = ImGui::GetColorU32(
		Active ? ImGuiCol_SeparatorActive
			: (Hovered ? ImGuiCol_SeparatorHovered : ImGuiCol_Separator));
	const float LineWidth = Active ? UIStyle().AssetBrowser.SplitterActiveLineWidth : UIStyle().AssetBrowser.SplitterLineWidth;
	const float CenterX = Min.x + Width * 0.5f;
	DrawList.FillRect(
		ImVec2(CenterX - LineWidth * 0.5f, Min.y),
		ImVec2(CenterX + LineWidth * 0.5f, Max.y),
		Color);
}

void AssetBrowserPanel::DrawToolBar()
{
	const ImGuiStyle& Style = ImGui::GetStyle();
	const float UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
	const float ControlsHeight = UIStyle().AssetBrowser.ViewControlButtonSize * UiScale;
	const float ControlsWidth = ControlsHeight * static_cast<float>(AssetViewControlCount);
	const float FontSize = ImGui::GetFontSize();
	const float SearchLeftInset = std::max(2.0f, Style.FramePadding.x * 0.5f) * UiScale;
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + SearchLeftInset);

	const float SearchWidth = std::max(
		FontSize * UIStyle().AssetBrowser.SearchMinWidthScale,
		ImGui::GetContentRegionAvail().x - ControlsWidth - Style.ItemSpacing.x);
	const float SearchHeight = std::max(ControlsHeight, UIStyle().AssetBrowser.TextBarHeight * UiScale);
	if (ImGui::SearchInputWithIcon(
		"###AssetSearch",
		"Search Content",
		ICON_ASSET_SEARCH,
		SearchFilter.InputBuf,
		static_cast<int>(sizeof(SearchFilter.InputBuf)),
		SearchWidth))
	{
		SearchFilter.Build();
	}

	ImGui::SameLine();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.0f, (SearchHeight - ControlsHeight) * 0.5f));
	DrawViewControls();
}

void AssetBrowserPanel::DrawViewControls()
{
	const float UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
	const float ButtonExtent = UIStyle().AssetBrowser.ViewControlButtonSize * UiScale;
	const ImVec2 ButtonSize(ButtonExtent, ButtonExtent);
	const float Rounding = UIStyle().AssetBrowser.PathRoundingScale * UiScale;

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
	constexpr int32_t ButtonCount = AssetViewControlCount;
	const ImVec2 GroupMin = ImGui::GetCursorScreenPos();
	const ImVec2 GroupMax(GroupMin.x + ButtonSize.x * static_cast<float>(ButtonCount), GroupMin.y + ButtonSize.y);
	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	const ImU32 BorderColor = ImGui::GetColorU32(UIStyle().Palette.WidgetDark);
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
			FillColor = Held ? UIStyle().Palette.AccentActive : Hovered ? UIStyle().Palette.WidgetDark : UIStyle().Palette.ListBackground;
		}
		else if (IsActive)
		{
			FillColor = Held ? UIStyle().Palette.AccentActive : Hovered ? UIStyle().Palette.AccentHovered : UIStyle().Palette.Accent;
		}
		else
		{
			FillColor = Held ? UIStyle().Palette.WidgetDark : Hovered ? UIStyle().Palette.WidgetHovered : UIStyle().Palette.WidgetBackground;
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
		DrawList.FillRect(ButtonMin, ButtonMax, ImGui::GetColorU32(FillColor), Rounding, RoundFlags);

		const ImVec4 IconColor = IsActive ? UIStyle().Palette.White : UIStyle().Palette.Text;
		DrawCenteredGlyph(
			DrawList,
			ImGui::GetFont(),
			ImGui::GetFontSize() * UIStyle().AssetBrowser.ViewControlIconSizeScale,
			Icon,
			ButtonMin,
			ButtonMax,
			ImGui::GetColorU32(IconColor));
		ImGui::DrawToolTip(Tooltip);
	}
	ImGui::EndGroup();

	for (int32_t Index = 1; Index < ButtonCount; ++Index)
	{
		const float BoundaryX = std::floor(GroupMin.x + ButtonSize.x * static_cast<float>(Index));
		DrawList.FillRect(
			ImVec2(BoundaryX, GroupMin.y + UIStyle().AssetBrowser.ViewControlDividerInset),
			ImVec2(BoundaryX + UIStyle().AssetBrowser.ViewControlBorderThickness, GroupMax.y - UIStyle().AssetBrowser.ViewControlDividerInset),
			BorderColor);
	}
	DrawList.StrokeRect(GroupMin, GroupMax, BorderColor, Rounding, UIStyle().AssetBrowser.ViewControlBorderThickness);

	if (OpenOptions)
	{
		ImGui::OpenPopup("##AssetViewOptions");
	}

	const ImVec2 OptionsButtonMin(GroupMin.x + ButtonSize.x * static_cast<float>(ViewButtonCount), GroupMin.y);
	const ImVec2 OptionsButtonMax(OptionsButtonMin.x + ButtonSize.x, OptionsButtonMin.y + ButtonSize.y);
	const float PopupGap = UIStyle().AssetBrowser.ViewOptionsPopupGap * UiScale;
	ImGui::SetNextWindowPos(ImVec2(OptionsButtonMax.x, OptionsButtonMax.y + PopupGap), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, UIStyle().AssetBrowser.PopupRoundingScale * UiScale);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, UIStyle().AssetBrowser.PopupRoundingScale * UiScale);
	ImGui::PushStyleColor(ImGuiCol_Text, UIStyle().Palette.Text);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, UIStyle().Palette.MenuBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, UIStyle().Palette.Border);
	ImGui::PushStyleColor(ImGuiCol_Header, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, UIStyle().Palette.AccentActive);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, UIStyle().Palette.WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, UIStyle().Palette.WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, UIStyle().Palette.WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_Button, UIStyle().Palette.WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UIStyle().Palette.WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, UIStyle().Palette.AccentActive);
	ImGui::PushStyleColor(ImGuiCol_CheckMark, UIStyle().Palette.White);
	ImGui::PushStyleColor(ImGuiCol_Separator, UIStyle().Palette.Separator);
	ImGui::PushStyleColor(ImGuiCol_TextDisabled, UIStyle().Palette.TextMuted);
	const float PopupPadding = UIStyle().AssetBrowser.ViewOptionsPadding * UiScale;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(PopupPadding, PopupPadding));
	const float PopupWidth = UIStyle().AssetBrowser.ViewOptionsWidth * UiScale;
	ImGui::SetNextWindowSizeConstraints(ImVec2(PopupWidth, 0.0f), ImVec2(PopupWidth, FLT_MAX));
	if (ImGui::BeginPopup("##AssetViewOptions"))
	{
		DrawViewOptionsMenu();
		ImGui::EndPopup();
	}
	ImGui::PopStyleColor(15);
	ImGui::PopStyleVar(3);
}

void AssetBrowserPanel::DrawViewOptionsMenu()
{
	const ImGuiStyle& Style = ImGui::GetStyle();
	const float LabelWidth = ImGui::GetFontSize() * UIStyle().AssetBrowser.ViewOptionsLabelWidthScale;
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
				const float LabelTextWidth = ImGui::CalcTextSize(Label).x;
				ImGui::SetCursorPosX(
					ImGui::GetCursorPosX() +
					std::max(0.0f, ImGui::GetContentRegionAvail().x - LabelTextWidth));
				ImGui::TextColored(UIStyle().Palette.TextMuted, "%s", Label);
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
		const ImVec2 ArrowTextSize = ImGui::CalcTextSize(ICON_BLENDER_DOWNARROW_HLT);
		const ImVec2 ArrowPos(
			ComboMin.x + ComboWidth - ArrowTextSize.x - Style.FramePadding.x,
			ComboMin.y + (ImGui::GetFrameHeight() - ArrowTextSize.y) * 0.5f);
		ImGuiDrawList::Get().DrawText(
			ArrowPos,
			ImGui::GetColorU32(ImGuiCol_Text),
			ICON_BLENDER_DOWNARROW_HLT);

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
		const float SortRowHeight = ImGui::GetFrameHeight();
		const float SortListX = ComboMin.x;
		const float SortListWidth = ComboWidth;
		const float SortListY = ImGui::GetCursorScreenPos().y;
		const float SortRounding = Style.FrameRounding;
		ImDrawList* SortDrawList = ImGui::GetWindowDrawList();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Style.ItemSpacing.x, 0.0f));
		for (int32_t OptionIndex = 0; OptionIndex < static_cast<int32_t>(std::size(SortOptions)); ++OptionIndex)
		{
			const SortOption& Option = SortOptions[OptionIndex];
			const ImVec2 RowMin(SortListX, SortListY + SortRowHeight * static_cast<float>(OptionIndex));
			const ImVec2 RowMax(RowMin.x + SortListWidth, RowMin.y + SortRowHeight);
			ImGui::PushID(OptionIndex);
			ImGui::SetCursorScreenPos(RowMin);
			const bool SortOptionClicked = ImGui::InvisibleButton("##SortOption", ImVec2(SortListWidth, SortRowHeight));
			const bool IsSelected = SortField == Option.Field;
			const bool SortOptionHovered = ImGui::IsItemHovered();
			const bool SortOptionHeld = ImGui::IsItemActive();
			ImGui::PopID();

			ImVec4 FillColor;
			if (IsSelected)
			{
				FillColor = SortOptionHeld ? UIStyle().Palette.AccentActive
					: (SortOptionHovered ? UIStyle().Palette.AccentHovered : UIStyle().Palette.Accent);
			}
			else
			{
				FillColor = SortOptionHeld ? UIStyle().Palette.WidgetDark
					: (SortOptionHovered ? UIStyle().Palette.WidgetHovered : UIStyle().Palette.WidgetBackground);
			}
			ImDrawFlags RoundFlags = ImDrawFlags_None;
			if (OptionIndex == 0)
			{
				RoundFlags |= ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundTopRight;
			}
			if (OptionIndex == static_cast<int32_t>(std::size(SortOptions)) - 1)
			{
				RoundFlags |= ImDrawFlags_RoundBottomLeft | ImDrawFlags_RoundBottomRight;
			}
			SortDrawList->AddRectFilled(RowMin, RowMax, ImGui::GetColorU32(FillColor), SortRounding, RoundFlags);
			const ImVec2 OptionTextSize = ImGui::CalcTextSize(Option.Label);
			const ImVec2 OptionTextPos(
				RowMin.x + Style.FramePadding.x,
				RowMin.y + (SortRowHeight - OptionTextSize.y) * 0.5f);
			SortDrawList->AddText(
				ImGui::GetFont(),
				ImGui::GetFontSize(),
				OptionTextPos,
				ImGui::GetColorU32(IsSelected ? UIStyle().Palette.White : UIStyle().Palette.Text),
				Option.Label);
			if (SortOptionClicked)
			{
				SortField = Option.Field;
			}
		}
		ImGui::PopStyleVar();
		for (int32_t OptionIndex = 1; OptionIndex < static_cast<int32_t>(std::size(SortOptions)); ++OptionIndex)
		{
			const float SeparatorY = std::floor(SortListY + SortRowHeight * static_cast<float>(OptionIndex));
			/// A 1px filled strip avoids the double-pixel anti-aliased footprint of AddLine.
			SortDrawList->AddRectFilled(
				ImVec2(SortListX + 1.0f, SeparatorY),
				ImVec2(SortListX + SortListWidth - 1.0f, SeparatorY + 1.0f),
				ImGui::GetColorU32(UIStyle().Palette.Border));
		}
		SortDrawList->AddRect(
			ImVec2(SortListX, SortListY),
			ImVec2(SortListX + SortListWidth, SortListY + SortRowHeight * static_cast<float>(std::size(SortOptions))),
			ImGui::GetColorU32(UIStyle().Palette.Border),
			SortRounding,
			0,
			1.0f);

		NextRow("", false);
		BlenderCheckbox("Reverse Sorting", ReverseSorting);
		ImGui::EndTable();
	}
}

void AssetBrowserPanel::DrawBreadcrumb(float ReservedRightWidth)
{
	const ImGuiStyle& Style = ImGui::GetStyle();
	const float FontSize = ImGui::GetFontSize();
	const float UiScale = FontSize / UIStyle().UiScaleReferenceFontSize;
	const float FrameHeight = std::max(ImGui::GetFrameHeight(), UIStyle().AssetBrowser.TextBarHeight * UiScale);
	const float Rounding = UIStyle().AssetBrowser.PathRoundingScale * UiScale;
	const float PathBorderThickness = UIStyle().AssetBrowser.PathBorderThickness;
	ImFont* Font = ImGui::GetFont();
	IImGuiDrawList& DrawList = ImGuiDrawList::Get();

	const float NavigationLeftInset = Style.ItemSpacing.x;
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + NavigationLeftInset);
	/// The search field adds its own left inset inside DrawToolBar; include it so both visible gaps match.
	const float NavigationGap = Style.ItemSpacing.x + std::max(2.0f, Style.FramePadding.x * 0.5f) * UiScale;
	const float NavigationButtonSize = FrameHeight;
	const float NavigationRounding = UIStyle().AssetBrowser.PathRoundingScale * UiScale;
	const ImVec4& NavigationBorderColor = UIStyle().Palette.WidgetDark;
	const ImVec2 NavigationGroupMin = ImGui::GetCursorScreenPos();
	const ImVec2 NavigationGroupMax(NavigationGroupMin.x + NavigationButtonSize * 2.0f, NavigationGroupMin.y + FrameHeight);
	const auto DrawNavigationButton = [&](const char* WidgetID, const char* Icon, bool CanNavigate, int32_t Index) -> bool
	{
		const ImVec2 ButtonMin = ImGui::GetCursorScreenPos();
		const bool Pressed = ImGui::InvisibleButton(WidgetID, ImVec2(NavigationButtonSize, FrameHeight)) && CanNavigate;
		const bool Hovered = CanNavigate && ImGui::IsItemHovered();
		const bool Held = CanNavigate && ImGui::IsItemActive();
		const ImVec2 ButtonMax(ButtonMin.x + NavigationButtonSize, ButtonMin.y + FrameHeight);
		ImVec4 FillColor = UIStyle().Palette.WidgetBackground;
		if (CanNavigate)
		{
			FillColor = Held ? UIStyle().Palette.WidgetDark
				: (Hovered ? UIStyle().Palette.WidgetHovered : UIStyle().Palette.WidgetBackground);
		}
		ImDrawFlags RoundFlags = ImDrawFlags_None;
		if (Index == 0)
		{
			RoundFlags |= ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundBottomLeft;
		}
		if (Index == 1)
		{
			RoundFlags |= ImDrawFlags_RoundTopRight | ImDrawFlags_RoundBottomRight;
		}
		DrawList.FillRect(ButtonMin, ButtonMax, ImGui::GetColorU32(FillColor), NavigationRounding, RoundFlags);
		const ImVec4 GlyphColor = CanNavigate
			? ((Hovered || Held) ? UIStyle().Palette.White : UIStyle().Palette.Text)
			: UIStyle().Palette.NavigationDisabled;
		DrawCenteredGlyph(DrawList, Font, FontSize * UIStyle().AssetBrowser.NavigationGlyphScale, Icon, ButtonMin, ButtonMax, ImGui::GetColorU32(GlyphColor));
		return Pressed;
	};
	const bool BackPressed = DrawNavigationButton("##AssetHistoryBack", ICON_BLENDER_TRIA_LEFT, !BackHistory.empty(), 0);
	ImGui::SameLine(0.0f, 0.0f);
	const bool ForwardPressed = DrawNavigationButton("##AssetHistoryForward", ICON_BLENDER_TRIA_RIGHT, !ForwardHistory.empty(), 1);
	const float NavigationDividerX = std::floor(NavigationGroupMin.x + NavigationButtonSize);
	DrawList.FillRect(
		ImVec2(NavigationDividerX, NavigationGroupMin.y + UIStyle().AssetBrowser.ViewControlDividerInset),
		ImVec2(NavigationDividerX + UIStyle().AssetBrowser.ViewControlBorderThickness, NavigationGroupMax.y - UIStyle().AssetBrowser.ViewControlDividerInset),
		ImGui::GetColorU32(NavigationBorderColor));
	DrawList.StrokeRect(
		NavigationGroupMin,
		NavigationGroupMax,
		ImGui::GetColorU32(NavigationBorderColor),
		NavigationRounding,
		UIStyle().AssetBrowser.ViewControlBorderThickness);
	ImGui::SameLine(0.0f, NavigationGap);
	if (BackPressed)
	{
		GoBack();
	}
	if (ForwardPressed)
	{
		GoForward();
	}

	const float FullWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x - ReservedRightWidth);
	const ImVec2 BarMin = ImGui::GetCursorScreenPos();
	const ImVec2 BarMax(BarMin.x + FullWidth, BarMin.y + FrameHeight);

	if (PathEditing)
	{
		if (PathEditFocusRequested)
		{
			ImGui::SetKeyboardFocusHere();
			PathEditFocusRequested = false;
		}
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, Rounding);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, PathBorderThickness);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, UIStyle().Palette.FieldBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, UIStyle().Palette.FieldBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, UIStyle().Palette.FieldBackground);
		ImGui::PushStyleColor(ImGuiCol_Border, UIStyle().Palette.AccentHovered);
		ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, UIStyle().Palette.Accent);
		ImGui::SetNextItemWidth(FullWidth);
		const bool Committed = ImGui::InputText(
			"##AssetPathEditor",
			PathEditBuffer.data(),
			PathEditBuffer.size(),
			ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		const bool Deactivated = ImGui::IsItemDeactivated();
		if (Committed)
		{
			const string EnteredText = TrimAscii(string(PathEditBuffer.data()));
			bool Navigated = false;
			if (!EnteredText.empty())
			{
				std::filesystem::path Candidate = Utf8ToPath(EnteredText);
				std::error_code Error;
				if (!Candidate.is_absolute())
				{
					string RelativeText = EnteredText;
					while (!RelativeText.empty() && (RelativeText.front() == '/' || RelativeText.front() == '\\'))
					{
						RelativeText.erase(RelativeText.begin());
					}

					Candidate = RootDirectory / Utf8ToPath(RelativeText);
					if (!std::filesystem::is_directory(Candidate, Error))
					{
						const std::filesystem::path FromAssetParent = RootDirectory.parent_path() / Utf8ToPath(RelativeText);
						if (std::filesystem::is_directory(FromAssetParent, Error))
						{
							Candidate = FromAssetParent;
						}
					}
				}

				Candidate = Candidate.lexically_normal();
				if (std::filesystem::is_directory(Candidate, Error))
				{
					PathEditing = false;
					NavigateTo(Candidate);
					PathEditing = false;
					Navigated = true;
				}
			}

			if (!Navigated)
			{
				PathEditFocusRequested = true;
			}
		}

		ImGui::PopStyleColor(5);
		ImGui::PopStyleVar(2);
		if (!Committed && Deactivated)
		{
			PathEditing = false;
		}
		return;
	}

	DrawList.FillRect(BarMin, BarMax, ImGui::GetColorU32(UIStyle().Palette.FieldBackground), Rounding);

	const float ArrowWidth = FrameHeight;
	const float PathAreaWidth = std::max(1.0f, FullWidth - ArrowWidth);
	const bool PathPressed = ImGui::InvisibleButton("##AssetPathField", ImVec2(PathAreaWidth, FrameHeight));
	const bool PathHovered = ImGui::IsItemHovered();
	const bool PathHeld = ImGui::IsItemActive();
	const ImVec2 MousePosition = ImGui::GetIO().MousePos;

	std::vector<string> BreadcrumbLabels;
	std::vector<std::filesystem::path> BreadcrumbPaths;
	std::error_code RelativeError;
	if (IsDescendantOf(CurrentDirectory, RootDirectory))
	{
		BreadcrumbLabels.push_back(GetDirectoryName(RootDirectory));
		BreadcrumbPaths.push_back(RootDirectory);
		const std::filesystem::path RelativePath = std::filesystem::relative(CurrentDirectory, RootDirectory, RelativeError);
		if (!RelativeError && !RelativePath.empty() && RelativePath != ".")
		{
			std::filesystem::path AccumulatedPath = RootDirectory;
			for (const std::filesystem::path& Part : RelativePath)
			{
				BreadcrumbLabels.push_back(PathToUtf8(Part));
				AccumulatedPath /= Part;
				BreadcrumbPaths.push_back(AccumulatedPath);
			}
		}
	}
	else
	{
		BreadcrumbLabels.push_back(PathToUtf8(CurrentDirectory, true));
		BreadcrumbPaths.push_back(CurrentDirectory);
	}

	const float TextY = BarMin.y + (FrameHeight - ImGui::GetTextLineHeight()) * 0.5f;
	const ImU32 TextColor = ImGui::GetColorU32(UIStyle().Palette.Text);
	const ImU32 SeparatorColor = ImGui::GetColorU32(UIStyle().Palette.TextMuted);
	const float SeparatorWidth = FontSize * UIStyle().AssetBrowser.PathSeparatorWidthScale;
	float TextX = BarMin.x + UIStyle().AssetBrowser.PathTextPaddingXScale * UiScale;
	DrawList.PushClipRect(
		ImVec2(BarMin.x + UIStyle().AssetBrowser.PathClipInsetScale * UiScale, BarMin.y),
		ImVec2(BarMin.x + PathAreaWidth - UIStyle().AssetBrowser.PathClipInsetScale * UiScale, BarMax.y),
		true);
	std::filesystem::path BreadcrumbClickTarget;
	bool HasBreadcrumbClickTarget = false;
	for (size_t Index = 0u; Index < BreadcrumbLabels.size(); ++Index)
	{
		const string& Label = BreadcrumbLabels[Index];
		const float LabelWidth = Font->CalcTextSizeA(FontSize, FLT_MAX, 0.0f, Label.c_str()).x;
		const ImVec2 SegmentMin(TextX - UIStyle().AssetBrowser.PathSegmentPaddingXScale * UiScale, BarMin.y + UIStyle().AssetBrowser.PathSegmentPaddingYScale * UiScale);
		const ImVec2 SegmentMax(TextX + LabelWidth + UIStyle().AssetBrowser.PathSegmentPaddingXScale * UiScale, BarMax.y - UIStyle().AssetBrowser.PathSegmentPaddingYScale * UiScale);
		const bool SegmentHovered =
			PathHovered &&
			MousePosition.x >= SegmentMin.x && MousePosition.x < SegmentMax.x &&
			MousePosition.y >= BarMin.y && MousePosition.y < BarMax.y;
		if (SegmentHovered)
		{
			DrawList.FillRect(SegmentMin, SegmentMax, ImGui::GetColorU32(UIStyle().Palette.WidgetBackground), UIStyle().AssetBrowser.PathSegmentRoundingScale * UiScale);
			if (PathPressed)
			{
				BreadcrumbClickTarget = BreadcrumbPaths[Index];
				HasBreadcrumbClickTarget = true;
			}
		}

		DrawList.DrawText(Font, FontSize, ImVec2(TextX, TextY), TextColor, Label.c_str());
		TextX += LabelWidth;
		if (Index + 1u < BreadcrumbLabels.size())
		{
			TextX += UIStyle().AssetBrowser.PathSeparatorGapScale * UiScale;
			const float SeparatorCenterX = TextX + SeparatorWidth * 0.5f;
			const float SeparatorCenterY = BarMin.y + FrameHeight * 0.5f;
			const float SeparatorHalfWidth = FontSize * UIStyle().AssetBrowser.PathSeparatorHalfWidthScale;
			const float SeparatorHalfHeight = FontSize * UIStyle().AssetBrowser.PathSeparatorHalfHeightScale;
			const float SeparatorThickness = std::max(1.0f, FontSize * UIStyle().AssetBrowser.PathSeparatorThicknessScale);
			DrawList.DrawLine(
				ImVec2(SeparatorCenterX - SeparatorHalfWidth, SeparatorCenterY - SeparatorHalfHeight),
				ImVec2(SeparatorCenterX + SeparatorHalfWidth, SeparatorCenterY),
				SeparatorColor,
				SeparatorThickness);
			DrawList.DrawLine(
				ImVec2(SeparatorCenterX + SeparatorHalfWidth, SeparatorCenterY),
				ImVec2(SeparatorCenterX - SeparatorHalfWidth, SeparatorCenterY + SeparatorHalfHeight),
				SeparatorColor,
				SeparatorThickness);
			TextX += SeparatorWidth + UIStyle().AssetBrowser.PathSeparatorGapScale * UiScale;
		}
	}
	DrawList.PopClipRect();

	if (PathPressed)
	{
		if (HasBreadcrumbClickTarget)
		{
			NavigateTo(BreadcrumbClickTarget);
		}
		else
		{
			const string CurrentPathText = PathToUtf8(CurrentDirectory, true);
			const size_t CopyLength = std::min(CurrentPathText.size(), PathEditBuffer.size() - 1u);
			std::memcpy(PathEditBuffer.data(), CurrentPathText.data(), CopyLength);
			PathEditBuffer[CopyLength] = '\0';
			PathEditing = true;
			PathEditFocusRequested = true;
		}
	}

	ImGui::SameLine(0.0f, 0.0f);
	const ImVec2 ArrowMin(BarMin.x + PathAreaWidth, BarMin.y);
	const bool ArrowPressed = ImGui::InvisibleButton("##AssetPathHistoryButton", ImVec2(ArrowWidth, FrameHeight));
	const bool ArrowHovered = ImGui::IsItemHovered();
	const bool ArrowHeld = ImGui::IsItemActive();
	if (ArrowHovered || ArrowHeld)
	{
		DrawList.FillRect(
			ArrowMin,
			BarMax,
			ImGui::GetColorU32(UIStyle().Palette.WidgetBackground),
			Rounding,
			ImDrawFlags_RoundTopRight | ImDrawFlags_RoundBottomRight);
	}
	DrawCenteredGlyph(
		DrawList,
		ICON_BLENDER_DOWNARROW_HLT,
		ArrowMin,
		BarMax,
		ImGui::GetColorU32((ArrowHovered || ArrowHeld) ? UIStyle().Palette.White : UIStyle().Palette.Text));
	const bool BarHighlighted = PathHovered || PathHeld || ArrowHovered || ArrowHeld;
	const ImVec4& BarBorderColor = BarHighlighted ? UIStyle().Palette.Accent : UIStyle().Palette.WidgetBackground;
	DrawList.StrokeRect(BarMin, BarMax, ImGui::GetColorU32(BarBorderColor), Rounding, PathBorderThickness);

	if (ArrowPressed)
	{
		ImGui::OpenPopup("##AssetPathHistoryPopup");
	}

	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, UIStyle().AssetBrowser.PopupRoundingScale * UiScale);
	ImGui::PushStyleColor(ImGuiCol_Text, UIStyle().Palette.Text);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, UIStyle().Palette.MenuBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, UIStyle().Palette.Border);
	ImGui::PushStyleColor(ImGuiCol_Header, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, UIStyle().Palette.AccentActive);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, UIStyle().Palette.WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, UIStyle().Palette.WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, UIStyle().Palette.WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_Button, UIStyle().Palette.WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UIStyle().Palette.WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, UIStyle().Palette.AccentActive);
	ImGui::PushStyleColor(ImGuiCol_CheckMark, UIStyle().Palette.White);
	ImGui::PushStyleColor(ImGuiCol_Separator, UIStyle().Palette.Separator);
	ImGui::PushStyleColor(ImGuiCol_TextDisabled, UIStyle().Palette.TextMuted);
	std::filesystem::path PendingHistoryNavigation;
	bool HasPendingHistoryNavigation = false;
	if (ImGui::BeginPopup("##AssetPathHistoryPopup"))
	{
		ImGui::TextDisabled("HISTORY");
		ImGui::Separator();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Style.ItemSpacing.x, UIStyle().AssetBrowser.PathHistoryItemSpacingScale * UiScale));
		for (const std::filesystem::path& HistoryPath : NavigationHistory)
		{
			const string HistoryText = PathToUtf8(HistoryPath, true);
			const bool IsCurrent = HistoryPath == CurrentDirectory;
			if (ImGui::Selectable(HistoryText.c_str(), IsCurrent))
			{
				PendingHistoryNavigation = HistoryPath;
				HasPendingHistoryNavigation = true;
			}
		}
		ImGui::PopStyleVar();
		ImGui::EndPopup();
	}
	ImGui::PopStyleColor(15);
	ImGui::PopStyleVar();

	if (HasPendingHistoryNavigation)
	{
		NavigateTo(PendingHistoryNavigation);
	}
}

void AssetBrowserPanel::DrawDirectoryTree()
{
	ResolveFolderIcons();
	const float UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
	ImGui::PushStyleColor(ImGuiCol_Text, UIStyle().Palette.Text);
	ImGui::PushStyleColor(ImGuiCol_Header, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, UIStyle().Palette.Accent);
	ImGui::PushStyleVar(ImGuiStyleVar_SelectableRounding, UIStyle().AssetBrowser.SelectionRoundingScale * UiScale);
	DrawDirectoryNode(RootDirectory);
	ImGui::PopStyleVar();
	ImGui::PopStyleColor(4);
}

void AssetBrowserPanel::DrawDirectoryNode(const std::filesystem::path& Directory)
{
	const bool IsSelected = Directory == CurrentDirectory;
	ImGuiTreeNodeFlags NodeFlags = ImGuiTreeNodeFlags_OpenOnArrow |
		ImGuiTreeNodeFlags_OpenOnDoubleClick |
		ImGuiTreeNodeFlags_SpanAvailWidth;
	if (IsSelected)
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

	ImGui::PushID(PathToUtf8(Directory, true).c_str());
	const ImVec2 NodePos = ImGui::GetCursorScreenPos();
	if (IsSelected)
	{
		/// Match the right-hand list, where a selected row stays on the accent color while hovered.
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.Accent);
	}
	const bool IsOpen = ImGui::TreeNodeEx("##DirectoryNode", NodeFlags);
	if (IsSelected)
	{
		ImGui::PopStyleColor();
	}
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
	{
		NavigateTo(Directory);
	}

	const ImVec2 RowMin = ImGui::GetItemRectMin();
	const ImVec2 RowMax = ImGui::GetItemRectMax();
	const float FontSize = ImGui::GetFontSize();
	const float UiScale = FontSize / UIStyle().UiScaleReferenceFontSize;
	const float IconWidth = std::round(FontSize * UIStyle().AssetBrowser.ListIconSlotWidthScale);
	const float IconGap = UIStyle().AssetBrowser.ListIconGapScale * UiScale;
	const float LabelLeft = NodePos.x + ImGui::GetTreeNodeToLabelSpacing();
	const ImVec2 IconMin(LabelLeft, RowMin.y);
	const ImVec2 IconMax(LabelLeft + IconWidth, RowMax.y);
	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	if (FolderSmallIcon.TextureId != 0u)
	{
		DrawContainedImage(DrawList, FolderSmallIcon, IconMin, IconMax);
	}
	else
	{
		DrawCenteredGlyph(DrawList, ICON_ASSET_FOLDER, IconMin, IconMax, ImGui::GetColorU32(UIStyle().Palette.FolderTint));
	}
	const string Name = GetDirectoryName(Directory);
	const float TextY = RowMin.y + (RowMax.y - RowMin.y - ImGui::GetTextLineHeight()) * 0.5f;
	DrawList.DrawText(
		ImGui::GetFont(),
		FontSize,
		ImVec2(LabelLeft + IconWidth + IconGap, TextY),
		ImGui::GetColorU32(ImGuiCol_Text),
		Name.c_str());

	if (IsOpen && !ChildDirectories.empty())
	{
		for (const std::filesystem::path& SubDirectory : ChildDirectories)
		{
			DrawDirectoryNode(SubDirectory);
		}
		ImGui::TreePop();
	}
	ImGui::PopID();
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
	ResolveFolderIcons();

	ImGui::PushStyleColor(ImGuiCol_Text, UIStyle().Palette.Text);
	ImGui::PushStyleColor(ImGuiCol_Header, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, UIStyle().Palette.TableHeader);
	ImGui::PushStyleColor(ImGuiCol_TableRowBg, UIStyle().Palette.ListRowA);
	ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, UIStyle().Palette.ListRowB);
	ImGui::PushStyleVar(ImGuiStyleVar_SelectableRounding, UIStyle().AssetBrowser.SelectionRoundingScale * (ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize));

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
	const float FontSize = ImGui::GetFontSize();
	const float UiScale = FontSize / UIStyle().UiScaleReferenceFontSize;
	const float TextLineHeight = ImGui::GetTextLineHeight();
	const float ItemHeight = std::round(TextLineHeight * UIStyle().AssetBrowser.ListItemHeightScale);
	const float TextOffsetY = (ItemHeight - TextLineHeight) * 0.5f;
	const float IconSlotWidth = std::round(FontSize * UIStyle().AssetBrowser.ListIconSlotWidthScale);
	const float IconGap = UIStyle().AssetBrowser.ListIconGapScale * UiScale;
	const float RowPaddingX = UIStyle().AssetBrowser.ListRowPaddingXScale * UiScale;
	float DateTextWidth = 0.0f;
	float SizeTextWidth = 0.0f;
	MeasureListColumnWidths(VisibleEntries, DateTextWidth, SizeTextWidth);
	const float CellPaddingX = ImGui::GetStyle().CellPadding.x;
	const float DateWidth = std::ceil(DateTextWidth + CellPaddingX * 2.0f);
	const float SizeWidth = std::ceil(SizeTextWidth + CellPaddingX * 2.0f);
	const float OuterPaddingX = UIStyle().AssetBrowser.VerticalOuterPaddingX;
	const float OuterPaddingTop = UIStyle().AssetBrowser.VerticalOuterPaddingTop;

	int32_t ColumnCount = 1;
	if (ShowDateColumn)
	{
		++ColumnCount;
	}
	if (ShowSizeColumn)
	{
		++ColumnCount;
	}

	const ImVec2 StartPosition = ImGui::GetCursorScreenPos();
	const float FullWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x);
	const float BodyRegionWidth = std::max(1.0f, FullWidth);
	const float HeaderPaddingY = UIStyle().AssetBrowser.VerticalHeaderPaddingYScale * UiScale;
	const float HeaderHeight = std::round(TextLineHeight + 2.0f * HeaderPaddingY);
	const float BodyTop = StartPosition.y + HeaderHeight + std::max(0.0f, ImGui::GetStyle().ItemSpacing.y + OuterPaddingTop);
	const auto SetupColumns = [&]()
	{
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		if (ShowDateColumn)
		{
			ImGui::TableSetupColumn("Date Modified", ImGuiTableColumnFlags_WidthFixed, DateWidth);
		}
		if (ShowSizeColumn)
		{
			ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, SizeWidth);
		}
	};

	/// Draw the rows first so the header can follow the body width, including the scrollbar only when it is visible.
	float BodyContentWidth = BodyRegionWidth;
	ImGui::SetCursorScreenPos(ImVec2(StartPosition.x, BodyTop));
	ImGui::Dummy(ImVec2(0.0f, 0.0f));
	ImGui::SetCursorScreenPos(ImVec2(StartPosition.x, BodyTop));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	if (ImGui::BeginChild(
		"AssetBrowserEntriesBody",
		ImVec2(BodyRegionWidth, 0.0f),
		ImGuiChildFlags_None))
	{
		BodyContentWidth = ImGui::GetContentRegionAvail().x;
		const float BodyTableWidth = std::max(1.0f, BodyContentWidth - OuterPaddingX);
		const ImVec2 BodyPosition = ImGui::GetCursorScreenPos();
		ImGui::SetCursorScreenPos(ImVec2(BodyPosition.x + OuterPaddingX, BodyPosition.y));

		if (ImGui::BeginTable("AssetBrowserEntries", ColumnCount,
			ImGuiTableFlags_NoSavedSettings |
			ImGuiTableFlags_RowBg |
			ImGuiTableFlags_SizingStretchProp,
			ImVec2(BodyTableWidth, 0.0f)))
		{
			SetupColumns();

			bool Navigated = false;
			IImGuiDrawList& DrawList = ImGuiDrawList::Get();
			ImFont* Font = ImGui::GetFont();
			for (size_t Index = 0u; Index < VisibleEntries.size(); ++Index)
			{
				const DirectoryEntry& Entry = *VisibleEntries[Index];
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				IMGUI_SCOPED_ID(static_cast<int32_t>(Index));

				const bool IsSelected = Entry.Path == SelectedPath;
				if (IsSelected)
				{
					ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.Accent);
				}
				const bool Pressed = ImGui::Selectable(
					"##AssetListEntry",
					IsSelected,
					ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_NoPadWithHalfSpacing,
					ImVec2(0.0f, ItemHeight));
				if (IsSelected)
				{
					ImGui::PopStyleColor();
				}
				const ImVec2 RowMin = ImGui::GetItemRectMin() + ImVec2(UIStyle().AssetBrowser.ContentIndent, 0.0f);
				const ImVec2 RowMax = ImGui::GetItemRectMax();
				const ImU32 TextColor = ImGui::GetColorU32(ImGuiCol_Text);

				const ImVec2 IconMin(RowMin.x + RowPaddingX, RowMin.y);
				const ImVec2 IconMax(IconMin.x + IconSlotWidth, RowMax.y);
				if (Entry.IsDirectory && FolderSmallIcon.TextureId != 0u)
				{
					DrawContainedImage(DrawList, FolderSmallIcon, IconMin, IconMax);
				}
				else if (Entry.IsDirectory)
				{
					DrawCenteredGlyph(DrawList, ICON_ASSET_FOLDER, IconMin, IconMax, ImGui::GetColorU32(UIStyle().Palette.FolderTint));
				}
				else
				{
					DrawCenteredGlyph(DrawList, GetEntryIcon(false, Entry.Extension), IconMin, IconMax, TextColor);
				}

				const float NameLeft = RowMin.x + RowPaddingX + IconSlotWidth + IconGap;
				const float NameRight = RowMax.x - (ShowDateColumn ? DateWidth : 0.0f) - (ShowSizeColumn ? SizeWidth : 0.0f) - UIStyle().AssetBrowser.ListNameRightPaddingScale * UiScale;
				const ImVec4 NameClipRect(NameLeft, RowMin.y, NameRight, RowMax.y);
				DrawList.DrawText(
					Font,
					FontSize,
					ImVec2(NameLeft, RowMin.y + TextOffsetY),
					TextColor,
					Entry.Name.c_str(),
					0.0f,
					&NameClipRect);
				DrawEntryToolTip(Entry);

				if (Pressed)
				{
					Select(Entry.Path);
					const bool IsRepeatedDirectoryClick = RegisterDirectoryClick(Entry);
					if (Entry.IsDirectory && (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || IsRepeatedDirectoryClick))
					{
						LastDirectoryClickPath.clear();
						NavigateTo(Entry.Path);
						Navigated = true;
					}
				}

				int32_t ColumnIndex = 1;
				if (ShowDateColumn)
				{
					ImGui::TableSetColumnIndex(ColumnIndex++);
					const string TimeText = FormatModifiedTime(Entry.ModifiedTime, Entry.HasModifiedTime);
					ImGui::SetCursorPosY(ImGui::GetCursorPosY() + TextOffsetY);
					ImGui::TextUnformatted(TimeText.c_str());
				}
				if (ShowSizeColumn)
				{
					ImGui::TableSetColumnIndex(ColumnIndex++);
					if (!Entry.IsDirectory)
					{
						const string SizeText = FormatByteSize(Entry.Size);
						const float TextWidth = ImGui::CalcTextSize(SizeText.c_str()).x;
						ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - TextWidth));
						ImGui::SetCursorPosY(ImGui::GetCursorPosY() + TextOffsetY);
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
	}
	ImGui::EndChild();
	ImGui::PopStyleVar();
	const ImVec2 AfterChildPosition = ImGui::GetCursorScreenPos();

	/// The header stays flush with the top-left corner; only the item rows below it are inset.
	const float HeaderWidth = std::max(1.0f, BodyContentWidth);
	/// The body rows are inset and reserve their left slot for the icon. Inset the header by
	/// the same amount so the Name label starts at the folder icon's left edge.
	const float HeaderIndent = OuterPaddingX + RowPaddingX;
	ImGui::SetCursorScreenPos(ImVec2(StartPosition.x + HeaderIndent, StartPosition.y));
	if (ImGui::BeginTable("AssetBrowserEntriesHeader", ColumnCount,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_SizingStretchProp,
		ImVec2(std::max(1.0f, HeaderWidth - HeaderIndent), 0.0f)))
	{
		SetupColumns();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ImGui::GetStyle().CellPadding.x, HeaderPaddingY));
		struct SortableHeader
		{
			const char* Label;
			ESortField Field;
		};
		SortableHeader SortableHeaders[3];
		int32_t SortableHeaderCount = 0;
		SortableHeaders[SortableHeaderCount++] = { "Name", ESortField::Name };
		if (ShowDateColumn)
		{
			SortableHeaders[SortableHeaderCount++] = { "Date Modified", ESortField::ModifiedDate };
		}
		if (ShowSizeColumn)
		{
			SortableHeaders[SortableHeaderCount++] = { "Size", ESortField::Size };
		}

		/// Draw a neutral header ourselves: no hover/click highlight, only an arrow on the active sort column.
		const float HeaderRowHeight = TextLineHeight + HeaderPaddingY * 2.0f;
		const float ColumnDividerOffset = 8.0f * UiScale;
		ImGui::TableNextRow(ImGuiTableRowFlags_Headers, HeaderRowHeight);
		ImDrawList* HeaderTableDrawList = ImGui::GetWindowDrawList();
		const ImU32 HeaderTextColor = ImGui::GetColorU32(ImGuiCol_Text);
		bool SortHeaderClicked = false;
		ESortField ClickedSortField = SortField;
		float HeaderTextTop = 0.0f;
		for (int32_t ColumnIndex = 0; ColumnIndex < SortableHeaderCount; ++ColumnIndex)
		{
			ImGui::TableSetColumnIndex(ColumnIndex);
			const SortableHeader& Header = SortableHeaders[ColumnIndex];
			ImGui::PushID(ColumnIndex);

			const ImVec2 LabelPos = ImGui::GetCursorScreenPos();
			if (ColumnIndex == 0)
			{
				HeaderTextTop = LabelPos.y;
			}
			/// Align the Name heading with the row contents after the +8px row indent.
			const ImVec2 LabelTextPos = LabelPos + (ColumnIndex == 0 ? ImVec2(UIStyle().AssetBrowser.ContentIndent, 0.0f) : ImVec2(0.0f, 0.0f));
			const float ContentWidth = std::max(0.0f, ImGui::GetContentRegionAvail().x);
			const float CellRight = LabelPos.x + ContentWidth;
			const float LabelRight = CellRight - ColumnDividerOffset;
			ImGui::SetCursorScreenPos(ImVec2(LabelPos.x, LabelPos.y - HeaderPaddingY));
			const bool Pressed = ImGui::InvisibleButton("##AssetSortHeader", ImVec2(ContentWidth, HeaderRowHeight));
			ImGui::PopID();

			if (Pressed)
			{
				ClickedSortField = Header.Field;
				SortHeaderClicked = true;
			}

			const bool IsActiveSort = SortField == Header.Field;
			const float ArrowScale = 0.65f;
			const float ArrowWidth = FontSize * ArrowScale;
			const float EllipsisMax = IsActiveSort ? std::max(LabelTextPos.x, LabelRight - ArrowWidth) : LabelRight;
			ImGui::RenderTextEllipsis(
				HeaderTableDrawList,
				LabelTextPos,
				ImVec2(EllipsisMax, LabelTextPos.y + TextLineHeight),
				EllipsisMax,
				Header.Label,
				nullptr,
				nullptr);
			if (IsActiveSort)
			{
				DrawCenteredGlyph(
					ImGuiDrawList::Get(),
					ImGui::GetFont(),
					ArrowWidth,
					ReverseSorting ? ICON_BLENDER_TRIA_DOWN : ICON_BLENDER_TRIA_UP,
					ImVec2(LabelRight - ArrowWidth, LabelPos.y),
					ImVec2(LabelRight, LabelPos.y + TextLineHeight),
					HeaderTextColor);
			}
		}
		/// Thin dark dividers between the three header columns, matching Blender's file list.
		ImGuiTable* HeaderTable = ImGui::GetCurrentTable();
		for (int32_t ColumnIndex = 0; ColumnIndex + 1 < SortableHeaderCount; ++ColumnIndex)
		{
			const float DividerX = std::floor(HeaderTable->Columns[ColumnIndex].MaxX - ColumnDividerOffset);
			HeaderTableDrawList->AddRectFilled(
				ImVec2(DividerX, HeaderTextTop),
				ImVec2(DividerX + 1.0f, HeaderTextTop + TextLineHeight),
				ImGui::GetColorU32(UIStyle().Palette.FieldBackground));
		}
		ImGui::PopStyleVar();
		if (SortHeaderClicked)
		{
			if (SortField == ClickedSortField)
			{
				ReverseSorting = !ReverseSorting;
			}
			else
			{
				SortField = ClickedSortField;
				ReverseSorting = false;
			}
		}
		ImGui::EndTable();

		/// Extend the header background across the scrollbar gutter so the band is full-bleed.
		const float HeaderBottom = ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y;
		IImGuiDrawList& HeaderDrawList = ImGuiDrawList::Get();
		HeaderDrawList.FillRect(
			ImVec2(StartPosition.x, StartPosition.y),
			ImVec2(StartPosition.x + HeaderIndent, HeaderBottom),
			ImGui::GetColorU32(ImGuiCol_TableHeaderBg));
		HeaderDrawList.FillRect(
			ImVec2(StartPosition.x + HeaderWidth, StartPosition.y),
			ImVec2(StartPosition.x + FullWidth, HeaderBottom),
			ImGui::GetColorU32(ImGuiCol_TableHeaderBg));
	}
	const ImVec2 RestorePosition(AfterChildPosition.x, AfterChildPosition.y - ImGui::GetStyle().ItemSpacing.y);
	ImGui::SetCursorScreenPos(RestorePosition);
	ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

void AssetBrowserPanel::DrawHorizontalList(const std::vector<const DirectoryEntry*>& VisibleEntries)
{
	const float FontSize = ImGui::GetFontSize();
	const float UiScale = FontSize / UIStyle().UiScaleReferenceFontSize;
	const float TextLineHeight = ImGui::GetTextLineHeight();
	const float ItemHeight = std::round(TextLineHeight * UIStyle().AssetBrowser.ListItemHeightScale);
	const float CellPaddingY = UIStyle().AssetBrowser.HorizontalCellPaddingYScale * UiScale;
	const float RowPitch = ItemHeight + 2.0f * CellPaddingY;
	const float TileWidth = UIStyle().AssetBrowser.HorizontalTileWidth * UiScale;
	const float ColumnPaddingX = UIStyle().AssetBrowser.HorizontalColumnPaddingXScale * UiScale;
	const float ColumnStep = TileWidth + 2.0f * ColumnPaddingX;
	const float TextOffsetY = (ItemHeight - TextLineHeight) * 0.5f;
	const float IconSlotWidth = std::round(FontSize * UIStyle().AssetBrowser.ListIconSlotWidthScale);
	const float IconGap = UIStyle().AssetBrowser.ListIconGapScale * UiScale;
	const float RowPaddingX = UIStyle().AssetBrowser.ListRowPaddingXScale * UiScale;
	float DateTextWidth = 0.0f;
	float SizeTextWidth = 0.0f;
	MeasureListColumnWidths(VisibleEntries, DateTextWidth, SizeTextWidth);
	const float DateWidth = std::ceil(DateTextWidth);
	const float SizeWidth = std::ceil(SizeTextWidth);
	const float DateGap = UIStyle().AssetBrowser.HorizontalDateGapScale * FontSize;
	const float RightPadding = UIStyle().AssetBrowser.HorizontalRightPaddingScale * FontSize;
	const float OuterPaddingX = std::max(UIStyle().AssetBrowser.HorizontalMinOuterPadding, std::round(FontSize * UIStyle().AssetBrowser.HorizontalOuterPaddingXScale));
	const float OuterPaddingTop = std::max(UIStyle().AssetBrowser.HorizontalMinOuterPadding, std::round(FontSize * UIStyle().AssetBrowser.HorizontalOuterPaddingTopScale));
	const float AvailableHeight = std::max(1.0f, ImGui::GetContentRegionAvail().y - OuterPaddingTop);
	const float AvailableWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x - OuterPaddingX);
	const int32_t RowCount = std::max(1, static_cast<int32_t>(std::floor(AvailableHeight / RowPitch)));
	const int32_t ColumnCount = std::max(1, static_cast<int32_t>((VisibleEntries.size() + RowCount - 1) / RowCount));

	const ImVec2 TableOrigin = ImGui::GetCursorScreenPos();
	ImGui::SetCursorScreenPos(ImVec2(TableOrigin.x + OuterPaddingX, TableOrigin.y + OuterPaddingTop));
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ColumnPaddingX, CellPaddingY));
	if (!ImGui::BeginTable("AssetBrowserHorizontalList", ColumnCount,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingFixedFit |
		ImGuiTableFlags_ScrollX |
		ImGuiTableFlags_ScrollY,
		ImVec2(AvailableWidth, 0.0f)))
	{
		ImGui::PopStyleVar();
		return;
	}

	for (int32_t ColumnIndex = 0; ColumnIndex < ColumnCount; ++ColumnIndex)
	{
		ImGui::TableSetupColumn("##AssetHorizontalCell", ImGuiTableColumnFlags_WidthFixed, ColumnStep);
	}

	bool Navigated = false;
	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	ImFont* Font = ImGui::GetFont();
	for (int32_t RowIndex = 0; RowIndex < RowCount; ++RowIndex)
	{
		for (int32_t ColumnIndex = 0; ColumnIndex < ColumnCount; ++ColumnIndex)
		{
			ImGui::TableNextColumn();
			const size_t Index = static_cast<size_t>(ColumnIndex) * static_cast<size_t>(RowCount) + static_cast<size_t>(RowIndex);
			if (Index >= VisibleEntries.size())
			{
				continue;
			}

			const DirectoryEntry& Entry = *VisibleEntries[Index];
			IMGUI_SCOPED_ID(static_cast<int32_t>(Index));
			const bool IsSelected = Entry.Path == SelectedPath;
			if (IsSelected)
			{
				ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.Accent);
			}
			const bool Pressed = ImGui::Selectable(
				"##AssetHorizontalEntry",
				IsSelected,
				ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_NoPadWithHalfSpacing,
				ImVec2(TileWidth, ItemHeight));
			if (IsSelected)
			{
				ImGui::PopStyleColor();
			}

			const ImVec2 RowMin = ImGui::GetItemRectMin() + ImVec2(UIStyle().AssetBrowser.ContentIndent, 0.0f);
			const ImVec2 RowMax = ImGui::GetItemRectMax();
			const ImU32 TextColor = ImGui::GetColorU32(ImGuiCol_Text);
			const ImVec2 IconMin(RowMin.x + RowPaddingX, RowMin.y);
			const ImVec2 IconMax(IconMin.x + IconSlotWidth, RowMax.y);
			if (Entry.IsDirectory && FolderSmallIcon.TextureId != 0u)
			{
				DrawContainedImage(DrawList, FolderSmallIcon, IconMin, IconMax);
			}
			else if (Entry.IsDirectory)
			{
				DrawCenteredGlyph(DrawList, ICON_ASSET_FOLDER, IconMin, IconMax, ImGui::GetColorU32(UIStyle().Palette.FolderTint));
			}
			else
			{
				DrawCenteredGlyph(DrawList, GetEntryIcon(false, Entry.Extension), IconMin, IconMax, TextColor);
			}

			const float SizeRight = RowMax.x - RightPadding;
			const float SizeLeft = SizeRight - SizeWidth;
			const float DateLeft = SizeLeft - DateGap - DateWidth;
			const float NameLeft = IconMin.x + IconSlotWidth + IconGap;
			const ImVec4 NameClipRect(NameLeft, RowMin.y, DateLeft - UIStyle().AssetBrowser.HorizontalNameClipGapScale * UiScale, RowMax.y);
			DrawList.DrawText(
				Font,
				FontSize,
				ImVec2(NameLeft, RowMin.y + TextOffsetY),
				TextColor,
				Entry.Name.c_str(),
				0.0f,
				&NameClipRect);

			const string TimeText = FormatModifiedTime(Entry.ModifiedTime, Entry.HasModifiedTime);
			DrawList.DrawText(Font, FontSize, ImVec2(DateLeft, RowMin.y + TextOffsetY), TextColor, TimeText.c_str());
			if (!Entry.IsDirectory)
			{
				const string SizeText = FormatByteSize(Entry.Size);
				const float TextWidth = ImGui::CalcTextSize(SizeText.c_str()).x;
				DrawList.DrawText(
					Font,
					FontSize,
					ImVec2(SizeRight - TextWidth, RowMin.y + TextOffsetY),
					TextColor,
					SizeText.c_str());
			}
			DrawEntryToolTip(Entry);

			if (Pressed)
			{
				Select(Entry.Path);
				const bool IsRepeatedDirectoryClick = RegisterDirectoryClick(Entry);
				if (Entry.IsDirectory && (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || IsRepeatedDirectoryClick))
				{
					LastDirectoryClickPath.clear();
					NavigateTo(Entry.Path);
					Navigated = true;
				}
			}
			if (Navigated)
			{
				break;
			}
		}
		if (Navigated)
		{
			break;
		}
	}

	ImGui::EndTable();
	ImGui::PopStyleVar();
}

void AssetBrowserPanel::DrawThumbnails(const std::vector<const DirectoryEntry*>& VisibleEntries)
{
	const float FontSize = ImGui::GetFontSize();
	const float UiScale = FontSize / UIStyle().UiScaleReferenceFontSize;
	const float TextLineHeight = ImGui::GetTextLineHeight();
	const float Gap = FontSize * UIStyle().AssetBrowser.ThumbnailGapScale;
	const float TileTargetWidth = FontSize * UIStyle().AssetBrowser.ThumbnailTargetWidthScale;
	const float OuterPaddingX = std::round(FontSize * UIStyle().AssetBrowser.ThumbnailOuterPaddingXScale);
	const float OuterPaddingTop = std::round(FontSize * UIStyle().AssetBrowser.ThumbnailOuterPaddingTopScale);
	const float AvailableWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x - 2.0f * OuterPaddingX);
	const int32_t ColumnCount = std::max(1, static_cast<int32_t>((AvailableWidth + Gap) / (TileTargetWidth + Gap)));
	const float TileWidth = std::max(1.0f, AvailableWidth / static_cast<float>(ColumnCount) - Gap);
	const float TileHeight = TileWidth + UIStyle().AssetBrowser.ThumbnailTextLines * TextLineHeight;
	const float PreviewPadding = std::round(TileWidth * UIStyle().AssetBrowser.ThumbnailPreviewPaddingFraction);
	const float PreviewSize = std::max(1.0f, TileWidth - 2.0f * PreviewPadding);
	const float LabelTopOffset = TileHeight - UIStyle().AssetBrowser.ThumbnailTextLines * TextLineHeight;
	const float LabelInset = UIStyle().AssetBrowser.ThumbnailLabelInsetScale * UiScale;
	const float LabelWidth = std::max(1.0f, TileWidth - 2.0f * LabelInset);
	const float PreviewTop = PreviewPadding;

	const ImVec2 TableOrigin = ImGui::GetCursorScreenPos();
	/// This offset leaves the first thumbnail's visible left edge 13px from the pane divider.
	ImGui::SetCursorScreenPos(ImVec2(
		TableOrigin.x + OuterPaddingX + UIStyle().AssetBrowser.ContentIndent,
		TableOrigin.y + OuterPaddingTop + UIStyle().AssetBrowser.ContentIndent));
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(Gap * UIStyle().AssetBrowser.ThumbnailCellPaddingFactor, Gap * UIStyle().AssetBrowser.ThumbnailCellPaddingFactor));
	if (!ImGui::BeginTable("AssetBrowserThumbnails", ColumnCount,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_SizingStretchSame |
		ImGuiTableFlags_ScrollY,
		ImVec2(AvailableWidth, 0.0f)))
	{
		ImGui::PopStyleVar();
		return;
	}

	for (int32_t ColumnIndex = 0; ColumnIndex < ColumnCount; ++ColumnIndex)
	{
		ImGui::TableSetupColumn("##AssetThumbnailCell", ImGuiTableColumnFlags_WidthStretch);
	}

	ImFont* Font = ImGui::GetFont();
	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	bool Navigated = false;

	for (size_t Index = 0u; Index < VisibleEntries.size(); ++Index)
	{
		ImGui::TableNextColumn();
		const DirectoryEntry& Entry = *VisibleEntries[Index];
		IMGUI_SCOPED_ID(static_cast<int32_t>(Index));

		const ImVec2 TileMin = ImGui::GetCursorScreenPos();
		const ImVec2 TileMax(TileMin.x + TileWidth, TileMin.y + TileHeight);
		const bool IsSelected = Entry.Path == SelectedPath;
		if (IsSelected)
		{
			ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.Accent);
		}
		const bool Pressed = ImGui::Selectable(
			"##AssetThumbnail",
			IsSelected,
			ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_NoPadWithHalfSpacing,
			ImVec2(TileWidth, TileHeight));
		if (IsSelected)
		{
			ImGui::PopStyleColor();
		}

		AssetThumbnail Thumbnail;
		if (ImGui::IsRectVisible(TileMin, TileMax) &&
			!Entry.IsDirectory && ThumbnailProvider && IsStbImageExtension(Entry.Extension))
		{
			Thumbnail = ThumbnailProvider(Entry.Path);
		}
		const bool HasThumbnail = Thumbnail.TextureId != 0u;
		const ImU32 TextColor = ImGui::GetColorU32(ImGuiCol_Text);
		const ImVec2 PreviewMin(TileMin.x + PreviewPadding, TileMin.y + PreviewTop);
		const ImVec2 PreviewMax(PreviewMin.x + PreviewSize, PreviewMin.y + PreviewSize);

		DrawList.PushClipRect(TileMin, TileMax, true);
		if (Entry.IsDirectory)
		{
			if (FolderLargeIcon.TextureId != 0u)
			{
				DrawContainedImage(DrawList, FolderLargeIcon, PreviewMin, PreviewMax);
			}
			else
			{
				DrawCenteredGlyph(
					DrawList,
					Font,
					PreviewSize * UIStyle().AssetBrowser.ThumbnailFolderFallbackScale,
					ICON_ASSET_FOLDER,
					PreviewMin,
					PreviewMax,
					ImGui::GetColorU32(UIStyle().Palette.FolderTint));
			}
		}
		else if (HasThumbnail)
		{
			DrawContainedImage(DrawList, Thumbnail, PreviewMin, PreviewMax);
		}
		else
		{
			DrawCenteredGlyph(
				DrawList,
				Font,
				PreviewSize * UIStyle().AssetBrowser.ThumbnailFileFallbackScale,
				GetEntryIcon(false, Entry.Extension),
				PreviewMin,
				PreviewMax,
				TextColor);
		}

		DrawCenteredWrappedText(
			DrawList,
			Font,
			FontSize,
			ImVec2(TileMin.x + LabelInset, TileMin.y + LabelTopOffset),
			LabelWidth,
			TextLineHeight,
			2,
			Entry.Name.c_str(),
			TextColor);
		DrawList.PopClipRect();

		DrawEntryToolTip(Entry);
		if (Pressed)
		{
			Select(Entry.Path);
			const bool IsRepeatedDirectoryClick = RegisterDirectoryClick(Entry);
			if (Entry.IsDirectory && (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || IsRepeatedDirectoryClick))
			{
				LastDirectoryClickPath.clear();
				NavigateTo(Entry.Path);
				Navigated = true;
			}
		}

		if (Navigated)
		{
			break;
		}
	}

	ImGui::EndTable();
	ImGui::PopStyleVar();
}

void AssetBrowserPanel::DrawEntryToolTip(const DirectoryEntry& Entry)
{
	string Tooltip = PathToUtf8(Entry.Path, true);
	if (!Entry.IsDirectory &&
		IsStbImageExtension(Entry.Extension) &&
		ThumbnailProvider &&
		ImGui::IsItemHovered())
	{
		const AssetThumbnail Thumbnail = ThumbnailProvider(Entry.Path);
		if (Thumbnail.Width > 0u && Thumbnail.Height > 0u)
		{
			Tooltip += string::format("\n{} x {}", Thumbnail.Width, Thumbnail.Height);
		}
	}
	ImGui::DrawToolTip(Tooltip.c_str());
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

void AssetBrowserPanel::SetCurrentDirectory(const std::filesystem::path& Directory)
{
	CurrentDirectory = Directory;
	DirectoryDirty = true;
	RecursiveCacheDirty = true;
	PathEditing = false;
	PathEditFocusRequested = false;
	RememberNavigationPath(Directory);

	if (!SelectedPath.empty())
	{
		SelectedPath.clear();
		NotifySelectionChanged();
	}
}

void AssetBrowserPanel::NavigateTo(const std::filesystem::path& Directory)
{
	const std::filesystem::path NormalizedDirectory = Directory.lexically_normal();
	if (NormalizedDirectory == CurrentDirectory)
	{
		return;
	}

	BackHistory.push_back(CurrentDirectory);
	ForwardHistory.clear();
	SetCurrentDirectory(NormalizedDirectory);
}

void AssetBrowserPanel::GoBack()
{
	if (BackHistory.empty())
	{
		return;
	}

	ForwardHistory.push_back(CurrentDirectory);
	const std::filesystem::path TargetDirectory = BackHistory.back();
	BackHistory.pop_back();
	SetCurrentDirectory(TargetDirectory);
}

void AssetBrowserPanel::GoForward()
{
	if (ForwardHistory.empty())
	{
		return;
	}

	BackHistory.push_back(CurrentDirectory);
	const std::filesystem::path TargetDirectory = ForwardHistory.back();
	ForwardHistory.pop_back();
	SetCurrentDirectory(TargetDirectory);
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

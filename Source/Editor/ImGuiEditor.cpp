#include "Editor/ImGuiEditor.h"
#include "Editor/Panels/LogConsolePanel.h"
#include "Editor/Panels/SceneViewPanel.h"
#include "Editor/Panels/AssetBrowserPanel.h"
#include "Editor/Panels/SceneOutlinerPanel.h"
#include "Editor/Icons/BlenderIconDat.h"
#include "Editor/Icons/Icons.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/ImGuiExtensions.h"
#include "Editor/BlfPrototypeText.h"
#include "Editor/ImGuiUIStyle.h"
#include "Core/SpdLogging.h"
#include "Paths.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#define NANOSVG_IMPLEMENTATION
#include <nanosvg.h>
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvgrast.h>

namespace
{
	constexpr int32_t BlenderSvgIconColumns = 16;
	constexpr int32_t BlenderSvgIconCellSize = 64;
	constexpr int32_t GeneratedSvgIconColumns = 16;
	constexpr int32_t GeneratedSvgIconCellSize = 64;
	constexpr float GeneratedSvgIconSourceSize = 64.0f;
	constexpr float GeneratedSvgIconArtworkInset = 2.0f;
	constexpr int32_t DatIconColumns = 16;
	constexpr int32_t DatIconCellSize = 64;

	void RasterizeDatIcon(
		const std::vector<BlenderIconDat::Triangle>& Triangles,
		int32_t CellSize,
		std::vector<uint8_t>& CellPixels)
	{
		constexpr int32_t Supersample = 4;
		constexpr float Padding = 2.0f;
		constexpr float SourceSize = 256.0f;
		const int32_t RasterSize = CellSize * Supersample;
		const float Scale =
			(static_cast<float>(CellSize) - Padding * 2.0f) / SourceSize * static_cast<float>(Supersample);
		const float Offset = Padding * static_cast<float>(Supersample);
		std::vector<float> Samples(
			static_cast<size_t>(RasterSize) * static_cast<size_t>(RasterSize) * 4u,
			0.0f);

		for (const BlenderIconDat::Triangle& Triangle : Triangles)
		{
			const ImVec2 P0(
				Offset + Triangle.Points[0].x * Scale,
				Offset + Triangle.Points[0].y * Scale);
			const ImVec2 P1(
				Offset + Triangle.Points[1].x * Scale,
				Offset + Triangle.Points[1].y * Scale);
			const ImVec2 P2(
				Offset + Triangle.Points[2].x * Scale,
				Offset + Triangle.Points[2].y * Scale);

			const float Denom = (P1.y - P2.y) * (P0.x - P2.x) + (P2.x - P1.x) * (P0.y - P2.y);
			if (std::abs(Denom) < 1e-6f)
			{
				continue;
			}
			const float InvDenom = 1.0f / Denom;

			const float MinPointX = std::min(P0.x, std::min(P1.x, P2.x));
			const float MaxPointX = std::max(P0.x, std::max(P1.x, P2.x));
			const float MinPointY = std::min(P0.y, std::min(P1.y, P2.y));
			const float MaxPointY = std::max(P0.y, std::max(P1.y, P2.y));
			const int32_t MinX = std::max(0, static_cast<int32_t>(std::floor(MinPointX)));
			const int32_t MaxX = std::min(RasterSize - 1, static_cast<int32_t>(std::ceil(MaxPointX)));
			const int32_t MinY = std::max(0, static_cast<int32_t>(std::floor(MinPointY)));
			const int32_t MaxY = std::min(RasterSize - 1, static_cast<int32_t>(std::ceil(MaxPointY)));

			const ImU32 Color = Triangle.Color;
			const uint8_t Red = static_cast<uint8_t>((Color >> IM_COL32_R_SHIFT) & 0xFFu);
			const uint8_t Green = static_cast<uint8_t>((Color >> IM_COL32_G_SHIFT) & 0xFFu);
			const uint8_t Blue = static_cast<uint8_t>((Color >> IM_COL32_B_SHIFT) & 0xFFu);
			const uint8_t AlphaByte = static_cast<uint8_t>((Color >> IM_COL32_A_SHIFT) & 0xFFu);
			const float Alpha = static_cast<float>(AlphaByte) / 255.0f;
			if (Alpha <= 0.0f)
			{
				continue;
			}
			const float SourceR = static_cast<float>(Red) / 255.0f * Alpha;
			const float SourceG = static_cast<float>(Green) / 255.0f * Alpha;
			const float SourceB = static_cast<float>(Blue) / 255.0f * Alpha;
			const float InverseAlpha = 1.0f - Alpha;

			for (int32_t Y = MinY; Y <= MaxY; ++Y)
			{
				const float PixelY = static_cast<float>(Y) + 0.5f;
				for (int32_t X = MinX; X <= MaxX; ++X)
				{
					const float PixelX = static_cast<float>(X) + 0.5f;
					const float Weight0 =
						((P1.y - P2.y) * (PixelX - P2.x) + (P2.x - P1.x) * (PixelY - P2.y)) * InvDenom;
					const float Weight1 =
						((P2.y - P0.y) * (PixelX - P2.x) + (P0.x - P2.x) * (PixelY - P2.y)) * InvDenom;
					const float Weight2 = 1.0f - Weight0 - Weight1;
					if (Weight0 < -1e-5f || Weight1 < -1e-5f || Weight2 < -1e-5f)
					{
						continue;
					}

					float* Pixel = Samples.data() +
						(static_cast<size_t>(Y) * static_cast<size_t>(RasterSize) + static_cast<size_t>(X)) * 4u;
					Pixel[0] = SourceR + Pixel[0] * InverseAlpha;
					Pixel[1] = SourceG + Pixel[1] * InverseAlpha;
					Pixel[2] = SourceB + Pixel[2] * InverseAlpha;
					Pixel[3] = Alpha + Pixel[3] * InverseAlpha;
				}
			}
		}

		CellPixels.assign(
			static_cast<size_t>(CellSize) * static_cast<size_t>(CellSize) * 4u,
			0u);
		const float InvSampleCount = 1.0f / static_cast<float>(Supersample * Supersample);
		for (int32_t Y = 0; Y < CellSize; ++Y)
		{
			for (int32_t X = 0; X < CellSize; ++X)
			{
				float SumR = 0.0f;
				float SumG = 0.0f;
				float SumB = 0.0f;
				float SumA = 0.0f;
				for (int32_t SampleY = 0; SampleY < Supersample; ++SampleY)
				{
					for (int32_t SampleX = 0; SampleX < Supersample; ++SampleX)
					{
						const size_t SampleIndex =
							(static_cast<size_t>(Y * Supersample + SampleY) * static_cast<size_t>(RasterSize) +
							static_cast<size_t>(X * Supersample + SampleX)) * 4u;
						SumR += Samples[SampleIndex + 0u];
						SumG += Samples[SampleIndex + 1u];
						SumB += Samples[SampleIndex + 2u];
						SumA += Samples[SampleIndex + 3u];
					}
				}

				const float AverageA = SumA * InvSampleCount;
				uint8_t* Destination = CellPixels.data() +
					(static_cast<size_t>(Y) * static_cast<size_t>(CellSize) + static_cast<size_t>(X)) * 4u;
				if (AverageA > 1e-6f)
				{
					const float InvAverageA = 1.0f / AverageA;
					Destination[0] = static_cast<uint8_t>(std::lround(
						std::clamp(SumR * InvSampleCount * InvAverageA, 0.0f, 1.0f) * 255.0f));
					Destination[1] = static_cast<uint8_t>(std::lround(
						std::clamp(SumG * InvSampleCount * InvAverageA, 0.0f, 1.0f) * 255.0f));
					Destination[2] = static_cast<uint8_t>(std::lround(
						std::clamp(SumB * InvSampleCount * InvAverageA, 0.0f, 1.0f) * 255.0f));
				}
				Destination[3] = static_cast<uint8_t>(std::lround(
					std::clamp(AverageA, 0.0f, 1.0f) * 255.0f));
			}
		}
	}

	Math::Color ToColor(const ImVec4& Value)
	{
		return Math::Color(Value.x, Value.y, Value.z, Value.w);
	}

	struct BlenderIconEntry
	{
		std::string Name;
		std::string Glyph;
	};

	int HexDigit(char Character)
	{
		if (Character >= '0' && Character <= '9')
		{
			return Character - '0';
		}
		if (Character >= 'a' && Character <= 'f')
		{
			return Character - 'a' + 10;
		}
		if (Character >= 'A' && Character <= 'F')
		{
			return Character - 'A' + 10;
		}
		return -1;
	}

	std::string DecodeIconLiteral(std::string_view Literal)
	{
		std::string Glyph;
		for (size_t Index = 0u; Index < Literal.size(); ++Index)
		{
			if (Literal[Index] != '\\' || Index + 1u >= Literal.size())
			{
				Glyph.push_back(Literal[Index]);
				continue;
			}

			const char Escape = Literal[++Index];
			if (Escape == 'x' && Index + 2u < Literal.size())
			{
				const int High = HexDigit(Literal[Index + 1u]);
				const int Low = HexDigit(Literal[Index + 2u]);
				if (High >= 0 && Low >= 0)
				{
					Glyph.push_back(static_cast<char>((High << 4) | Low));
					Index += 2u;
					continue;
				}
			}

			if (Escape == '\\' || Escape == '"' || Escape == '\'')
			{
				Glyph.push_back(Escape);
			}
			else if (Escape == 'n')
			{
				Glyph.push_back('\n');
			}
			else if (Escape == 't')
			{
				Glyph.push_back('\t');
			}
			else
			{
				Glyph.push_back(Escape);
			}
		}
		return Glyph;
	}

	std::vector<BlenderIconEntry> ParseIcons(const char* HeaderFile, const char* MacroPrefix)
	{
		std::vector<BlenderIconEntry> Result;
		std::ifstream Header(Paths::RootPath() / "Source" / "Editor" / "Icons" / HeaderFile);
		std::string Line;
		while (std::getline(Header, Line))
		{
			if (Line.rfind(MacroPrefix, 0u) != 0u)
			{
				continue;
			}

			const size_t NameStart = 8u;
			size_t NameEnd = NameStart;
			while (NameEnd < Line.size() && Line[NameEnd] != ' ' && Line[NameEnd] != '\t' && Line[NameEnd] != '\r')
			{
				++NameEnd;
			}

			const size_t QuoteStart = Line.find('"', NameEnd);
			if (QuoteStart == std::string::npos)
			{
				continue;
			}

			size_t QuoteEnd = QuoteStart + 1u;
			for (; QuoteEnd < Line.size(); ++QuoteEnd)
			{
				if (Line[QuoteEnd] == '"' && Line[QuoteEnd - 1u] != '\\')
				{
					break;
				}
			}
			if (QuoteEnd >= Line.size())
			{
				continue;
			}

			BlenderIconEntry Entry;
			Entry.Name = Line.substr(NameStart, NameEnd - NameStart);
			Entry.Glyph = DecodeIconLiteral(std::string_view(Line).substr(QuoteStart + 1u, QuoteEnd - QuoteStart - 1u));
			if (!Entry.Glyph.empty())
			{
				Result.push_back(std::move(Entry));
			}
		}
		return Result;
	}

	const std::vector<BlenderIconEntry>& GetBlenderIcons()
	{
		static const std::vector<BlenderIconEntry> Icons = ParseIcons("IconsBlenderIcons.h", "#define ICON_BLENDER_");
		return Icons;
	}

	const std::vector<BlenderIconEntry>& GetUnrealIcons()
	{
		static const std::vector<BlenderIconEntry> Icons = ParseIcons("IconsUnrealIcons.h", "#define ICON_UNREAL_");
		return Icons;
	}
}

ImGuiEditor::ImGuiEditor(
	uint32_t AppWindowWidth,
	uint32_t AppWindowHeight,
	std::shared_ptr<RHISceneViewport> ViewportRenderer,
	uint64_t ViewportToolIconTexture,
	FAssetThumbnailProvider AssetThumbnailProvider)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

    ImGuiIO& IO = ImGui::GetIO();
    IO.DisplaySize = ImVec2(static_cast<float>(AppWindowWidth), static_cast<float>(AppWindowHeight));
    /// VulkanImGuiRenderer handles ImTextureData create/update/destroy requests. This must be set
    /// before ImGuiConfiguration loads fonts so the atlas takes the dynamic path instead of
    /// preloading every glyph for one fixed size.
    IO.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    //io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    //io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
    IO.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    //io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    IO.ConfigWindowsMoveFromTitleBarOnly = true;
    //io.ConfigDockingTransparentPayload = true;
	
    Configs = ImGuiConfiguration::Load(Paths::ConfigPath() / "EditorSettings.json");
	FontTestThumbnailProvider = AssetThumbnailProvider;
    
    auto LogPanel = std::make_shared<LogConsolePanel>();
    SpdLogging::Get().RegisterRedirector(LogPanel);
    Panels.emplace_back(LogPanel);

    Panels.emplace_back(std::make_shared<SceneViewPanel>(std::move(ViewportRenderer), ViewportToolIconTexture));

    auto AssetBrowser = std::make_shared<AssetBrowserPanel>(
        std::move(AssetThumbnailProvider),
        Configs ? Configs->GetAssetBrowserTreeWidthFraction() : 0.0f);
    AssetBrowser->SetOnTreeWidthChanged([this](float Fraction)
    {
        if (Configs)
        {
            Configs->SetAssetBrowserTreeWidthFraction(Fraction);
        }
    });
    auto SceneOutliner = std::make_shared<SceneOutlinerPanel>();
    AssetBrowser->SetOnSelectionChanged([SceneOutliner](const std::filesystem::path& Path)
    {
        SceneOutliner->InspectAsset(Path);
    });
    Panels.emplace_back(AssetBrowser);
	Panels.emplace_back(SceneOutliner);
}

ImGuiEditor::~ImGuiEditor()
{
    for (SvgIconAtlasState* Atlas : { &SvgIcons, &SvgUnrealIcons, &GeneratedSvgIcons, &DatIcons })
    {
        if (Atlas->Texture)
        {
            if (ImGui::GetCurrentContext())
            {
                ImGui::UnregisterUserTexture(Atlas->Texture);
            }
            delete Atlas->Texture;
            Atlas->Texture = nullptr;
        }
    }
}

const ImGuiEditorStyle& ImGuiEditor::GetEditorStyle() const
{
	static const ImGuiEditorStyle DefaultStyle;
	const ImGuiTheme* Theme = Configs ? Configs->GetTheme() : nullptr;
	return Theme ? Theme->EditorStyle : DefaultStyle;
}

bool ImGuiEditor::SetDisplayScale(float DisplayScale)
{
	return Configs ? Configs->SetDisplayScale(DisplayScale) : false;
}

void ImGuiEditor::Draw()
{
    const ImGuiEditorStyle& EditorStyle = GetEditorStyle();
    const ImGuiUIStyle& UiStyle = ImGuiUIStyle::Get();
    const ImGuiUIPalette& Palette = UiStyle.Palette;
    DrawMenuBar();
    
    ImGui::PushStyleColor(ImGuiCol_TitleBg, Palette.FieldBackground);
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, Palette.FieldBackground);
    ImGui::PushStyleVar(ImGuiStyleVar_TabBarBorderSize, 0.0f);
    {
        ScopedDockSpace DockPanels("ImGuiEditorPanels", Panels, EditorStyle);
        IMGUI_SCOPED_STYLE(ImGuiStyleVar_WindowPadding, Math::Vector2(EditorStyle.PanelWindowPadding.x, EditorStyle.PanelWindowPadding.y));
        for (auto& Panel : Panels)
        {
            if (!Panel)
            {
                continue;
            }

            const std::string_view Title = Panel->GetTitle();
            const bool IsBottomPanel = Title == "Asset Browser" || Title == "Output Log";
            const bool IsSceneOutliner = Title == "Scene Outliner";
            const bool UseFlatPanelHeader = IsSceneOutliner || IsBottomPanel;
            const bool UseNameHeaderTone = IsSceneOutliner || IsBottomPanel;
            if (UseFlatPanelHeader)
            {
                /// DockNodeUpdateTabBar reads per-window tab colors from window->DockStyle, which
                /// BeginDocked() captures from the active style. Tabs use the Name column header
                /// tone when active and blend into the #1D1D1D strip when inactive.
                const ImVec4 TabBackground = Palette.FieldBackground;
                const ImVec4 SelectedTabBackground = Palette.TableHeader;
                ImGui::PushStyleColor(ImGuiCol_Tab, TabBackground);
                ImGui::PushStyleColor(ImGuiCol_TabHovered, Palette.WidgetDark);
                ImGui::PushStyleColor(ImGuiCol_TabSelected, SelectedTabBackground);
                ImGui::PushStyleColor(ImGuiCol_TabSelectedOverline, SelectedTabBackground);
                ImGui::PushStyleColor(ImGuiCol_TabDimmed, TabBackground);
                ImGui::PushStyleColor(ImGuiCol_TabDimmedSelected, SelectedTabBackground);
                ImGui::PushStyleColor(ImGuiCol_TabDimmedSelectedOverline, SelectedTabBackground);
            }
            if (UseNameHeaderTone)
            {
                /// Bottom panes use the Name column header's tone; Scene Outliner stays at the #1D1D1D strip tone.
                ImGui::PushStyleColor(ImGuiCol_WindowBg, IsBottomPanel ? Palette.TableHeader : Palette.FieldBackground);
            }
            Panel->Draw();

            if (UseNameHeaderTone)
            {
                ImGui::PopStyleColor();
            }
            if (UseFlatPanelHeader)
            {
                ImGui::PopStyleColor(7);
            }
        }

        /// Blender's 3D viewport has no tab strip above it. The Scene panel is the single window in
        /// its dock node, so keep that node's tab bar hidden and let the viewport header sit directly
        /// at the top of the central area.
        for (auto& Panel : Panels)
        {
            if (!Panel || std::string_view(Panel->GetTitle()) != "Scene")
            {
                continue;
            }

            ImGuiWindow* SceneWindow = ImGui::FindWindowByName(Panel->GetWindowName());
            if (SceneWindow && SceneWindow->DockNode && !(SceneWindow->DockNode->LocalFlags & ImGuiDockNodeFlags_NoTabBar))
            {
                SceneWindow->DockNode->SetLocalFlags(SceneWindow->DockNode->LocalFlags | ImGuiDockNodeFlags_NoTabBar);
            }
        }
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    if (ShowThemeEditor)
    {
        auto CurrentTheme = Configs->GetTheme();
        if (ImGui::Begin(CurrentTheme->Name.c_str()))
        {
            ImGui::ShowStyleEditor(CurrentTheme);
            ImGui::End();
        }
    }

    if (ShowAboutWindow)
    {
        ImGui::ShowAboutWindow(&ShowAboutWindow);
    }

    DrawIconWindow();
    DrawUnrealIconWindow();
    DrawSvgIconWindow(
        SvgIcons,
        "Icon-svg",
        "##SvgIconGrid",
        "Icons/icons_svg",
        "Blender SVGs",
        BlenderSvgIconColumns,
        BlenderSvgIconCellSize);
    DrawSvgIconWindow(SvgUnrealIcons, "Icon-svg-unreal", "##SvgUnrealIconGrid", "Icons/icons_svg_unreal", "Unreal SVGs", 32, 32);
    DrawDatIconWindow();
    DrawFontTestWindow();
    DrawCheckBox2TestPopup();
}

void ImGuiEditor::DrawIconWindow()
{
    if (!ShowIconWindow)
    {
        return;
    }

    const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
    const float UiScale = ImGui::GetFontSize() / Ui.UiScaleReferenceFontSize;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(Ui.IconWindow.DefaultWidth * UiScale, Ui.IconWindow.DefaultHeight * UiScale),
        ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Icon", &ShowIconWindow))
    {
        const std::vector<BlenderIconEntry>& Icons = GetBlenderIcons();
        if (Icons.empty())
        {
            ImGui::TextDisabled("Unable to read IconsBlenderIcons.h.");
        }
        else
        {
            ImGui::TextDisabled("%d icons", static_cast<int>(Icons.size()));
            ImGui::Separator();
            const float ButtonSize = Ui.IconWindow.ButtonSize * UiScale;
            const float ButtonSpacing = Ui.IconWindow.ButtonSpacing * UiScale;
            const float AvailableWidth = ImGui::GetContentRegionAvail().x;
            const int32_t ColumnCount = std::max(
                1,
                static_cast<int32_t>((AvailableWidth + ButtonSpacing) / (ButtonSize + ButtonSpacing)));
            if (ImGui::BeginChild("##BlenderIconGrid", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
            {
                for (size_t Index = 0u; Index < Icons.size(); ++Index)
                {
                    if (Index % static_cast<size_t>(ColumnCount) != 0u)
                    {
                        ImGui::SameLine(0.0f, ButtonSpacing);
                    }
                    ImGui::PushID(static_cast<int32_t>(Index));
                    ImGui::Button(Icons[Index].Glyph.c_str(), ImVec2(ButtonSize, ButtonSize));
                    if (ImGui::IsItemHovered())
                    {
                        ImGui::SetTooltip("%s", Icons[Index].Name.c_str());
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
        }
    }
    ImGui::End();
}

void ImGuiEditor::DrawUnrealIconWindow()
{
    if (!ShowUnrealIconWindow)
    {
        return;
    }

    const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
    const float UiScale = ImGui::GetFontSize() / Ui.UiScaleReferenceFontSize;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(Ui.IconWindow.DefaultWidth * UiScale, Ui.IconWindow.DefaultHeight * UiScale),
        ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Icon-Unreal", &ShowUnrealIconWindow))
    {
        const std::vector<BlenderIconEntry>& Icons = GetUnrealIcons();
        if (Icons.empty())
        {
            ImGui::TextDisabled("Unable to read IconsUnrealIcons.h.");
        }
        else
        {
            ImGui::TextDisabled("%d icons", static_cast<int>(Icons.size()));
            ImGui::Separator();
            const float ButtonSize = Ui.IconWindow.ButtonSize * UiScale;
            const float ButtonSpacing = Ui.IconWindow.ButtonSpacing * UiScale;
            const float AvailableWidth = ImGui::GetContentRegionAvail().x;
            const int32_t ColumnCount = std::max(
                1,
                static_cast<int32_t>((AvailableWidth + ButtonSpacing) / (ButtonSize + ButtonSpacing)));
            if (ImGui::BeginChild("##UnrealIconGrid", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
            {
                for (size_t Index = 0u; Index < Icons.size(); ++Index)
                {
                    if (Index % static_cast<size_t>(ColumnCount) != 0u)
                    {
                        ImGui::SameLine(0.0f, ButtonSpacing);
                    }
                    ImGui::PushID(static_cast<int32_t>(Index));
                    ImGui::Button(Icons[Index].Glyph.c_str(), ImVec2(ButtonSize, ButtonSize));
                    if (ImGui::IsItemHovered())
                    {
                        ImGui::SetTooltip("%s", Icons[Index].Name.c_str());
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
        }
    }
    ImGui::End();
}

void ImGuiEditor::EnsureSvgIconAtlas(
    SvgIconAtlasState& Atlas,
    const char* Directory,
    const char* Label,
    int32_t Columns,
    int32_t CellSize)
{
    if (Atlas.Texture || Atlas.Attempted)
    {
        return;
    }
    Atlas.Attempted = true;

    const std::filesystem::path DirectoryPath = Paths::AssetPath() / Directory;
    std::error_code Error;
    std::vector<std::pair<std::string, std::filesystem::path>> Files;
    for (const auto& Entry : std::filesystem::recursive_directory_iterator(
             DirectoryPath, std::filesystem::directory_options::skip_permission_denied, Error))
    {
        std::error_code EntryError;
        if (!Entry.is_regular_file(EntryError) || Entry.path().extension() != ".svg")
        {
            continue;
        }

        std::error_code RelativeError;
        std::filesystem::path Relative = std::filesystem::relative(Entry.path(), DirectoryPath, RelativeError);
        if (Relative.empty())
        {
            Relative = Entry.path().filename();
        }
        std::string Name = Relative.generic_string();
        if (Name.size() >= 4u)
        {
            Name.resize(Name.size() - 4u);
        }
        Files.emplace_back(std::move(Name), Entry.path());
    }
    std::sort(Files.begin(), Files.end(), [](const auto& Left, const auto& Right)
    {
        return Left.first < Right.first;
    });
    if (Files.empty())
    {
        LOG_WARNING(LogDefault, "{}: no .svg files found in \"{}\".", Label, DirectoryPath.generic_string());
        return;
    }

    const int32_t AtlasRows = static_cast<int32_t>((Files.size() + static_cast<size_t>(Columns) - 1u) / static_cast<size_t>(Columns));
    ImTextureData* Texture = IM_NEW(ImTextureData)();
    Texture->UseColors = false;
    Texture->Create(ImTextureFormat_RGBA32, Columns * CellSize, AtlasRows * CellSize);

    Atlas.Names.reserve(Files.size());
    for (const auto& File : Files)
    {
        Atlas.Names.push_back(File.first);
    }

    std::atomic<size_t> NextIndex{ 0u };
    std::atomic<int32_t> FailedCount{ 0 };
    std::mutex FailedMutex;
    std::vector<std::string> FailedNames;
    auto BuildIcons = [&]()
    {
        NSVGrasterizer* Rasterizer = nsvgCreateRasterizer();
        if (!Rasterizer)
        {
            return;
        }

        std::vector<unsigned char> CellPixels(static_cast<size_t>(CellSize) * CellSize * 4u);
        for (;;)
        {
            const size_t Index = NextIndex.fetch_add(1u);
            if (Index >= Files.size())
            {
                break;
            }

            const std::filesystem::path& File = Files[Index].second;
            std::ifstream Input(File, std::ios::binary);
            std::string Svg((std::istreambuf_iterator<char>(Input)), std::istreambuf_iterator<char>());
            NSVGimage* Image = Svg.empty() ? nullptr : nsvgParse(Svg.data(), "px", 96.0f);
            if (!Image || Image->width <= 0.0f || Image->height <= 0.0f)
            {
                if (Image)
                {
                    nsvgDelete(Image);
                }
                ++FailedCount;
                {
                    std::lock_guard Locker(FailedMutex);
                    FailedNames.push_back(Atlas.Names[Index]);
                }
                continue;
            }

            const float Padding = 2.0f;
            const float FitSize = static_cast<float>(CellSize) - Padding * 2.0f;
            const float Scale = std::min(FitSize / Image->width, FitSize / Image->height);
            const float Tx = (static_cast<float>(CellSize) - Image->width * Scale) * 0.5f;
            const float Ty = (static_cast<float>(CellSize) - Image->height * Scale) * 0.5f;
            nsvgRasterize(
                Rasterizer, Image, Tx, Ty, Scale,
                CellPixels.data(), CellSize, CellSize, CellSize * 4);
            nsvgDelete(Image);

            /// The atlas is a white coverage mask tinted by the color widget in ImGui.
            const int32_t CellColumn = static_cast<int32_t>(Index % static_cast<size_t>(Columns));
            const int32_t CellRow = static_cast<int32_t>(Index / static_cast<size_t>(Columns));
            unsigned char* Destination =
                Texture->Pixels +
                static_cast<size_t>(CellRow * CellSize) * Texture->GetPitch() +
                static_cast<size_t>(CellColumn * CellSize) * 4u;
            for (int32_t Y = 0; Y < CellSize; ++Y)
            {
                const unsigned char* SourceRow = CellPixels.data() + static_cast<size_t>(Y) * CellSize * 4u;
                unsigned char* DestinationRow = Destination + static_cast<size_t>(Y) * Texture->GetPitch();
                for (int32_t X = 0; X < CellSize; ++X)
                {
                    DestinationRow[X * 4 + 0] = 255u;
                    DestinationRow[X * 4 + 1] = 255u;
                    DestinationRow[X * 4 + 2] = 255u;
                    DestinationRow[X * 4 + 3] = SourceRow[X * 4 + 3];
                }
            }
        }
        nsvgDeleteRasterizer(Rasterizer);
    };

    const unsigned int ThreadCount = std::min(8u, std::max(1u, std::thread::hardware_concurrency()));
    std::vector<std::thread> Workers;
    Workers.reserve(ThreadCount - 1u);
    for (unsigned int ThreadIndex = 1u; ThreadIndex < ThreadCount; ++ThreadIndex)
    {
        Workers.emplace_back(BuildIcons);
    }
    BuildIcons();
    for (std::thread& Worker : Workers)
    {
        Worker.join();
    }

    Atlas.Texture = Texture;
    Atlas.LoadedCount = static_cast<int32_t>(Atlas.Names.size() - static_cast<size_t>(FailedCount.load()));
    ImGui::RegisterUserTexture(Texture);
    LOG_INFO(LogDefault, "{}: loaded {} of {} into a {}x{} atlas.",
        Label, Atlas.Names.size() - static_cast<size_t>(FailedCount.load()), Atlas.Names.size(), Texture->Width, Texture->Height);
    if (FailedCount.load() > 0)
    {
        LOG_WARNING(LogDefault, "{}: {} files could not be parsed.", Label, FailedCount.load());
        std::sort(FailedNames.begin(), FailedNames.end());
        for (const std::string& Name : FailedNames)
        {
            LOG_WARNING(LogDefault, "{}: failed to parse \"{}.svg\".", Label, Name);
        }
    }
}

void ImGuiEditor::EnsureDatIconAtlas(
    SvgIconAtlasState& Atlas,
    const char* Directory,
    const char* Label,
    int32_t Columns,
    int32_t CellSize)
{
    if (Atlas.Texture || Atlas.Attempted)
    {
        return;
    }
    Atlas.Attempted = true;

    const std::filesystem::path DirectoryPath = Paths::AssetPath() / Directory;
    std::error_code Error;
    std::vector<std::pair<std::string, std::filesystem::path>> Files;
    for (const auto& Entry : std::filesystem::recursive_directory_iterator(
             DirectoryPath, std::filesystem::directory_options::skip_permission_denied, Error))
    {
        std::error_code EntryError;
        if (!Entry.is_regular_file(EntryError) || Entry.path().extension() != ".dat")
        {
            continue;
        }

        std::error_code RelativeError;
        std::filesystem::path Relative = std::filesystem::relative(Entry.path(), DirectoryPath, RelativeError);
        if (Relative.empty())
        {
            Relative = Entry.path().filename();
        }
        std::string Name = Relative.generic_string();
        if (Name.size() >= 4u)
        {
            Name.resize(Name.size() - 4u);
        }
        Files.emplace_back(std::move(Name), Entry.path());
    }
    std::sort(Files.begin(), Files.end(), [](const auto& Left, const auto& Right)
    {
        return Left.first < Right.first;
    });
    if (Files.empty())
    {
        LOG_WARNING(LogDefault, "{}: no .dat files found in \"{}\".", Label, DirectoryPath.generic_string());
        return;
    }

    const int32_t AtlasRows = static_cast<int32_t>(
        (Files.size() + static_cast<size_t>(Columns) - 1u) / static_cast<size_t>(Columns));
    ImTextureData* Texture = IM_NEW(ImTextureData)();
    Texture->UseColors = true;
    Texture->Create(ImTextureFormat_RGBA32, Columns * CellSize, AtlasRows * CellSize);
    std::memset(
        Texture->Pixels,
        0,
        static_cast<size_t>(Texture->GetPitch()) * static_cast<size_t>(Texture->Height));

    Atlas.Names.reserve(Files.size());
    for (const auto& File : Files)
    {
        Atlas.Names.push_back(File.first);
    }

    std::atomic<size_t> NextIndex{ 0u };
    std::atomic<int32_t> FailedCount{ 0 };
    std::mutex FailedMutex;
    std::vector<std::string> FailedNames;
    auto BuildIcons = [&]()
    {
        std::vector<uint8_t> CellPixels(
            static_cast<size_t>(CellSize) * static_cast<size_t>(CellSize) * 4u);
        for (;;)
        {
            const size_t Index = NextIndex.fetch_add(1u);
            if (Index >= Files.size())
            {
                break;
            }

            const std::vector<BlenderIconDat::Triangle> Triangles =
                BlenderIconDat::Load(Files[Index].second);
            if (Triangles.empty())
            {
                ++FailedCount;
                {
                    std::lock_guard Locker(FailedMutex);
                    FailedNames.push_back(Atlas.Names[Index]);
                }
                continue;
            }

            RasterizeDatIcon(Triangles, CellSize, CellPixels);

            const int32_t CellColumn = static_cast<int32_t>(Index % static_cast<size_t>(Columns));
            const int32_t CellRow = static_cast<int32_t>(Index / static_cast<size_t>(Columns));
            unsigned char* Destination =
                Texture->Pixels +
                static_cast<size_t>(CellRow * CellSize) * Texture->GetPitch() +
                static_cast<size_t>(CellColumn * CellSize) * 4u;
            for (int32_t Y = 0; Y < CellSize; ++Y)
            {
                std::memcpy(
                    Destination + static_cast<size_t>(Y) * Texture->GetPitch(),
                    CellPixels.data() + static_cast<size_t>(Y) * CellSize * 4u,
                    static_cast<size_t>(CellSize) * 4u);
            }
        }
    };

    const unsigned int ThreadCount = std::min(8u, std::max(1u, std::thread::hardware_concurrency()));
    std::vector<std::thread> Workers;
    Workers.reserve(ThreadCount - 1u);
    for (unsigned int ThreadIndex = 1u; ThreadIndex < ThreadCount; ++ThreadIndex)
    {
        Workers.emplace_back(BuildIcons);
    }
    BuildIcons();
    for (std::thread& Worker : Workers)
    {
        Worker.join();
    }

    Atlas.Texture = Texture;
    Atlas.LoadedCount = static_cast<int32_t>(
        Atlas.Names.size() - static_cast<size_t>(FailedCount.load()));
    ImGui::RegisterUserTexture(Texture);
    LOG_INFO(LogDefault, "{}: loaded {} of {} into a {}x{} atlas.",
        Label, Atlas.Names.size() - static_cast<size_t>(FailedCount.load()), Atlas.Names.size(),
        Texture->Width, Texture->Height);
    if (FailedCount.load() > 0)
    {
        LOG_WARNING(LogDefault, "{}: {} files could not be parsed.", Label, FailedCount.load());
        std::sort(FailedNames.begin(), FailedNames.end());
        for (const std::string& Name : FailedNames)
        {
            LOG_WARNING(LogDefault, "{}: failed to parse \"{}.dat\".", Label, Name);
        }
    }
}

void ImGuiEditor::DrawDatIconWindow()
{
    if (!DatIcons.Open)
    {
        return;
    }
    EnsureDatIconAtlas(
        DatIcons,
        "Icons/icons_dat",
        "Blender DAT icons",
        DatIconColumns,
        DatIconCellSize);

    const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
    const float UiScale = ImGui::GetFontSize() / Ui.UiScaleReferenceFontSize;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(Ui.IconWindow.DefaultWidth * UiScale, Ui.IconWindow.DefaultHeight * UiScale),
        ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Icon-dat", &DatIcons.Open))
    {
        DrawIconAtlasGrid(
            DatIcons,
            "##DatIconGrid",
            "Icons/icons_dat",
            DatIconColumns,
            DatIconCellSize,
            ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    }
    ImGui::End();
}

void ImGuiEditor::DrawSvgIconWindow(
    SvgIconAtlasState& Atlas,
    const char* WindowTitle,
    const char* ChildId,
    const char* Directory,
    const char* Label,
    int32_t Columns,
    int32_t CellSize)
{
    if (!Atlas.Open)
    {
        return;
    }
    EnsureSvgIconAtlas(Atlas, Directory, Label, Columns, CellSize);

    const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
    const float UiScale = ImGui::GetFontSize() / Ui.UiScaleReferenceFontSize;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(Ui.IconWindow.DefaultWidth * UiScale, Ui.IconWindow.DefaultHeight * UiScale),
        ImGuiCond_FirstUseEver);

    if (ImGui::Begin(WindowTitle, &Atlas.Open))
    {
        ImGui::ColorEdit3("Icon Color", Atlas.Color);
        DrawIconAtlasGrid(
            Atlas,
            ChildId,
            Directory,
            Columns,
            CellSize,
            ImVec4(Atlas.Color[0], Atlas.Color[1], Atlas.Color[2], 1.0f));
    }
    ImGui::End();
}

void ImGuiEditor::DrawIconAtlasGrid(
    SvgIconAtlasState& Atlas,
    const char* ChildId,
    const char* Directory,
    int32_t Columns,
    int32_t CellSize,
    const ImVec4& TintColor)
{
    if (Atlas.LoadedCount == static_cast<int32_t>(Atlas.Names.size()))
    {
        ImGui::TextDisabled("%d icons", static_cast<int>(Atlas.Names.size()));
    }
    else
    {
        ImGui::TextDisabled("%d / %d icons rendered", Atlas.LoadedCount, static_cast<int>(Atlas.Names.size()));
    }
    ImGui::Separator();

    if (Atlas.Names.empty() || !Atlas.Texture)
    {
        ImGui::TextDisabled("Unable to load icons from Assets/%s.", Directory);
        return;
    }

    const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
    const float UiScale = ImGui::GetFontSize() / Ui.UiScaleReferenceFontSize;
    const float ButtonSize = Ui.IconWindow.ButtonSize * UiScale;
    const float ButtonSpacing = Ui.IconWindow.ButtonSpacing * UiScale;
    const float AvailableWidth = ImGui::GetContentRegionAvail().x;
    const int32_t ColumnCount = std::max(
        1,
        static_cast<int32_t>((AvailableWidth + ButtonSpacing) / (ButtonSize + ButtonSpacing)));
    const float AtlasWidth = static_cast<float>(Atlas.Texture->Width);
    const float AtlasHeight = static_cast<float>(Atlas.Texture->Height);

    if (ImGui::BeginChild(ChildId, ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
    {
        for (size_t Index = 0u; Index < Atlas.Names.size(); ++Index)
        {
            if (Index % static_cast<size_t>(ColumnCount) != 0u)
            {
                ImGui::SameLine(0.0f, ButtonSpacing);
            }
            ImGui::PushID(static_cast<int32_t>(Index));
            const float U0 = static_cast<float>(Index % static_cast<size_t>(Columns)) *
                static_cast<float>(CellSize) / AtlasWidth;
            const float V0 = static_cast<float>(Index / static_cast<size_t>(Columns)) *
                static_cast<float>(CellSize) / AtlasHeight;
            ImGui::ImageWithBg(
                Atlas.Texture->GetTexRef(),
                ImVec2(ButtonSize, ButtonSize),
                ImVec2(U0, V0),
                ImVec2(
                    U0 + static_cast<float>(CellSize) / AtlasWidth,
                    V0 + static_cast<float>(CellSize) / AtlasHeight),
                ImVec4(0.0f, 0.0f, 0.0f, 0.0f),
                TintColor);
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Atlas.Names[Index].c_str());
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

bool ImGuiEditor::GetSvgIconUv(
    const SvgIconAtlasState& Atlas,
    const char* Name,
    float SourceSize,
    float ArtworkInset,
    int32_t Columns,
    int32_t CellSize,
    ImVec2& UvMin,
    ImVec2& UvMax) const
{
    if (!Atlas.Texture)
    {
        return false;
    }

    const auto Iterator = std::find(Atlas.Names.begin(), Atlas.Names.end(), Name);
    if (Iterator == Atlas.Names.end())
    {
        return false;
    }

    /// The SVG rasterizer maps the whole source into a cell inset by two pixels. Crop both the
    /// artwork margin and that atlas padding so the artwork fills the checkbox bounds instead
    /// of inheriting transparent margins. The source is expected to be square.
    constexpr float CellPadding = 2.0f;
    const float Scale = (static_cast<float>(CellSize) - CellPadding * 2.0f) / SourceSize;
    const size_t Index = static_cast<size_t>(std::distance(Atlas.Names.cbegin(), Iterator));
    const int32_t Column = static_cast<int32_t>(Index % static_cast<size_t>(Columns));
    const int32_t Row = static_cast<int32_t>(Index / static_cast<size_t>(Columns));
    const float CellLeft = static_cast<float>(Column * CellSize);
    const float CellTop = static_cast<float>(Row * CellSize);
    const float ContentOffset = CellPadding + ArtworkInset * Scale;
    const float ContentSize = (SourceSize - ArtworkInset * 2.0f) * Scale;
    const float AtlasWidth = static_cast<float>(Atlas.Texture->Width);
    const float AtlasHeight = static_cast<float>(Atlas.Texture->Height);
    UvMin = ImVec2(
        (CellLeft + ContentOffset) / AtlasWidth,
        (CellTop + ContentOffset) / AtlasHeight);
    UvMax = ImVec2(
        (CellLeft + ContentOffset + ContentSize) / AtlasWidth,
        (CellTop + ContentOffset + ContentSize) / AtlasHeight);
    return true;
}

void ImGuiEditor::DrawCheckBox2TestPopup()
{
    constexpr const char* PopupName = "Test";
    if (RequestTestPopup)
    {
        RequestTestPopup = false;
        ImGui::OpenPopup(PopupName);
    }
    if (!ImGui::IsPopupOpen(PopupName))
    {
        return;
    }

    const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
    const float UiScale = ImGui::GetFontSize() / Ui.UiScaleReferenceFontSize;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal(PopupName, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::BlenderCheckBox2("BlenderCheckBox2", TestCheckBox2Value);
        ImGui::Spacing();

        EnsureSvgIconAtlas(
            GeneratedSvgIcons,
            "Icons/generated_svg",
            "Generated SVGs",
            GeneratedSvgIconColumns,
            GeneratedSvgIconCellSize);

        ImGui::BlenderCheckBoxIcons Icons;
        const bool HasCheckedIcon = GetSvgIconUv(
            GeneratedSvgIcons,
            "BlenderCheckBox2_checked",
            GeneratedSvgIconSourceSize,
            GeneratedSvgIconArtworkInset,
            GeneratedSvgIconColumns,
            GeneratedSvgIconCellSize,
            Icons.CheckedUvMin,
            Icons.CheckedUvMax);
        const bool HasUncheckedIcon = GetSvgIconUv(
            GeneratedSvgIcons,
            "BlenderCheckBox2_unchecked",
            GeneratedSvgIconSourceSize,
            GeneratedSvgIconArtworkInset,
            GeneratedSvgIconColumns,
            GeneratedSvgIconCellSize,
            Icons.UncheckedUvMin,
            Icons.UncheckedUvMax);
        const bool HasCheckmarkIcon = GetSvgIconUv(
            GeneratedSvgIcons,
            "BlenderCheckBox2_checkmark",
            GeneratedSvgIconSourceSize,
            GeneratedSvgIconArtworkInset,
            GeneratedSvgIconColumns,
            GeneratedSvgIconCellSize,
            Icons.CheckmarkUvMin,
            Icons.CheckmarkUvMax);
        if (HasCheckedIcon && HasUncheckedIcon && HasCheckmarkIcon)
        {
            Icons.Texture = GeneratedSvgIcons.Texture->GetTexRef();
            ImGui::BlenderCheckBox2Svg("BlenderCheckBox2Svg", TestCheckBox2SvgValue, Icons);
        }
        else
        {
            ImGui::TextDisabled(
                "Unable to load BlenderCheckBox2_checked.svg / BlenderCheckBox2_unchecked.svg / "
                "BlenderCheckBox2_checkmark.svg.");
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        if (ImGui::Button("Close", ImVec2(120.0f * UiScale, 0.0f)))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void ImGuiEditor::DrawFontTestWindow()
{
    if (!ShowFontTestWindow)
    {
        return;
    }

    const ImGuiUIStyle& Ui = ImGuiUIStyle::Get();
    const float UiScale = ImGui::GetFontSize() / Ui.UiScaleReferenceFontSize;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(560.0f * UiScale, 520.0f * UiScale), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Font Test", &ShowFontTestWindow))
    {
        static const char* Sample =
            "User Perspective\n"
            "(1) Scene Collection | DamagedHelmet\n"
            "The quick brown fox jumps over the lazy dog";
        const ImU32 TextColor = ImGui::GetColorU32(ImGuiCol_Text);
        const ImU32 ShadowColor = ImGui::GetColorU32(Ui.Palette.ViewLabelShadow);
        const ImVec2 ShadowOffset(Ui.SceneView.ViewLabelShadowOffset, Ui.SceneView.ViewLabelShadowOffset);

        const auto DrawImGuiSample = [&]()
        {
            const ImVec2 SampleStart = ImGui::GetCursorScreenPos();
            ImDrawList* DrawList = ImGui::GetWindowDrawList();
            DrawList->AddText(SampleStart + ShadowOffset, ShadowColor, Sample);
            DrawList->AddText(SampleStart, TextColor, Sample);
            ImGui::Dummy(ImGui::CalcTextSize(Sample));
        };
        const auto DrawPrototypeSample = [&](const char* FontFile)
        {
            const ImVec2 Start = ImGui::GetCursorScreenPos();
            const ImVec2 Size = BlfPrototypeText::DrawText(
                FontTestThumbnailProvider,
                ImGui::GetFontSize(),
                Sample,
                Start,
                TextColor,
                ShadowOffset,
                ShadowColor,
                FontFile);
            ImGui::Dummy(Size);
        };

        {
            IMGUI_SCOPED_FONT("Inter");
            ImGui::TextDisabled("ImGui stb_truetype / Inter (+manual shadow)");
            DrawImGuiSample();
        }
        ImGui::Separator();

        {
            IMGUI_SCOPED_FONT("ProggyForever");
            ImGui::TextDisabled("ImGui stb_truetype / ProggyForever (+manual shadow)");
            DrawImGuiSample();
        }
        ImGui::Separator();

        ImGui::TextDisabled("BlfPrototypeText / Inter: fractional pen + 4 subpixel phases + gamma 1.43 + shadow");
        DrawPrototypeSample("Inter.ttf");
        ImGui::Separator();

        ImGui::TextDisabled("BlfPrototypeText / ProggyForever: same pipeline + shadow");
        DrawPrototypeSample("ProggyForever.ttf");
    }
    ImGui::End();
}

void ImGuiEditor::DrawMenuBar()
{
    const ImGuiEditorStyle& EditorStyle = GetEditorStyle();
    IMGUI_SCOPED_COLOR(ImGuiCol_MenuBarBg, ToColor(EditorStyle.MenuBarBackground));
    IMGUI_SCOPED_COLOR(ImGuiCol_Text, ToColor(EditorStyle.MenuBarText));
    IMGUI_SCOPED_COLOR(ImGuiCol_TextDisabled, ToColor(EditorStyle.MenuBarTextDisabled));
    IMGUI_SCOPED_COLOR(ImGuiCol_Header, ToColor(EditorStyle.MenuHeader));
    IMGUI_SCOPED_COLOR(ImGuiCol_HeaderHovered, ToColor(EditorStyle.MenuHeaderHovered));
    IMGUI_SCOPED_COLOR(ImGuiCol_HeaderActive, ToColor(EditorStyle.MenuHeaderActive));
    IMGUI_SCOPED_COLOR(ImGuiCol_PopupBg, ToColor(EditorStyle.MenuPopupBackground));
    IMGUI_SCOPED_COLOR(ImGuiCol_FrameBg, ToColor(EditorStyle.MenuFrameBackground));
    IMGUI_SCOPED_COLOR(ImGuiCol_FrameBgHovered, ToColor(EditorStyle.MenuFrameBackgroundHovered));
    IMGUI_SCOPED_COLOR(ImGuiCol_FrameBgActive, ToColor(EditorStyle.MenuFrameBackgroundActive));
    IMGUI_SCOPED_COLOR(ImGuiCol_Border, ToColor(EditorStyle.MenuBorder));
    IMGUI_SCOPED_COLOR(ImGuiCol_Separator, ToColor(EditorStyle.MenuSeparator));

    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem(ICON_BLENDER_FILE_NEW " New", "Ctrl+N"))
            {
            }

            if (ImGui::MenuItem(ICON_BLENDER_FILE_FOLDER " Open...", "Ctrl+O"))
            {
            }

            if (ImGui::BeginMenu(ICON_BLENDER_FILE_FOLDER " Open Recent"))
            {
                for (const auto& RecentScene : RecentScenes)
                {
                    if (ImGui::MenuItem(RecentScene.c_str()))
                    {
                    }
                }
                if (!RecentScenes.empty())
                {
                    ImGui::Separator();
                }
                if (ImGui::MenuItem("Clear Recent Files List...", nullptr, false, false))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_FILE_REFRESH " Revert"))
            {
            }
            if (ImGui::BeginMenu(ICON_BLENDER_RECOVER_LAST " Recover"))
            {
                if (ImGui::MenuItem("Auto Save..."))
                {
                }
                if (ImGui::MenuItem("Auto Save Temporary Files..."))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save", "Ctrl+S"))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save As...", "Ctrl+Shift+S"))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save Copy..."))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save Incremental", "Ctrl+Alt+S"))
            {
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_LINK_BLEND " Link..."))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_APPEND_BLEND " Append..."))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_IMAGE " Data Previews"))
            {
            }

            ImGui::Separator();
            if (ImGui::BeginMenu(ICON_BLENDER_IMPORT " Import"))
            {
                if (ImGui::MenuItem("glTF 2.0 (.glb/.gltf)"))
                {
                }
                if (ImGui::MenuItem("Wavefront (.obj)"))
                {
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(ICON_BLENDER_EXPORT " Export"))
            {
                if (ImGui::MenuItem("glTF 2.0 (.glb/.gltf)"))
                {
                }
                if (ImGui::MenuItem("Wavefront (.obj)"))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::BeginMenu(ICON_BLENDER_FILE_3D " External Data"))
            {
                if (ImGui::MenuItem("Pack Resources"))
                {
                }
                if (ImGui::MenuItem("Unpack Resources"))
                {
                }
                if (ImGui::MenuItem("Report Missing Files"))
                {
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(ICON_BLENDER_TRASH " Clean Up"))
            {
                if (ImGui::MenuItem("Purge All"))
                {
                }
                if (ImGui::MenuItem("Recursive Unused Data-Blocks"))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::BeginMenu(ICON_BLENDER_FILE_BLEND " Defaults"))
            {
                if (ImGui::MenuItem("Save Startup File"))
                {
                }
                if (ImGui::MenuItem("Load Factory Settings"))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_QUIT " Quit", "Ctrl+Q"))
            {
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit"))
        {
            if (ImGui::BeginMenu("Theme"))
            {
                auto CurrentTheme = Configs->GetTheme();

                for (auto& [Name, Theme] : Configs->GetThemes())
                {
                    if (ImGui::MenuItem(Name.c_str(), nullptr, CurrentTheme && CurrentTheme->Name == Name))
                    {
                        Configs->SetTheme(Name);
                    }
                }

                if (ImGui::MenuItem("ThemeEditor") && CurrentTheme)
                {
                    ShowThemeEditor = true;
                }

                ImGui::EndMenu();
            }

            if (ImGui::MenuItem("Icon", nullptr, &ShowIconWindow))
            {
            }
            if (ImGui::MenuItem("Icon-Unreal", nullptr, &ShowUnrealIconWindow))
            {
            }
            if (ImGui::MenuItem("Icon-svg", nullptr, &SvgIcons.Open))
            {
            }
            if (ImGui::MenuItem("Icon-svg-unreal", nullptr, &SvgUnrealIcons.Open))
            {
            }
            if (ImGui::MenuItem("Icon-dat", nullptr, &DatIcons.Open))
            {
            }
            if (ImGui::MenuItem("Font Test", nullptr, &ShowFontTestWindow))
            {
            }
            if (ImGui::MenuItem("Test"))
            {
                RequestTestPopup = true;
            }

            ImGui::Separator();
            if (ImGui::MenuItem("Preferences..."))
            {
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem(ICON_BLENDER_QUESTION " Manual"))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_INFO " About RockCat"))
            {
                ShowAboutWindow = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("ThemeEditor"))
            {
                ShowThemeEditor = true;
            }
            ImGui::EndMenu();
        }

        const float UiScale = ImGui::GetFontSize() / EditorStyle.UiScaleReferenceFontSize;
        const float WindowWidth = ImGui::GetWindowWidth();
        const float TabsMaxScreenX =
            ImGui::GetWindowPos().x +
            WindowWidth -
            ImGui::GetStyle().WindowPadding.x -
            EditorStyle.TopbarTabsEndGap * UiScale;

        ImGui::SameLine(0.0f, EditorStyle.TopbarSectionSpacing * UiScale);
        const ImVec2 SeparatorPos = ImGui::GetCursorScreenPos();
        const float HeaderHeight = ImGui::GetFrameHeight();
        ImGui::Dummy(ImVec2(EditorStyle.TopbarSeparatorWidth, HeaderHeight));
        ImGuiDrawList::Get().DrawLine(
            ImVec2(SeparatorPos.x, SeparatorPos.y + EditorStyle.TopbarSeparatorInset * UiScale),
            ImVec2(SeparatorPos.x, SeparatorPos.y + HeaderHeight - EditorStyle.TopbarSeparatorInset * UiScale),
            ImGui::GetColorU32(EditorStyle.TopbarSeparatorColor),
            EditorStyle.TopbarSeparatorThickness);
        ImGui::SameLine(0.0f, EditorStyle.TopbarTabsSpacing * UiScale);

        DrawWorkspaceTabs(TabsMaxScreenX);

        ImGui::EndMainMenuBar();
    }
}

void ImGuiEditor::DrawWorkspaceTabs(float MaxScreenX)
{
    const ImGuiEditorStyle& EditorStyle = GetEditorStyle();
    static const char* const Workspaces[] =
    {
        "Layout",
        "Modeling",
        "Texture Paint",
        "Shading",
    };

    const float UiScale = ImGui::GetFontSize() / EditorStyle.UiScaleReferenceFontSize;
    const float TabHeight = ImGui::GetFrameHeight();
    const float TabPaddingX = EditorStyle.WorkspaceTabPaddingX * UiScale;
    const float TabSpacing = EditorStyle.WorkspaceTabSpacing * UiScale;
    IImGuiDrawList& DrawList = ImGuiDrawList::Get();

    for (int32_t Index = 0; Index < static_cast<int32_t>(sizeof(Workspaces) / sizeof(Workspaces[0])); ++Index)
    {
        const char* const Label = Workspaces[Index];
        const ImVec2 TextSize = ImGui::CalcTextSize(Label);
        const ImVec2 TabSize(TextSize.x + TabPaddingX * 2.0f, TabHeight);
        const ImVec2 TabPos = ImGui::GetCursorScreenPos();

        /// Workspace switching does not exist yet. Stop drawing at the right edge of the topbar.
        if (TabPos.x + TabSize.x > MaxScreenX)
        {
            break;
        }

        const bool Active = Index == ActiveWorkspace;
        const bool Pressed = ImGui::InvisibleButton(Label, TabSize);
        const bool Hovered = ImGui::IsItemHovered();

        if (Active)
        {
            DrawList.FillRect(TabPos, TabPos + TabSize, ImGui::GetColorU32(EditorStyle.WorkspaceTabActiveBackground), EditorStyle.WorkspaceTabRounding * UiScale);
        }
        else if (Hovered)
        {
            DrawList.FillRect(TabPos, TabPos + TabSize, ImGui::GetColorU32(EditorStyle.WorkspaceTabHoveredBackground), EditorStyle.WorkspaceTabRounding * UiScale);
        }

        const ImU32 TextColor = Active
            ? ImGui::GetColorU32(EditorStyle.WorkspaceTabActiveText)
            : (Hovered ? ImGui::GetColorU32(EditorStyle.WorkspaceTabHoveredText) : ImGui::GetColorU32(EditorStyle.WorkspaceTabText));
        DrawList.DrawText(
            ImVec2(TabPos.x + TabPaddingX, TabPos.y + (TabHeight - TextSize.y) * 0.5f),
            TextColor,
            Label);

        if (Pressed)
        {
            ActiveWorkspace = Index;
        }

        ImGui::SameLine(0.0f, TabSpacing);
    }
}

ImGuiEditor::ScopedDockSpace::ScopedDockSpace(const char* const DockSpaceName, const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImGuiEditorStyle& InEditorStyle)
    : Open(true)
    , DockNodeFlags(ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton)
    , WindowFlags(ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus)
    , Name(DockSpaceName)
{
    if (DockNodeFlags & ImGuiDockNodeFlags_DockSpace)
    {
        WindowFlags |= ImGuiWindowFlags_NoBackground;
    }

    auto Viewport = ImGui::GetMainViewport();
    auto Size = Viewport->Size;
    auto Pos = Viewport->Pos;

    const float FrameHeight = ImGui::GetFrameHeight();
    Pos.y += FrameHeight;
    Size.y -= FrameHeight;

    ImGui::SetNextWindowPos(Pos);
    ImGui::SetNextWindowSize(Size);
    ImGui::SetNextWindowViewport(Viewport->ID);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, InEditorStyle.DockSpaceWindowRounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, InEditorStyle.DockSpaceWindowBorderSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, InEditorStyle.DockSpaceWindowPadding);

    ImGui::Begin(Name, &Open, WindowFlags);
    ImGuiIO& IO = ImGui::GetIO();
    if (IO.ConfigFlags & ImGuiConfigFlags_DockingEnable)
    {
        const ImGuiID DockSpaceId = ImGui::GetID(Name);
        const ImVec2 InnerSpacing = ImGui::GetStyle().ItemInnerSpacing;
        const ImGuiUIStyle& UiStyle = ImGuiUIStyle::Get();
        const float UiScale = ImGui::GetFontSize() / UiStyle.UiScaleReferenceFontSize;
        const float TabHeight = UiStyle.PanelHeaderHeight * UiScale;
        const float TabPaddingY = std::max(0.0f, (TabHeight - ImGui::GetFontSize()) * 0.5f);
        /// DockNodeUpdateTabBar reads these stock style values during DockSpace(); restore the
        /// regular widget padding immediately afterwards so only dock tabs use the custom layout.
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, TabPaddingY));
        ImGui::PushStyleVar(ImGuiStyleVar_TabMinWidthBase, UiStyle.BottomTabWidth * UiScale);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(ImGuiUIStyle::Get().BottomTabSpacing, InnerSpacing.y));
        ImGui::DockSpace(DockSpaceId, ImVec2(0.0f, 0.0f), DockNodeFlags);
        ImGui::PopStyleVar(3);

        /// On the first run there is no saved layout to restore: a fresh dock space has a single
        /// node. Build the default arrangement once, after that the persisted imgui.ini layout
        /// (including whatever the user dragged around) is left alone.
        ImGuiDockNode* RootNode = ImGui::DockBuilderGetNode(DockSpaceId);
        if (RootNode && !RootNode->ChildNodes[0] && !RootNode->ChildNodes[1])
        {
            RebuildDefaultLayout(Panels, Size, InEditorStyle);
        }
    }
}

ImGuiEditor::ScopedDockSpace::~ScopedDockSpace()
{
    ImGui::PopStyleVar(3);
    ImGui::End();
}

void ImGuiEditor::ScopedDockSpace::RebuildDefaultLayout(const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImVec2& DockSpaceSize, const ImGuiEditorStyle& InEditorStyle)
{
    const char* LogWindow = nullptr;
    const char* SceneWindow = nullptr;
    const char* AssetBrowserWindow = nullptr;
    const char* SceneOutlinerWindow = nullptr;

    for (const auto& Panel : Panels)
    {
        if (!Panel)
        {
            continue;
        }

        const std::string_view Title(Panel->GetTitle());
        if (Title == "Output Log")
        {
            LogWindow = Panel->GetWindowName();
        }
        else if (Title == "Scene")
        {
            SceneWindow = Panel->GetWindowName();
        }
        else if (Title == "Asset Browser")
        {
            AssetBrowserWindow = Panel->GetWindowName();
        }
        else if (Title == "Scene Outliner")
        {
            SceneOutlinerWindow = Panel->GetWindowName();
        }
    }

    const ImGuiID DockSpaceId = ImGui::GetID(Name);
    ImGui::DockBuilderRemoveNode(DockSpaceId);
    ImGui::DockBuilderAddNode(DockSpaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(DockSpaceId, DockSpaceSize);

    /// Scene stays as the central node. Scene Outliner takes the right edge and the bottom is shared
    /// between the asset browser on the left and the log console on the right.
    ImGuiID CenterId = DockSpaceId;
    const ImGuiID SceneOutlinerId = ImGui::DockBuilderSplitNode(CenterId, ImGuiDir_Right, InEditorStyle.InspectorSplit, nullptr, &CenterId);
    ImGuiID BottomId = ImGui::DockBuilderSplitNode(CenterId, ImGuiDir_Down, InEditorStyle.BottomSplit, nullptr, &CenterId);
    const ImGuiID AssetBrowserId = ImGui::DockBuilderSplitNode(BottomId, ImGuiDir_Left, InEditorStyle.AssetBrowserSplit, nullptr, &BottomId);
    const ImGuiID LogId = BottomId;

    if (LogWindow)
    {
        ImGui::DockBuilderDockWindow(LogWindow, LogId);
    }
    if (SceneWindow)
    {
        ImGui::DockBuilderDockWindow(SceneWindow, CenterId);
    }
    if (AssetBrowserWindow)
    {
        ImGui::DockBuilderDockWindow(AssetBrowserWindow, AssetBrowserId);
    }
    if (SceneOutlinerWindow)
    {
        ImGui::DockBuilderDockWindow(SceneOutlinerWindow, SceneOutlinerId);
    }

    ImGui::DockBuilderFinish(DockSpaceId);
}

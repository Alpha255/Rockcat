#include "Editor/ImGuiConfiguration.h"
#include "Core/SpdLogging.h"
#include "Editor/Icons/Icons.h"
#include "Paths.h"

#include <cmath>
#include <cstdio>

const std::map<std::string, ImGuiFont>* ImGuiScopedFont::AllFonts = nullptr;

namespace
{
	/// Size of every font that has no size recorded in the asset, in logical units.
	static constexpr float kDefaultFontSize = 14.0f;

	/// Below this a change of density is not worth rebuilding the atlas for.
	static constexpr float kMinimumScaleStep = 0.01f;
}

void ImGuiConfiguration::OnPostLoad()
{
	LoadDefaultFonts();
	LoadDefaultThemes();
}

void ImGuiConfiguration::LoadDefaultFonts()
{
	auto& IO = ImGui::GetIO();
	IO.FontGlobalScale = 1.0f;

	/// The renderer supports ImGuiBackendFlags_RendererHasTextures, so ImGui builds and resizes the
	/// atlas lazily. Reloading the fonts here just refreshes the source configuration for the new
	/// reference size; the actual glyphs will be rasterized at the size they are drawn at.
	IO.Fonts->Clear();
	IO.FontDefault = nullptr;

	auto AddFont = [this, &IO](const std::filesystem::path& FontPath) -> bool {
		assert(std::filesystem::exists(FontPath));

		const float DefaultFontSize = kDefaultFontSize * DisplayScale;
		bool MergeWithIconFont = false;
		auto FontName = FontPath.stem().string();
		auto FontIt = Fonts.find(FontName);
		if (FontIt == Fonts.end())
		{
			auto& FontConfig = Fonts.insert(std::make_pair(FontName, ImGuiFont
				{
					ImGuiFontConfigs(),
					IO.Fonts->AddFontFromFileTTF(FontPath.string().c_str(), DefaultFontSize)
				})).first->second.Configs;
			/// ImFontConfig::Name is a fixed size char array. snprintf truncates and always
			/// terminates, which is what the MSVC-only strcpy_s was being used for here.
			std::snprintf(FontConfig.Name, sizeof(FontConfig.Name), "%s", FontName.c_str());
			MergeWithIconFont = FontConfig.MergeIconFont;
		}
		else
		{
			/// Configs is the source size straight out of the asset and has to stay that way, with
			/// the density multiplied on the way out only - otherwise a second rebuild would scale
			/// an already scaled size again. SizePixels wins over the size argument next to it, so
			/// it gets the same treatment; GlyphRanges points into the payload of that very entry,
			/// which outlives the call, hence copying is safe.
			const ImGuiFontConfigs& SourceConfigs = FontIt->second.Configs;
			const float SourceSize = SourceConfigs.SizePixels > 0.0f ? SourceConfigs.SizePixels : SourceConfigs.FontSize;
			const float ScaledFontSize = SourceSize * DisplayScale;

			ImGuiFontConfigs ScaledConfigs = SourceConfigs;
			ScaledConfigs.SizePixels = ScaledFontSize;
			/// stb_truetype has no hinting. Its automatic horizontal oversampling plus fractional
			/// glyph advances softens small UI text, so snap regular UI fonts to whole pixels and
			/// let the automatic oversampling drop to 1x. Merged icon fonts keep their own setup.
			if (!ScaledConfigs.MergeMode)
			{
				ScaledConfigs.PixelSnapH = true;
			}

			FontIt->second.Font = IO.Fonts->AddFontFromFileTTF(FontPath.string().c_str(),
				ScaledFontSize,
				&ScaledConfigs,
				ScaledConfigs.GlyphRanges);
			MergeWithIconFont = FontIt->second.Configs.MergeIconFont;
		}

		return MergeWithIconFont;
	};

	for (auto& Entry : std::filesystem::directory_iterator(Paths::FontPath()))
	{
		if (Entry.is_directory())
		{
			continue;
		}

		if (AddFont(Entry.path()))
		{
			AddFont(Paths::FontPath() / ICON_FONT);
			AddFont(Paths::FontPath() / ICON_FONT_BLENDER);
			/// The generated Unreal font has its private-use codepoints remapped to Plane 15
			/// U+F2000..U+F32E3 so it can be merged after the Blender/MDI sources without overlap.
			AddFont(Paths::FontPath() / ICON_FONT_UNREAL);
		}
	}

	/// With ImGuiBackendFlags_RendererHasTextures set, the atlas is built lazily by ImGui and
	/// glyphs are rasterized on demand. Do not call Build() or GetTexDataAsRGBA32() here: they are
	/// legacy preload paths and would bake the whole font atlas for a single fixed size.
	ImGuiScopedFont::AllFonts = &Fonts;
	/// The bundled Inter.ttf is Blender's Inter 4.000 default UI font; other fonts can still
	/// be selected through EditorSettings.DefaultFont.
	const std::string SelectedFont = DefaultFont.empty() ? std::string("Inter") : DefaultFont;
	auto FontIt = Fonts.find(SelectedFont);
	if (FontIt != Fonts.end() && FontIt->second.Font)
	{
		IO.FontDefault = FontIt->second.Font;
	}

	//Save(true);
}

void ImGuiConfiguration::LoadDefaultThemes()
{
#if 0
	{
		ImGui::StyleColorsDark();
		auto& Style = ImGui::GetStyle();
		ImTheme Dark(Paths::EditorThemePath() / "Dark.json", Style);
		Dark.Save(true);
	}

	{
		ImGui::StyleColorsLight();
		auto& Style = ImGui::GetStyle();
		ImTheme Light(Paths::EditorThemePath() / "Light.json", Style);
		Light.Save(true);
	}

	{
		ImGui::StyleColorsClassic();
		auto& Style = ImGui::GetStyle();
		ImTheme Classic(Paths::EditorThemePath() / "Classic.json", Style);
		Classic.Save(true);
	}
#endif

	for (auto& Entry : std::filesystem::recursive_directory_iterator(Paths::EditorThemePath()))
	{
		auto ThemePath = Entry.path();
		auto ThemeName = ThemePath.stem().string();
		if (!Themes.contains(ThemeName))
		{
			auto LoadedTheme = ImTheme::Load(ThemePath);
			LoadedTheme->Name = ThemeName;
			Themes.insert(std::make_pair(ThemeName, std::move(LoadedTheme)));
		}
		else
		{
			LOG_ERROR(LogDefault, "Duplicated ImGui editor theme in different directory!");
		}
	}
	
	SetTheme(DefaultTheme, true);
}

void ImGuiConfiguration::SetTheme(const char* const ThemeName, bool Force)
{
	SetTheme(std::string(ThemeName ? ThemeName : ""), Force);
}

void ImGuiConfiguration::ApplyTheme()
{
	if (Theme)
	{
		/// Re-assigns the selected theme and stretches it to the current density afterwards. The
		/// style object is replaced wholesale by the assignment, so this has to run after every
		/// theme switch and after in-place edits from the theme editor.
		/// Themes carry paddings, radii and indents authored in logical units, so they have to be
		/// stretched once the whole UI moves to another density.
		ImGui::GetStyle() = static_cast<const ImGuiStyle&>(*Theme);
		ImGui::GetStyle().ScaleAllSizes(DisplayScale);
		/// Blender rounds both the menu background and the highlighted rows inside it. Menu items
		/// are ImGui selectables, so mirror the popup radius onto them centrally.
		ImGui::GetStyle().MenuItemRounding = ImGui::GetStyle().PopupRounding;
	}
}

void ImGuiConfiguration::SetTheme(const std::string& ThemeName, bool Force)
{
	if (!ThemeName.empty() && (DefaultTheme != ThemeName || Force))
	{
		auto ThemeIt = Themes.find(ThemeName);
		if (ThemeIt != Themes.end())
		{
			DefaultTheme = ThemeName;
			Theme = ThemeIt->second.get();
			ImTheme::SetCurrent(Theme);
			ApplyTheme();
		}
	}
}

bool ImGuiConfiguration::SetDisplayScale(float InDisplayScale)
{
	if (!ImGui::GetCurrentContext() || InDisplayScale <= 0.0f ||
		std::fabs(InDisplayScale - this->DisplayScale) < kMinimumScaleStep)
	{
		return false;
	}

	this->DisplayScale = InDisplayScale;

	LoadDefaultFonts();
	ApplyTheme();
	/// Style.FontSizeBase is applied by ImGui on the next frame. Keep it in sync with the density
	/// after rebuilding the font sources; the dynamic atlas will rasterize the new size on demand.
	ImGui::GetStyle().FontSizeBase = kDefaultFontSize * DisplayScale;

	return true;
}

ImGuiConfiguration::~ImGuiConfiguration()
{
	Save(true);
}

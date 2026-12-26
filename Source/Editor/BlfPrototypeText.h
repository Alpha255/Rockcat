#pragma once

#define STBRP_STATIC
#define STB_RECT_PACK_IMPLEMENTATION
#include <imgui/imstb_rectpack.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include <imgui/imstb_truetype.h>

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include "Editor/AssetThumbnailProvider.h"
#include "Paths.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

/// Throw-away BLF-style text prototype. It intentionally bypasses ImGui's ImFont::RenderText()
/// and paints glyph quads itself so that Blender's fractional pen / 4-phase subpixel positioning
/// can be evaluated before deciding whether the editor UI should adopt it globally.
namespace BlfPrototypeText
{
	struct FGlyph
	{
		int XOffset = 0;
		int YOffset = 0;
		int Width = 0;
		int Height = 0;
		int U0 = 0;
		int V0 = 0;
		float Advance = 0.0f;
		bool Visible = false;
	};

	struct FState
	{
		bool Initialized = false;
		bool TextureReady = false;
		std::string FontFile;
		float FontSize = 0.0f;
		float Scale = 0.0f;
		float Ascent = 0.0f;
		float LineHeight = 0.0f;
		std::vector<unsigned char> FontData;
		stbtt_fontinfo Font{};
		std::vector<unsigned char> AtlasPixels;
		std::unordered_map<uint64_t, FGlyph> Glyphs;
		ImTextureID TextureId = 0;
		int Width = 256;
		int Height = 256;
		int PackX = 1;
		int PackY = 1;
		int RowHeight = 0;
	};

	inline const std::array<unsigned char, 256>& GetGammaTable()
	{
		static const std::array<unsigned char, 256> Table = []()
		{
			std::array<unsigned char, 256> Values{};
			for (int Index = 0; Index < 256; ++Index)
			{
				Values[Index] = static_cast<unsigned char>(
					std::pow(static_cast<float>(Index) / 256.0f, 1.0f / 1.43f) * 256.0f);
			}
			return Values;
		}();
		return Table;
	}

	inline bool SaveTga(const std::filesystem::path& Path, int Width, int Height, const std::vector<unsigned char>& Rgba)
	{
		std::ofstream File(Path, std::ios::binary);
		if (!File)
		{
			return false;
		}

		unsigned char Header[18] = {};
		Header[2] = 2; // uncompressed true-colour
		Header[12] = static_cast<unsigned char>(Width & 0xFF);
		Header[13] = static_cast<unsigned char>((Width >> 8) & 0xFF);
		Header[14] = static_cast<unsigned char>(Height & 0xFF);
		Header[15] = static_cast<unsigned char>((Height >> 8) & 0xFF);
		Header[16] = 32;
		Header[17] = 0x28; // 8 alpha bits + top-left origin
		File.write(reinterpret_cast<const char*>(Header), sizeof(Header));

		std::vector<unsigned char> Row(static_cast<size_t>(Width) * 4u);
		for (int Y = 0; Y < Height; ++Y)
		{
			for (int X = 0; X < Width; ++X)
			{
				const unsigned char* P = &Rgba[(static_cast<size_t>(Y) * Width + X) * 4u];
				Row[X * 4 + 0] = P[2];
				Row[X * 4 + 1] = P[1];
				Row[X * 4 + 2] = P[0];
				Row[X * 4 + 3] = P[3];
			}
			File.write(reinterpret_cast<const char*>(Row.data()), static_cast<std::streamsize>(Row.size()));
		}
		return static_cast<bool>(File);
	}

	inline uint64_t MakeKey(unsigned int Codepoint, int Phase)
	{
		return (static_cast<uint64_t>(Codepoint) << 3u) | static_cast<uint64_t>(Phase);
	}

	inline void AddGlyphPhases(FState& State, unsigned int Codepoint)
	{
		const int GlyphIndex = stbtt_FindGlyphIndex(&State.Font, static_cast<int>(Codepoint));
		int Advance = 0;
		int LeftSideBearing = 0;
		stbtt_GetGlyphHMetrics(&State.Font, GlyphIndex, &Advance, &LeftSideBearing);
		const float AdvancePixels = Advance * State.Scale;
		const std::array<unsigned char, 256>& Gamma = GetGammaTable();

		for (int Phase = 0; Phase < 4; ++Phase)
		{
			FGlyph Glyph;
			Glyph.Advance = AdvancePixels;
			if (GlyphIndex != 0)
			{
				int X0 = 0;
				int Y0 = 0;
				int X1 = 0;
				int Y1 = 0;
				const float ShiftX = Phase * 0.25f;
				stbtt_GetGlyphBitmapBoxSubpixel(&State.Font, GlyphIndex, State.Scale, State.Scale,
					ShiftX, 0.0f, &X0, &Y0, &X1, &Y1);
				const int GlyphWidth = X1 - X0;
				const int GlyphHeight = Y1 - Y0;
				if (GlyphWidth > 0 && GlyphHeight > 0)
				{
					if (State.PackX + GlyphWidth + 1 > State.Width)
					{
						State.PackX = 1;
						State.PackY += State.RowHeight + 1;
						State.RowHeight = 0;
					}
					if (State.PackY + GlyphHeight + 1 > State.Height)
					{
						/// The demo string is small enough for 256x256; bail out gracefully if a
						/// custom string ever exceeds it.
						State.Glyphs[MakeKey(Codepoint, Phase)] = Glyph;
						continue;
					}

					std::vector<unsigned char> Mask(static_cast<size_t>(GlyphWidth) * GlyphHeight);
					stbtt_MakeGlyphBitmapSubpixel(
						&State.Font,
						Mask.data(),
						GlyphWidth,
						GlyphHeight,
						GlyphWidth,
						State.Scale,
						State.Scale,
						ShiftX,
						0.0f,
						GlyphIndex);
					for (int Y = 0; Y < GlyphHeight; ++Y)
					{
						for (int X = 0; X < GlyphWidth; ++X)
						{
							const size_t AtlasIndex =
								(static_cast<size_t>(State.PackY + Y) * State.Width + State.PackX + X) * 4u;
							State.AtlasPixels[AtlasIndex + 3] = Gamma[Mask[static_cast<size_t>(Y) * GlyphWidth + X]];
						}
					}

					Glyph.XOffset = X0;
					Glyph.YOffset = Y0;
					Glyph.Width = GlyphWidth;
					Glyph.Height = GlyphHeight;
					Glyph.U0 = State.PackX;
					Glyph.V0 = State.PackY;
					Glyph.Visible = true;
					State.PackX += GlyphWidth + 1;
					State.RowHeight = std::max(State.RowHeight, GlyphHeight);
				}
			}
			State.Glyphs[MakeKey(Codepoint, Phase)] = Glyph;
		}
	}

	inline bool Initialize(
		FState& State,
		FAssetThumbnailProvider& Provider,
		float FontSize,
		const char* SampleText,
		const char* FontFile)
	{
		const std::filesystem::path FontPath = Paths::FontPath() / FontFile;
		std::ifstream FontStream(FontPath, std::ios::binary | std::ios::ate);
		const std::streamoff Size = FontStream ? static_cast<std::streamoff>(FontStream.tellg()) : 0;
		if (!FontStream || Size <= 0 || Size > 32 * 1024 * 1024)
		{
			return false;
		}
		State.FontData.resize(static_cast<size_t>(Size));
		FontStream.seekg(0, std::ios::beg);
		if (!FontStream.read(reinterpret_cast<char*>(State.FontData.data()), Size))
		{
			return false;
		}
		if (!stbtt_InitFont(&State.Font, State.FontData.data(), stbtt_GetFontOffsetForIndex(State.FontData.data(), 0)))
		{
			return false;
		}

		State.FontSize = FontSize;
		State.Scale = stbtt_ScaleForPixelHeight(&State.Font, FontSize);
		int Ascent = 0;
		int Descent = 0;
		int LineGap = 0;
		stbtt_GetFontVMetrics(&State.Font, &Ascent, &Descent, &LineGap);
		State.Ascent = std::ceil(Ascent * State.Scale);
		State.LineHeight = std::ceil((Ascent - Descent + LineGap) * State.Scale);
		State.AtlasPixels.assign(static_cast<size_t>(State.Width) * State.Height * 4u, 0);
		for (size_t Index = 0; Index < State.AtlasPixels.size(); Index += 4u)
		{
			State.AtlasPixels[Index + 0] = 255;
			State.AtlasPixels[Index + 1] = 255;
			State.AtlasPixels[Index + 2] = 255;
		}

		const char* TextEnd = SampleText + std::strlen(SampleText);
		const char* Cursor = SampleText;
		while (Cursor < TextEnd)
		{
			unsigned int Codepoint = 0;
			Cursor += ImTextCharFromUtf8(&Codepoint, Cursor, TextEnd);
			if (Codepoint == '\n' || Codepoint == '\r' || Codepoint == '\t')
			{
				continue;
			}
			if (State.Glyphs.find(MakeKey(Codepoint, 0)) == State.Glyphs.end())
			{
				AddGlyphPhases(State, Codepoint);
			}
		}

		State.FontFile = FontFile;
		char PathName[160];
		std::snprintf(PathName, sizeof(PathName), "blf_prototype_%s_%d.tga",
			FontPath.stem().string().c_str(), static_cast<int>(FontSize * 64.0f));
		const std::filesystem::path AtlasPath = Paths::RootPath() / "Out" / PathName;
		if (!SaveTga(AtlasPath, State.Width, State.Height, State.AtlasPixels))
		{
			return false;
		}
		const AssetThumbnail Thumbnail = Provider(AtlasPath);
		State.TextureId = static_cast<ImTextureID>(Thumbnail.TextureId);
		State.TextureReady = State.TextureId != 0u;
		State.Initialized = true;
		return State.TextureReady;
	}

	inline ImVec2 DrawText(
		FAssetThumbnailProvider& Provider,
		float FontSize,
		const char* Text,
		const ImVec2& TopLeft,
		ImU32 Color,
		const ImVec2& ShadowOffset = ImVec2(0.0f, 0.0f),
		ImU32 ShadowColor = 0u,
		const char* FontFile = "Inter.ttf")
	{
		static std::unordered_map<std::string, FState> States;
		const std::string StateKey =
			std::string(FontFile) + "#" + std::to_string(static_cast<int>(std::lround(FontSize * 64.0f)));
		FState& State = States[StateKey];
		if (!State.Initialized)
		{
			State = FState{};
			if (!Initialize(State, Provider, FontSize, Text, FontFile))
			{
				return ImVec2(0.0f, 0.0f);
			}
		}
		else if (!State.TextureReady)
		{
			return ImVec2(0.0f, 0.0f);
		}

		ImDrawList* DrawList = ImGui::GetWindowDrawList();
		const ImTextureRef TextureRef(State.TextureId);
		const char* TextEnd = Text + std::strlen(Text);
		float MaxX = TopLeft.x;
		float MaxY = TopLeft.y;
		const bool HasShadow = (ShadowColor & IM_COL32_A_MASK) != 0u;
		const int PassCount = HasShadow ? 2 : 1;
		for (int Pass = 0; Pass < PassCount; ++Pass)
		{
			/// Pass 0 is the glyph shadow, pass 1 is the normal text. Both passes use the same
			/// fractional pen positions and subpixel phases; only the quad origin and color differ.
			const bool IsShadowPass = HasShadow && Pass == 0;
			const ImVec2 Offset = IsShadowPass ? ShadowOffset : ImVec2(0.0f, 0.0f);
			const ImU32 PassColor = IsShadowPass ? ShadowColor : Color;
			const char* Cursor = Text;
			int PreviousGlyph = 0;
			float PenX = TopLeft.x + Offset.x;
			float BaselineY = TopLeft.y + Offset.y + State.Ascent;

			while (Cursor < TextEnd)
			{
				unsigned int Codepoint = 0;
				Cursor += ImTextCharFromUtf8(&Codepoint, Cursor, TextEnd);
				if (Codepoint == '\r')
				{
					continue;
				}
				if (Codepoint == '\n')
				{
					PenX = TopLeft.x + Offset.x;
					BaselineY += State.LineHeight;
					PreviousGlyph = 0;
					continue;
				}

				const int GlyphIndex = stbtt_FindGlyphIndex(&State.Font, static_cast<int>(Codepoint));
				if (PreviousGlyph != 0 && GlyphIndex != 0)
				{
					float Kerning = stbtt_GetGlyphKernAdvance(&State.Font, PreviousGlyph, GlyphIndex) * State.Scale;
					if (State.FontSize < 25.0f)
					{
						Kerning *= State.FontSize / 25.0f;
					}
					PenX += Kerning;
				}

				const float Fraction = PenX - std::floor(PenX);
				const int Phase = std::clamp(static_cast<int>(Fraction * 4.0f), 0, 3);
				const FGlyph* Glyph = nullptr;
				if (const auto It = State.Glyphs.find(MakeKey(Codepoint, Phase)); It != State.Glyphs.end())
				{
					Glyph = &It->second;
				}
				if (!Glyph)
				{
					PreviousGlyph = GlyphIndex;
					continue;
				}

				if (Glyph->Visible)
				{
					const float X = std::floor(PenX) + Glyph->XOffset;
					const float Y = BaselineY + Glyph->YOffset;
					const float U0 = static_cast<float>(Glyph->U0) / State.Width;
					const float V0 = static_cast<float>(Glyph->V0) / State.Height;
					const float U1 = static_cast<float>(Glyph->U0 + Glyph->Width) / State.Width;
					const float V1 = static_cast<float>(Glyph->V0 + Glyph->Height) / State.Height;
					DrawList->AddImage(TextureRef, ImVec2(X, Y), ImVec2(X + Glyph->Width, Y + Glyph->Height),
						ImVec2(U0, V0), ImVec2(U1, V1), PassColor);
					MaxX = std::max(MaxX, X + Glyph->Width);
					MaxY = std::max(MaxY, Y + Glyph->Height);
				}

				PenX += Glyph->Advance;
				MaxX = std::max(MaxX, PenX);
				PreviousGlyph = GlyphIndex;
			}
		}

		return ImVec2(MaxX - TopLeft.x, MaxY - TopLeft.y);
	}
}

#pragma once

#include "Editor/ImGuiConfiguration.h"
#include "Editor/Theme/ImThemeEditor.h"
#include "Editor/AssetThumbnailProvider.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class RHISceneViewport;
struct ImTextureData;

class ImGuiEditor
{
public:
	ImGuiEditor(
		uint32_t AppWindowWidth,
		uint32_t AppWindowHeight,
		std::shared_ptr<RHISceneViewport> ViewportRenderer = nullptr,
		uint64_t ViewportToolIconTexture = 0u,
		FAssetThumbnailProvider AssetThumbnailProvider = {});
	~ImGuiEditor();

	void Draw();

	/// Device pixels per logical pixel the UI should be laid out at, 1.0 at 96 DPI. Returns whether
	/// the font sources and style changed. The GPU backend picks up the dynamic font atlas updates
	/// through ImTextureData during rendering.
	bool SetDisplayScale(float DisplayScale);
protected:
private:
	struct ScopedDockSpace
	{
		ScopedDockSpace(const char* const DockSpaceName, const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImDockStyle& InDockStyle);
		~ScopedDockSpace();

		void RebuildDefaultLayout(const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImVec2& DockSpaceSize, const ImDockStyle& InDockStyle);

		bool Open;
		ImGuiDockNodeFlags DockNodeFlags;
		ImGuiWindowFlags WindowFlags;
		const char* const Name;
	};

	struct SvgIconAtlasState
	{
		bool Attempted = false;
		bool Open = false;
		ImTextureData* Texture = nullptr;
		std::vector<std::string> Names;
		float Color[3] = { 1.0f, 1.0f, 1.0f };
		int32_t LoadedCount = 0;
	};

	void DrawMenuBar();
	void DrawWorkspaceTabs(float MaxScreenX);
	void DrawIconWindow();
	void DrawUnrealIconWindow();
	void DrawSvgIconWindow(
		SvgIconAtlasState& Atlas,
		const char* WindowTitle,
		const char* ChildId,
		const char* Directory,
		const char* Label,
		int32_t Columns,
		int32_t CellSize);
	void EnsureSvgIconAtlas(
		SvgIconAtlasState& Atlas,
		const char* Directory,
		const char* Label,
		int32_t Columns,
		int32_t CellSize);
	void DrawDatIconWindow();
	void EnsureDatIconAtlas(
		SvgIconAtlasState& Atlas,
		const char* Directory,
		const char* Label,
		int32_t Columns,
		int32_t CellSize);
	void DrawIconAtlasGrid(
		SvgIconAtlasState& Atlas,
		const char* ChildId,
		const char* Directory,
		int32_t Columns,
		int32_t CellSize,
		const ImVec4& TintColor);
	bool GetSvgIconUv(
		const SvgIconAtlasState& Atlas,
		const char* Name,
		float SourceSize,
		float ArtworkInset,
		int32_t Columns,
		int32_t CellSize,
		ImVec2& UvMin,
		ImVec2& UvMax) const;
	void DrawCheckBox2TestPopup();
	void DrawFontTestWindow();

	std::shared_ptr<ImGuiConfiguration> Configs;
	std::vector<std::shared_ptr<class ImGuiPanel>> Panels;
	FAssetThumbnailProvider FontTestThumbnailProvider;
	std::vector<std::string> RecentScenes;
	ImThemeEditor ThemeEditor;
	bool ShowThemeEditor = false;
	bool ShowAboutWindow = false;
	bool ShowIconWindow = false;
	bool ShowUnrealIconWindow = false;
	bool ShowFontTestWindow = false;
	bool RequestTestPopup = false;
	bool TestCheckBox2Value = true;
	bool TestCheckBox2SvgValue = true;
	SvgIconAtlasState SvgIcons;
	SvgIconAtlasState SvgUnrealIcons;
	SvgIconAtlasState GeneratedSvgIcons;
	SvgIconAtlasState DatIcons;
	int32_t ActiveWorkspace = 0;
};

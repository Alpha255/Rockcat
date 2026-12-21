#pragma once

#include "Editor/ImGuiConfiguration.h"
#include "Editor/AssetThumbnailProvider.h"

#include <cstdint>
#include <memory>

class RHISceneViewport;

class ImGuiEditor
{
public:
	ImGuiEditor(
		uint32_t AppWindowWidth,
		uint32_t AppWindowHeight,
		std::shared_ptr<RHISceneViewport> ViewportRenderer = nullptr,
		uint64_t ViewportToolIconTexture = 0u,
		FAssetThumbnailProvider AssetThumbnailProvider = {});

	void Draw();

	/// Device pixels per logical pixel the UI should be laid out at, 1.0 at 96 DPI. Returns whether
	/// anything had to be rebuilt, which is the caller's cue to put the font atlas back on the GPU
	/// through VulkanImGuiRenderer::RebuildFontAtlas().
	bool SetDisplayScale(float DisplayScale);
protected:
private:
	struct ScopedDockSpace
	{
		ScopedDockSpace(const char* const DockSpaceName, const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImGuiEditorStyle& InEditorStyle);
		~ScopedDockSpace();

		void RebuildDefaultLayout(const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImVec2& DockSpaceSize, const ImGuiEditorStyle& InEditorStyle);

		bool Open;
		ImGuiDockNodeFlags DockNodeFlags;
		ImGuiWindowFlags WindowFlags;
		const char* const Name;
	};

	void DrawMenuBar();
	void DrawWorkspaceTabs(float MaxScreenX);
	const ImGuiEditorStyle& GetEditorStyle() const;

	std::shared_ptr<ImGuiConfiguration> Configs;
	std::vector<std::shared_ptr<class ImGuiPanel>> Panels;
	std::vector<std::string> RecentScenes;
	bool ShowThemeEditor = false;
	bool ShowAboutWindow = false;
	int32_t ActiveWorkspace = 0;
};

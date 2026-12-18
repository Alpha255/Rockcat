#pragma once

#include "Editor/ImGuiPanel.h"
#include "Editor/ImGuiGizmo.h"
#include "Rendering/RHI/RHISceneViewport.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class SceneViewPanel : public ImGuiPanel
{
public:
	explicit SceneViewPanel(std::shared_ptr<RHISceneViewport> ViewportRenderer = nullptr, uint64_t ViewportToolIconTexture = 0u);
protected:
	void OnDraw() override final;
private:
	void DrawViewHeader();
	void DrawViewportTools(const ImVec2& ViewportMin);
	void DrawModelSelector(float Width);
	void DrawViewport();
	void RefreshModelList();

	struct ModelEntry
	{
		std::string Name;
		std::filesystem::path Path;
	};

	ImGuiGizmo::EMode GizmoMode = ImGuiGizmo::EMode::Selection;
	uint64_t ViewportToolIconTexture = 0u;
	std::shared_ptr<RHISceneViewport> ViewportRenderer;
	std::vector<ModelEntry> Models;
	int32_t ModelIndex = -1;
};

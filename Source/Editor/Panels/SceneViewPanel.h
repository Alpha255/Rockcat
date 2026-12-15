#pragma once

#include "Editor/ImGuiPanel.h"
#include "Editor/ImGuiGizmo.h"
#include "Rendering/RHI/RHISceneViewport.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class SceneViewPanel : public ImGuiPanel
{
public:
	explicit SceneViewPanel(std::shared_ptr<RHISceneViewport> ViewportRenderer = nullptr);
protected:
	void OnDraw() override final;
private:
	void DrawToolBar();
	void DrawToolBarButton(const char* const Label, const char* const Tooltip, bool Highlight, bool DrawSeperator, std::function<void()>&& BtnClickCallback);
	void DrawModelSelector();
	void DrawViewport();
	void RefreshModelList();

	struct ModelEntry
	{
		std::string Name;
		std::filesystem::path Path;
	};

	ImGuiGizmo::EMode m_GizmoMode = ImGuiGizmo::EMode::None;
	std::shared_ptr<RHISceneViewport> m_ViewportRenderer;
	std::vector<ModelEntry> m_Models;
	int32_t m_ModelIndex = -1;
};

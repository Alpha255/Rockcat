#pragma once

#include "Editor/ImGuiPanel.h"

class SceneOutlinerPanel : public ImGuiPanel
{
public:
	SceneOutlinerPanel();

	void InspectAsset(const std::filesystem::path& Path);
protected:
	void OnDraw() override final;
private:
	void DrawProperty(const char* const Label, const std::string& Value);

	std::filesystem::path AssetPath;
};

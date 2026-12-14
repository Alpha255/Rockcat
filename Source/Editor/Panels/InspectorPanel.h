#pragma once

#include "Editor/ImGuiPanel.h"

class InspectorPanel : public ImGuiPanel
{
public:
	InspectorPanel();

	void InspectAsset(const std::filesystem::path& Path);
protected:
	void OnDraw() override final;
private:
	void DrawProperty(const char* const Label, const std::string& Value);

	std::filesystem::path m_AssetPath;
};

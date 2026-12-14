#include "Editor/Panels/SceneViewPanel.h"
#include "Editor/Icons/Icons.h"

#include <cmath>

namespace
{
	/// Palette taken from HEngine's asset preview floor grid so the viewport placeholder reads as
	/// part of the same editor family.
	const Math::Color ViewportBackgroundColor(0.12f, 0.12f, 0.14f, 1.0f);
	const Math::Color GridMinorColor(0.26f, 0.27f, 0.29f, 0.65f);
	const Math::Color GridMajorColor(0.38f, 0.40f, 0.43f, 0.85f);
	const Math::Color AxisXColor(0.85f, 0.24f, 0.24f, 0.95f);
	const Math::Color AxisZColor(0.24f, 0.52f, 0.92f, 0.95f);

	constexpr int32_t GridMajorInterval = 10;
}

SceneViewPanel::SceneViewPanel()
	: ImGuiPanel(
		"Scene", 
		ICON_SCENE_VIEW,
		nullptr,
		ImGuiWindowFlags_NoCollapse | 
		ImGuiWindowFlags_NoScrollbar | 
		ImGuiWindowFlags_NoScrollWithMouse)
{
}

void SceneViewPanel::OnDraw()
{
	DrawToolBar();
	ImGui::NewLine();
	DrawViewport();
}

void SceneViewPanel::DrawToolBar()
{
	ImGui::Indent();
	IMGUI_SCOPED_COLOR(ImGuiCol_Button, Math::Color::Black);

	DrawToolBarButton(ICON_OBJ_MODE_SELECT, "Select", m_GizmoMode == ImGuiGizmo::EMode::Selection, true, [this]()
		{
			m_GizmoMode = ImGuiGizmo::EMode::Selection;
		}
	);
	DrawToolBarButton(ICON_OBJ_MODE_TRANS, "Translate", m_GizmoMode == ImGuiGizmo::EMode::Translation, false, [this]()
		{
			m_GizmoMode = ImGuiGizmo::EMode::Translation;
		}
	);
	DrawToolBarButton(ICON_OBJ_MODE_ROTATE, "Rotate", m_GizmoMode == ImGuiGizmo::EMode::Rotatation, false, [this]()
		{
			m_GizmoMode = ImGuiGizmo::EMode::Rotatation;
		}
	);
	DrawToolBarButton(ICON_OBJ_MODE_SCALE, "Scale", m_GizmoMode == ImGuiGizmo::EMode::Scaling, true, [this]()
		{
			m_GizmoMode = ImGuiGizmo::EMode::Scaling;
		}
	);

	DrawToolBarButton(ICON_VIEW_MODE_3D " 3D", "3D", true, false, [this]()
		{
		}
	);
	DrawToolBarButton(ICON_VIEW_MODE_2D " 2D", "2D", false, false, [this]()
		{
		}
	);
	ImGui::Unindent();
}

void SceneViewPanel::DrawToolBarButton(const char* const Label, const char* const Tooltip, bool Highlight, bool DrawSeperator, std::function<void()>&& BtnClickCallback)
{
	static const Math::Color HightlightColor(0.28f, 0.56f, 0.9f, 1.0f);

	{
		IMGUI_SCOPED_COLOR_CONDITION(ImGuiCol_Text, HightlightColor, Highlight);

		ImGui::SameLine();
		if (ImGui::Button(Label))
		{
			BtnClickCallback();
		}
	}

	ImGui::DrawToolTip(Tooltip);

	if (DrawSeperator)
	{
		ImGui::SameLine();
		ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
	}

	ImGui::SameLine();
}

void SceneViewPanel::DrawViewport()
{
	const ImVec2 ViewportMin = ImGui::GetCursorScreenPos();
	const ImVec2 ViewportSize = ImGui::GetContentRegionAvail();
	if (ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f)
	{
		return;
	}

	const ImVec2 ViewportMax = ViewportMin + ViewportSize;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();

	DrawList->PushClipRect(ViewportMin, ViewportMax, true);
	DrawList->AddRectFilled(ViewportMin, ViewportMax, ViewportBackgroundColor.RGBA8());
	DrawGrid(DrawList, ViewportMin, ViewportMax);
	DrawList->PopClipRect();

	ImGui::InvisibleButton("##SceneViewport", ViewportSize);
}

void SceneViewPanel::DrawGrid(ImDrawList* DrawList, const ImVec2& ViewportMin, const ImVec2& ViewportMax)
{
	const float GridSpacing = ImGui::GetFontSize() * 2.0f;
	if (GridSpacing <= 0.0f)
	{
		return;
	}

	const ImVec2 Center((ViewportMin.x + ViewportMax.x) * 0.5f, (ViewportMin.y + ViewportMax.y) * 0.5f);
	const int32_t VerticalLineCount = static_cast<int32_t>(std::ceil((ViewportMax.x - ViewportMin.x) * 0.5f / GridSpacing));
	for (int32_t Index = -VerticalLineCount; Index <= VerticalLineCount; ++Index)
	{
		const float X = Center.x + static_cast<float>(Index) * GridSpacing;
		if (X < ViewportMin.x || X > ViewportMax.x)
		{
			continue;
		}

		ImU32 Color = GridMinorColor.RGBA8();
		if (Index == 0)
		{
			Color = AxisZColor.RGBA8();
		}
		else if (Index % GridMajorInterval == 0)
		{
			Color = GridMajorColor.RGBA8();
		}

		DrawList->AddLine(ImVec2(X, ViewportMin.y), ImVec2(X, ViewportMax.y), Color);
	}

	const int32_t HorizontalLineCount = static_cast<int32_t>(std::ceil((ViewportMax.y - ViewportMin.y) * 0.5f / GridSpacing));
	for (int32_t Index = -HorizontalLineCount; Index <= HorizontalLineCount; ++Index)
	{
		const float Y = Center.y + static_cast<float>(Index) * GridSpacing;
		if (Y < ViewportMin.y || Y > ViewportMax.y)
		{
			continue;
		}

		ImU32 Color = GridMinorColor.RGBA8();
		if (Index == 0)
		{
			Color = AxisXColor.RGBA8();
		}
		else if (Index % GridMajorInterval == 0)
		{
			Color = GridMajorColor.RGBA8();
		}

		DrawList->AddLine(ImVec2(ViewportMin.x, Y), ImVec2(ViewportMax.x, Y), Color);
	}
}

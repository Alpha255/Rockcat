#include "Editor/ImGuiDrawing.h"

IImGuiDrawList& ImGuiDrawList::Get()
{
	static ImGuiDrawList Instance;
	return Instance;
}

ImDrawList& ImGuiDrawList::GetDrawList() const
{
	return *ImGui::GetWindowDrawList();
}

void ImGuiDrawList::DrawLine(const ImVec2& Start, const ImVec2& End, ImU32 Color, float Thickness)
{
	GetDrawList().AddLine(Start, End, Color, Thickness);
}

void ImGuiDrawList::StrokeRect(
	const ImVec2& Min,
	const ImVec2& Max,
	ImU32 Color,
	float Rounding,
	float Thickness,
	ImDrawFlags Flags)
{
	GetDrawList().AddRect(Min, Max, Color, Rounding, Thickness, Flags);
}

void ImGuiDrawList::FillRect(const ImVec2& Min, const ImVec2& Max, ImU32 Color, float Rounding, ImDrawFlags Flags)
{
	GetDrawList().AddRectFilled(Min, Max, Color, Rounding, Flags);
}

void ImGuiDrawList::DrawImage(
	ImTextureRef Texture,
	const ImVec2& Min,
	const ImVec2& Max,
	const ImVec2& UvMin,
	const ImVec2& UvMax,
	ImU32 Tint)
{
	GetDrawList().AddImage(Texture, Min, Max, UvMin, UvMax, Tint);
}

void ImGuiDrawList::DrawText(const ImVec2& Position, ImU32 Color, const char* Text)
{
	GetDrawList().AddText(Position, Color, Text);
}

void ImGuiDrawList::DrawText(
	ImFont* Font,
	float FontSize,
	const ImVec2& Position,
	ImU32 Color,
	const char* Text,
	float WrapWidth,
	const ImVec4* ClipRect)
{
	GetDrawList().AddText(Font, FontSize, Position, Color, Text, nullptr, WrapWidth, ClipRect);
}

void ImGuiDrawList::FillTriangle(const ImVec2& Point0, const ImVec2& Point1, const ImVec2& Point2, ImU32 Color)
{
	GetDrawList().AddTriangleFilled(Point0, Point1, Point2, Color);
}

void ImGuiDrawList::FillConcavePolygon(const ImVec2* Points, int32_t PointCount, ImU32 Color)
{
	GetDrawList().AddConcavePolyFilled(Points, PointCount, Color);
}

void ImGuiDrawList::FillCircle(const ImVec2& Center, float Radius, ImU32 Color, int32_t Segments)
{
	GetDrawList().AddCircleFilled(Center, Radius, Color, Segments);
}

void ImGuiDrawList::StrokeCircle(
	const ImVec2& Center,
	float Radius,
	ImU32 Color,
	int32_t Segments,
	float Thickness)
{
	GetDrawList().AddCircle(Center, Radius, Color, Segments, Thickness);
}

void ImGuiDrawList::PushClipRect(const ImVec2& Min, const ImVec2& Max, bool IntersectWithCurrentClipRect)
{
	ImGui::PushClipRect(Min, Max, IntersectWithCurrentClipRect);
}

void ImGuiDrawList::PopClipRect()
{
	ImGui::PopClipRect();
}

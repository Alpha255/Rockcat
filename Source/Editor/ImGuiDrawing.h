#pragma once

#include <cstdint>
#include <imgui/imgui.h>

/// Drawing operations required by editor widgets that paint custom content. The interface keeps
/// panels independent of ImDrawList and makes the drawing backend replaceable.
class IImGuiDrawList
{
public:
	virtual ~IImGuiDrawList() = default;

	virtual void DrawLine(const ImVec2& Start, const ImVec2& End, ImU32 Color, float Thickness = 1.0f) = 0;
	virtual void StrokeRect(
		const ImVec2& Min,
		const ImVec2& Max,
		ImU32 Color,
		float Rounding = 0.0f,
		float Thickness = 1.0f,
		ImDrawFlags Flags = 0) = 0;
	virtual void FillRect(
		const ImVec2& Min,
		const ImVec2& Max,
		ImU32 Color,
		float Rounding = 0.0f,
		ImDrawFlags Flags = 0) = 0;
	virtual void DrawImage(
		ImTextureRef Texture,
		const ImVec2& Min,
		const ImVec2& Max,
		const ImVec2& UvMin = ImVec2(0.0f, 0.0f),
		const ImVec2& UvMax = ImVec2(1.0f, 1.0f),
		ImU32 Tint = IM_COL32_WHITE) = 0;
	virtual void DrawText(const ImVec2& Position, ImU32 Color, const char* Text) = 0;
	virtual void DrawText(
		ImFont* Font,
		float FontSize,
		const ImVec2& Position,
		ImU32 Color,
		const char* Text,
		float WrapWidth = 0.0f,
		const ImVec4* ClipRect = nullptr) = 0;
	virtual void FillTriangle(const ImVec2& Point0, const ImVec2& Point1, const ImVec2& Point2, ImU32 Color) = 0;
	virtual void FillConcavePolygon(const ImVec2* Points, int32_t PointCount, ImU32 Color) = 0;
	virtual void FillCircle(const ImVec2& Center, float Radius, ImU32 Color, int32_t Segments = 0) = 0;
	virtual void StrokeCircle(
		const ImVec2& Center,
		float Radius,
		ImU32 Color,
		int32_t Segments = 0,
		float Thickness = 1.0f) = 0;
	virtual void PushClipRect(const ImVec2& Min, const ImVec2& Max, bool IntersectWithCurrentClipRect) = 0;
	virtual void PopClipRect() = 0;
};

class ImGuiDrawList final : public IImGuiDrawList
{
public:
	/// Returns the adapter for the current ImGui window's draw list.
	static IImGuiDrawList& Get();

	void DrawLine(const ImVec2& Start, const ImVec2& End, ImU32 Color, float Thickness = 1.0f) override;
	void StrokeRect(
		const ImVec2& Min,
		const ImVec2& Max,
		ImU32 Color,
		float Rounding = 0.0f,
		float Thickness = 1.0f,
		ImDrawFlags Flags = 0) override;
	void FillRect(
		const ImVec2& Min,
		const ImVec2& Max,
		ImU32 Color,
		float Rounding = 0.0f,
		ImDrawFlags Flags = 0) override;
	void DrawImage(
		ImTextureRef Texture,
		const ImVec2& Min,
		const ImVec2& Max,
		const ImVec2& UvMin = ImVec2(0.0f, 0.0f),
		const ImVec2& UvMax = ImVec2(1.0f, 1.0f),
		ImU32 Tint = IM_COL32_WHITE) override;
	void DrawText(const ImVec2& Position, ImU32 Color, const char* Text) override;
	void DrawText(
		ImFont* Font,
		float FontSize,
		const ImVec2& Position,
		ImU32 Color,
		const char* Text,
		float WrapWidth = 0.0f,
		const ImVec4* ClipRect = nullptr) override;
	void FillTriangle(const ImVec2& Point0, const ImVec2& Point1, const ImVec2& Point2, ImU32 Color) override;
	void FillConcavePolygon(const ImVec2* Points, int32_t PointCount, ImU32 Color) override;
	void FillCircle(const ImVec2& Center, float Radius, ImU32 Color, int32_t Segments = 0) override;
	void StrokeCircle(
		const ImVec2& Center,
		float Radius,
		ImU32 Color,
		int32_t Segments = 0,
		float Thickness = 1.0f) override;
	void PushClipRect(const ImVec2& Min, const ImVec2& Max, bool IntersectWithCurrentClipRect) override;
	void PopClipRect() override;

private:
	ImGuiDrawList() = default;
	ImDrawList& GetDrawList() const;
};

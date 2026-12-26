#include "Editor/Panels/SceneViewPanel.h"
#include "Editor/Icons/Icons.h"
#include "Editor/Icons/ViewportToolAtlas.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/ImGuiUIStyle.h"
#include "Paths.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <fstream>
#include <iterator>
#include <system_error>

namespace
{
	constexpr int32_t ViewportToolCount = 4;

	const ImGuiUIStyle& UIStyle()
	{
		return ImGuiUIStyle::Get();
	}

	Math::Color ToColor(const ImVec4& Color)
	{
		return Math::Color(Color.x, Color.y, Color.z, Color.w);
	}

	struct BlenderToolIconTriangle
	{
		ImVec2 Points[3];
		ImU32 Color;
	};

	/// Blender stores its vector toolbar icons as triangle strips in a small ".dat" file. The
	/// format is: 8-byte "VCO" header, then per triangle 6 bytes of XY coordinates followed by
	/// 12 bytes of RGBA colors. The files are copied from Blender's datafiles/icons directory.
	std::vector<BlenderToolIconTriangle> LoadBlenderToolIcon(const std::filesystem::path& Path)
	{
		std::ifstream Stream(Path, std::ios::binary);
		if (!Stream)
		{
			return {};
		}

		std::vector<uint8_t> Bytes((std::istreambuf_iterator<char>(Stream)), std::istreambuf_iterator<char>());
		if (Bytes.size() < 8u || std::memcmp(Bytes.data(), "VCO\0", 4u) != 0)
		{
			return {};
		}

		const size_t TriangleCount = (Bytes.size() - 8u) / 18u;
		const size_t ColorOffset = 8u + TriangleCount * 6u;
		std::vector<BlenderToolIconTriangle> Triangles;
		Triangles.reserve(TriangleCount);
		for (size_t Index = 0u; Index < TriangleCount; ++Index)
		{
			const uint8_t* Coordinates = Bytes.data() + 8u + Index * 6u;
			const uint8_t* Color = Bytes.data() + ColorOffset + Index * 12u;
			BlenderToolIconTriangle Triangle;
			for (int32_t Vertex = 0; Vertex < 3; ++Vertex)
			{
				Triangle.Points[Vertex] = ImVec2(
					static_cast<float>(Coordinates[Vertex * 2]),
					255.0f - static_cast<float>(Coordinates[Vertex * 2 + 1]));
			}
			/// The tool icons use one flat color per triangle.
			Triangle.Color = IM_COL32(Color[0], Color[1], Color[2], Color[3]);
			Triangles.push_back(Triangle);
		}
		return Triangles;
	}

	struct ViewportToolLayout
	{
		float UiScale;
		float ButtonWidth;
		float ButtonHeight;
		float IconSize;
		float Spacing;
		float HorizontalPadding;
		float VerticalPadding;
		ImVec2 StripMin;
		ImVec2 StripMax;
	};

	/// Follow Blender's toolbar metrics: ICON_DEFAULT_HEIGHT_TOOLBAR is 32, the tool column is
	/// 1.25x the icon size, a tool button is UI_UNIT_Y * 1.75 high, and the region is 56 units wide.
	ViewportToolLayout GetViewportToolLayout(const ImVec2& ViewportMin)
	{
		const ImGuiSceneViewStyle& ToolStyle = UIStyle().SceneView;
		ViewportToolLayout Layout;
		Layout.UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
		Layout.IconSize = ToolStyle.ToolIconSizeScale * Layout.UiScale;
		Layout.ButtonWidth = ToolStyle.ToolButtonWidthScale * Layout.UiScale;
		Layout.ButtonHeight = ToolStyle.ToolButtonHeightScale * Layout.UiScale;
		Layout.Spacing = ToolStyle.ToolButtonSpacingScale * Layout.UiScale;
		Layout.HorizontalPadding = ToolStyle.ToolStripPaddingXScale * Layout.UiScale;
		Layout.VerticalPadding = ToolStyle.ToolStripPaddingYScale * Layout.UiScale;
		Layout.StripMin = ImVec2(
			ViewportMin.x + ToolStyle.ToolStripOffsetXScale * Layout.UiScale,
			ViewportMin.y + ToolStyle.ToolStripOffsetYScale * Layout.UiScale);
		Layout.StripMax = ImVec2(
			Layout.StripMin.x + Layout.ButtonWidth + 2.0f * Layout.HorizontalPadding,
			Layout.StripMin.y + ViewportToolCount * Layout.ButtonHeight + (ViewportToolCount - 1) * Layout.Spacing + 2.0f * Layout.VerticalPadding);
		return Layout;
	}

	std::string ToLower(std::string Value)
	{
		std::transform(Value.begin(), Value.end(), Value.begin(), [](unsigned char Character)
		{
			return static_cast<char>(std::tolower(Character));
		});
		return Value;
	}

	std::string PathToUtf8(const std::filesystem::path& Path)
	{
#if defined(__cpp_char8_t)
		const std::u8string Utf8 = Path.u8string();
		return std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
#else
		return Path.u8string();
#endif
	}

	/// Finds the first model file with the requested extension directly inside a directory. The
	/// sample assets keep the real glTF files under glTF/, glTF-Binary/ or glTF-Embedded/.
	std::filesystem::path FindModelFile(const std::filesystem::path& Directory, const std::string& Extension)
	{
		std::error_code Error;
		if (!std::filesystem::is_directory(Directory, Error))
		{
			return {};
		}

		std::vector<std::filesystem::path> Candidates;
		for (const auto& Entry : std::filesystem::directory_iterator(Directory, Error))
		{
			if (Error || !Entry.is_regular_file(Error))
			{
				continue;
			}

			if (ToLower(PathToUtf8(Entry.path().extension())) == Extension)
			{
				Candidates.push_back(Entry.path());
			}
		}

		if (Candidates.empty())
		{
			return {};
		}

		std::sort(Candidates.begin(), Candidates.end());
		return Candidates.front();
	}

	std::filesystem::path FindModelFileForModel(const std::filesystem::path& ModelDirectory)
	{
		std::vector<std::filesystem::path> SubDirectories;
		std::error_code Error;
		for (const auto& Entry : std::filesystem::directory_iterator(ModelDirectory, Error))
		{
			if (!Error && Entry.is_directory(Error))
			{
				SubDirectories.push_back(Entry.path());
			}
		}
		std::sort(SubDirectories.begin(), SubDirectories.end());

		for (const std::filesystem::path& Directory : SubDirectories)
		{
			const std::string Name = ToLower(PathToUtf8(Directory.filename()));
			if (Name == "gltf")
			{
				if (auto File = FindModelFile(Directory, ".gltf"); !File.empty())
				{
					return File;
				}
			}
			else if (Name == "gltf-binary")
			{
				if (auto File = FindModelFile(Directory, ".glb"); !File.empty())
				{
					return File;
				}
			}
			else if (Name == "gltf-embedded")
			{
				if (auto File = FindModelFile(Directory, ".gltf"); !File.empty())
				{
					return File;
				}
			}
		}

		if (auto File = FindModelFile(ModelDirectory, ".gltf"); !File.empty())
		{
			return File;
		}
		return FindModelFile(ModelDirectory, ".glb");
	}
}

SceneViewPanel::SceneViewPanel(std::shared_ptr<RHISceneViewport> ViewportRenderer, uint64_t InViewportToolIconTexture)
	: ImGuiPanel(
		"Scene", 
		ICON_SCENE_VIEW,
		nullptr,
		ImGuiWindowFlags_NoCollapse | 
		ImGuiWindowFlags_NoScrollbar | 
		ImGuiWindowFlags_NoScrollWithMouse)
	, ViewportToolIconTexture(InViewportToolIconTexture)
	, ViewportRenderer(std::move(ViewportRenderer))
{
	RefreshModelList();
	if (this->ViewportRenderer && ModelIndex >= 0 && static_cast<size_t>(ModelIndex) < Models.size())
	{
		this->ViewportRenderer->RequestModel(Models[ModelIndex].Path);
	}
}

void SceneViewPanel::OnDraw()
{
	const ImVec2 ContentMin = ImGui::GetCursorScreenPos();
	const ImVec2 ContentSize = ImGui::GetContentRegionAvail();
	DrawViewport();
	ImGui::SetCursorScreenPos(ContentMin);
	DrawViewHeader();
	ImGui::SetCursorScreenPos(ImVec2(ContentMin.x, ContentMin.y + ContentSize.y));
}

void SceneViewPanel::DrawViewHeader()
{
	const float UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
	const float FrameHeight = ImGui::GetFrameHeight();
	const float HeaderHeight = FrameHeight + UIStyle().SceneView.HeaderExtraHeightScale * UiScale;
	const ImVec2 HeaderMin = ImGui::GetCursorScreenPos();
	const float HeaderWidth = ImGui::GetContentRegionAvail().x;
	const ImVec2 HeaderMax(HeaderMin.x + HeaderWidth, HeaderMin.y + HeaderHeight);

	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	DrawList.FillRect(HeaderMin, HeaderMax, ImGui::GetColorU32(UIStyle().Palette.SceneHeaderBackground));
	DrawList.DrawLine(
		ImVec2(HeaderMin.x, HeaderMax.y - UIStyle().SceneView.HeaderBorderThickness * 0.5f),
		ImVec2(HeaderMax.x, HeaderMax.y - UIStyle().SceneView.HeaderBorderThickness * 0.5f),
		ImGui::GetColorU32(UIStyle().Palette.SceneHeaderBorder),
		UIStyle().SceneView.HeaderBorderThickness);

	IMGUI_SCOPED_COLOR(ImGuiCol_Text, ToColor(UIStyle().Palette.Text));
	IMGUI_SCOPED_COLOR(ImGuiCol_TextDisabled, ToColor(UIStyle().Palette.TextDisabled));
	IMGUI_SCOPED_COLOR(ImGuiCol_Button, ToColor(UIStyle().Palette.SceneButton));
	IMGUI_SCOPED_COLOR(ImGuiCol_ButtonHovered, ToColor(UIStyle().Palette.SceneButtonHovered));
	IMGUI_SCOPED_COLOR(ImGuiCol_ButtonActive, ToColor(UIStyle().Palette.SceneButtonActive));
	IMGUI_SCOPED_COLOR(ImGuiCol_Header, ToColor(UIStyle().Palette.SceneHeader));
	IMGUI_SCOPED_COLOR(ImGuiCol_HeaderHovered, ToColor(UIStyle().Palette.ToolHover));
	IMGUI_SCOPED_COLOR(ImGuiCol_HeaderActive, ToColor(UIStyle().Palette.ToolActive));
	IMGUI_SCOPED_COLOR(ImGuiCol_PopupBg, ToColor(UIStyle().Palette.ScenePopup));
	IMGUI_SCOPED_COLOR(ImGuiCol_FrameBg, ToColor(UIStyle().Palette.SceneFrame));
	IMGUI_SCOPED_COLOR(ImGuiCol_FrameBgHovered, ToColor(UIStyle().Palette.SceneFrameHovered));
	IMGUI_SCOPED_COLOR(ImGuiCol_FrameBgActive, ToColor(UIStyle().Palette.SceneFrameActive));
	IMGUI_SCOPED_COLOR(ImGuiCol_Border, ToColor(UIStyle().Palette.SceneBorder));
	IMGUI_SCOPED_COLOR(ImGuiCol_Separator, ToColor(UIStyle().Palette.SceneSeparator));
	IMGUI_SCOPED_STYLE(ImGuiStyleVar_FrameRounding, UIStyle().SceneView.FrameRoundingScale * UiScale);

	const float ItemY = HeaderMin.y + (HeaderHeight - FrameHeight) * 0.5f;

	ImGui::SetCursorScreenPos(ImVec2(HeaderMin.x + UIStyle().SceneView.HeaderPaddingXScale * UiScale, ItemY));

	if (ImGui::BeginCombo("##ViewportMode", ICON_SCENE_OBJECT_MODE " Object Mode", ImGuiComboFlags_WidthFitPreview))
	{
		if (ImGui::Selectable(ICON_SCENE_OBJECT_MODE " Object Mode", true))
		{
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine(0.0f, UIStyle().SceneView.HeaderModeGapScale * UiScale);

	const float ModelWidth = ImGui::GetFontSize() * UIStyle().SceneView.ModelWidthScale;
	const float ModelStartX = HeaderMax.x - UIStyle().SceneView.HeaderPaddingXScale * UiScale - ModelWidth;
	if (ModelStartX > ImGui::GetCursorScreenPos().x + UIStyle().SceneView.ModelMinGapScale * UiScale)
	{
		ImGui::SetCursorScreenPos(ImVec2(ModelStartX, ItemY));
		DrawModelSelector(ModelWidth);
	}

	ImGui::SetCursorScreenPos(ImVec2(HeaderMin.x, HeaderMax.y));
}

void SceneViewPanel::DrawModelSelector(float Width)
{
	if (Models.empty())
	{
		return;
	}

	if (ModelIndex < 0 || static_cast<size_t>(ModelIndex) >= Models.size())
	{
		ModelIndex = 0;
	}

	ImGui::SetNextItemWidth(Width);
	if (ImGui::BeginCombo("##SceneModel", Models[static_cast<size_t>(ModelIndex)].Name.c_str()))
	{
		for (int32_t Index = 0; Index < static_cast<int32_t>(Models.size()); ++Index)
		{
			const bool IsSelected = Index == ModelIndex;
			if (ImGui::Selectable(Models[static_cast<size_t>(Index)].Name.c_str(), IsSelected))
			{
				ModelIndex = Index;
				if (ViewportRenderer)
				{
					ViewportRenderer->RequestModel(Models[static_cast<size_t>(Index)].Path);
				}
			}

			if (IsSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}
	ImGui::DrawToolTip("Model");
}

void SceneViewPanel::DrawViewportTools(const ImVec2& ViewportMin)
{
	const ViewportToolLayout Layout = GetViewportToolLayout(ViewportMin);

	struct ToolEntry
	{
		const char* File;
		const char* Tooltip;
		ImGuiGizmo::EMode Mode;
	};

	static const ToolEntry Tools[] =
	{
		{ "ops.generic.select_box.dat", "Select Box", ImGuiGizmo::EMode::Selection },
		{ "ops.transform.translate.dat", "Move", ImGuiGizmo::EMode::Translation },
		{ "ops.transform.rotate.dat", "Rotate", ImGuiGizmo::EMode::Rotatation },
		{ "ops.transform.resize.dat", "Scale", ImGuiGizmo::EMode::Scaling },
	};
	static_assert(sizeof(Tools) / sizeof(Tools[0]) == ViewportToolCount);

	/// These are Blender's own geometry icons, copied from release/datafiles/icons.
	static const std::array<std::vector<BlenderToolIconTriangle>, ViewportToolCount> ToolIcons =
	{
		LoadBlenderToolIcon(Paths::AssetPath() / "Icons" / "ViewportTools" / Tools[0].File),
		LoadBlenderToolIcon(Paths::AssetPath() / "Icons" / "ViewportTools" / Tools[1].File),
		LoadBlenderToolIcon(Paths::AssetPath() / "Icons" / "ViewportTools" / Tools[2].File),
		LoadBlenderToolIcon(Paths::AssetPath() / "Icons" / "ViewportTools" / Tools[3].File),
	};

	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	DrawList.FillRect(Layout.StripMin, Layout.StripMax, ImGui::GetColorU32(UIStyle().Palette.ToolStripBackground), UIStyle().SceneView.ToolStripRoundingScale * Layout.UiScale);

	const ImU32 ButtonHoverColor = ImGui::GetColorU32(UIStyle().Palette.ToolHover);
	const ImU32 ButtonActiveColor = ImGui::GetColorU32(UIStyle().Palette.ToolActive);
	for (int32_t Index = 0; Index < ViewportToolCount; ++Index)
	{
		const bool Active = GizmoMode == Tools[Index].Mode;
		const ImVec2 ButtonMin(
			Layout.StripMin.x + Layout.HorizontalPadding,
			Layout.StripMin.y + Layout.VerticalPadding + Index * (Layout.ButtonHeight + Layout.Spacing));
		const ImVec2 ButtonMax(ButtonMin.x + Layout.ButtonWidth, ButtonMin.y + Layout.ButtonHeight);

		ImGui::SetCursorScreenPos(ButtonMin);
		ImGui::PushID(Index);
		const bool Pressed = ImGui::InvisibleButton("##Tool", ImVec2(Layout.ButtonWidth, Layout.ButtonHeight));
		ImGui::PopID();
		const bool Hovered = ImGui::IsItemHovered();
		const bool Held = ImGui::IsItemActive();
		ImGui::DrawToolTip(Tools[Index].Tooltip);

		if (Active || Held)
		{
			DrawList.FillRect(ButtonMin, ButtonMax, ButtonActiveColor, UIStyle().SceneView.ToolButtonRoundingScale * Layout.UiScale);
		}
		else if (Hovered)
		{
			DrawList.FillRect(ButtonMin, ButtonMax, ButtonHoverColor, UIStyle().SceneView.ToolButtonRoundingScale * Layout.UiScale);
		}

		if (Pressed)
		{
			GizmoMode = Tools[Index].Mode;
		}

		const float IconScale = Layout.IconSize / 255.0f;
		const ImVec2 IconMin(
			ButtonMin.x + (Layout.ButtonWidth - Layout.IconSize) * 0.5f,
			ButtonMin.y + (Layout.ButtonHeight - Layout.IconSize) * 0.5f);
		if (ViewportToolIconTexture != 0u)
		{
			const ImTextureRef TextureRef(static_cast<ImTextureID>(ViewportToolIconTexture));
			DrawList.DrawImage(
				TextureRef,
				IconMin,
				ImVec2(IconMin.x + Layout.IconSize, IconMin.y + Layout.IconSize),
				ImVec2(ViewportToolIcons::GetU0(Index), 0.0f),
				ImVec2(ViewportToolIcons::GetU1(Index), 1.0f));
		}
		else
		{
			for (const BlenderToolIconTriangle& Triangle : ToolIcons[Index])
			{
				const ImVec2 Points[3] =
				{
					ImVec2(IconMin.x + Triangle.Points[0].x * IconScale, IconMin.y + Triangle.Points[0].y * IconScale),
					ImVec2(IconMin.x + Triangle.Points[1].x * IconScale, IconMin.y + Triangle.Points[1].y * IconScale),
					ImVec2(IconMin.x + Triangle.Points[2].x * IconScale, IconMin.y + Triangle.Points[2].y * IconScale),
				};
				DrawList.FillTriangle(Points[0], Points[1], Points[2], Triangle.Color);
			}
		}
	}
}

void SceneViewPanel::DrawViewport()
{
	const ImVec2 ViewportMin = ImGui::GetCursorScreenPos();
	const ImVec2 ViewportSize = ImGui::GetContentRegionAvail();
	if (ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f)
	{
		return;
	}

	IImGuiDrawList& DrawList = ImGuiDrawList::Get();
	if (ViewportRenderer)
	{
		ViewportRenderer->SetViewportSize(
			static_cast<uint32_t>(std::max(1.0f, std::ceil(ViewportSize.x))),
			static_cast<uint32_t>(std::max(1.0f, std::ceil(ViewportSize.y))));

		if (ViewportRenderer->HasRenderTarget())
		{
			const ImTextureRef TextureRef(static_cast<ImTextureID>(ViewportRenderer->GetImGuiTextureId()));
			ImGui::Image(TextureRef, ViewportSize, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f));
		}
		else
		{
			const ImVec2 ViewportMax = ViewportMin + ViewportSize;
			DrawList.FillRect(ViewportMin, ViewportMax, ImGui::GetColorU32(UIStyle().Palette.ViewportBackground));
		}
	}
	else
	{
		const ImVec2 ViewportMax = ViewportMin + ViewportSize;
		DrawList.FillRect(ViewportMin, ViewportMax, ImGui::GetColorU32(UIStyle().Palette.ViewportBackground));
	}

	const float UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
	const float HeaderHeight = ImGui::GetFrameHeight() + UIStyle().SceneView.HeaderExtraHeightScale * UiScale;
	const ImVec2 ContentMin(ViewportMin.x, ViewportMin.y + HeaderHeight);
	const ImVec2 ViewContentSize(ViewportSize.x, std::max(1.0f, ViewportSize.y - HeaderHeight));
	const ViewportToolLayout ToolLayout = GetViewportToolLayout(ContentMin);
	const ImVec2 ToolStripMax = ToolLayout.StripMax;
	const bool MouseOverTools = ImGui::IsMouseHoveringRect(ToolLayout.StripMin, ToolLayout.StripMax);

	/// The image is display-only; this invisible button gives the viewport a stable hover/active
	/// item for orbit and zoom input. It starts below the translucent header so header controls keep
	/// their own hit area. The tools are submitted afterwards and are allowed to overlap the button
	/// so they can take the mouse first.
	ImGui::SetCursorScreenPos(ContentMin);
	ImGui::SetNextItemAllowOverlap();
	ImGui::InvisibleButton("##SceneViewport", ViewContentSize, ImGuiButtonFlags_MouseButtonLeft);

	if (ViewportRenderer)
	{
		if (ImGui::IsItemHovered() && !MouseOverTools)
		{
			const float Wheel = ImGui::GetIO().MouseWheel;
			if (Wheel != 0.0f)
			{
				ViewportRenderer->Zoom(Wheel);
			}
		}

		if (ImGui::IsItemActive() && !MouseOverTools)
		{
			const ImVec2 Delta = ImGui::GetIO().MouseDelta;
			if (Delta.x != 0.0f || Delta.y != 0.0f)
			{
				ViewportRenderer->Orbit(Delta.x, Delta.y);
			}
		}
	}

	DrawViewportTools(ContentMin);

	if (ModelIndex >= 0 && static_cast<size_t>(ModelIndex) < Models.size())
	{
		const std::string SceneLabel = string::format("(1) Scene Collection | {}", Models[static_cast<size_t>(ModelIndex)].Name);
		const ImVec2 ViewLabelPos(
			ToolStripMax.x + UIStyle().SceneView.ViewLabelOffsetXScale * UiScale,
			ContentMin.y + UIStyle().SceneView.ViewLabelOffsetYScale * UiScale);
		DrawList.DrawText(ImVec2(ViewLabelPos.x + UIStyle().SceneView.ViewLabelShadowOffset, ViewLabelPos.y + UIStyle().SceneView.ViewLabelShadowOffset), ImGui::GetColorU32(UIStyle().Palette.ViewLabelShadow), "User Perspective");
		DrawList.DrawText(ViewLabelPos, ImGui::GetColorU32(UIStyle().Palette.Text), "User Perspective");
		DrawList.DrawText(ImVec2(ViewLabelPos.x + UIStyle().SceneView.ViewLabelShadowOffset, ViewLabelPos.y + ImGui::GetFontSize() + UIStyle().SceneView.ViewLabelLineGapScale * UiScale + UIStyle().SceneView.ViewLabelShadowOffset), ImGui::GetColorU32(UIStyle().Palette.ViewLabelShadow), SceneLabel.c_str());
		DrawList.DrawText(ImVec2(ViewLabelPos.x, ViewLabelPos.y + ImGui::GetFontSize() + UIStyle().SceneView.ViewLabelLineGapScale * UiScale), ImGui::GetColorU32(UIStyle().Palette.SceneSecondaryText), SceneLabel.c_str());
	}

	if (ViewportRenderer)
	{
		float ViewYaw = 45.0f;
		float ViewPitch = 25.0f;
		ViewportRenderer->GetViewOrientation(ViewYaw, ViewPitch);

		const float YawRadians = ViewYaw * 0.017453292f;
		const float PitchRadians = ViewPitch * 0.017453292f;
		const float CosYaw = std::cos(YawRadians);
		const float SinYaw = std::sin(YawRadians);
		const float CosPitch = std::cos(PitchRadians);
		const float SinPitch = std::sin(PitchRadians);
		const float Right[3] = { CosYaw, 0.0f, -SinYaw };
		const float Up[3] = { -SinYaw * SinPitch, CosPitch, -CosYaw * SinPitch };
		const float Forward[3] = { -CosPitch * SinYaw, -SinPitch, -CosPitch * CosYaw };

		/// Blender's navigation gizmo: WIDGET_RADIUS is half of gizmo_size_navigate_v3d (80
		/// logical pixels), balls use 20% of that radius, and the widget sits 50 logical pixels
		/// from the visible top-right corner.
		const float WidgetRadius = UIStyle().SceneView.GizmoWidgetRadiusScale * UiScale;
		const float AxisHandleSize = UIStyle().SceneView.GizmoAxisHandleSize;
		const float AxisHandleOffset = (1.0f - AxisHandleSize) * WidgetRadius;
		const ImVec2 GizmoCenter(
			ViewportMin.x + ViewportSize.x - UIStyle().SceneView.GizmoCornerInsetScale * UiScale,
			ContentMin.y + UIStyle().SceneView.GizmoCornerInsetScale * UiScale);

		const ImVec2 MousePosition = ImGui::GetIO().MousePos;
		const float MouseDeltaX = MousePosition.x - GizmoCenter.x;
		const float MouseDeltaY = MousePosition.y - GizmoCenter.y;
		if (MouseDeltaX * MouseDeltaX + MouseDeltaY * MouseDeltaY <= WidgetRadius * WidgetRadius)
		{
			DrawList.FillCircle(GizmoCenter, WidgetRadius, ImGui::GetColorU32(UIStyle().Palette.NavigatorHoverFill), 48);
		}

		const float AxisVectors[3][3] =
		{
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f },
		};
		const char* const AxisLabels[3] = { "X", "Y", "Z" };
		const ImGuiUIPalette& Palette = UIStyle().Palette;
		const ImU32 AxisColors[3] =
		{
			ImGui::GetColorU32(Palette.GizmoAxisX),
			ImGui::GetColorU32(Palette.GizmoAxisY),
			ImGui::GetColorU32(Palette.GizmoAxisZ),
		};
		const auto WithAlpha = [](const ImVec4& Color, float Alpha)
		{
			return ImVec4(Color.x, Color.y, Color.z, Alpha);
		};
		const float RingAlpha = UIStyle().SceneView.GizmoAxisRingAlpha;
		const float FillAlpha = UIStyle().SceneView.GizmoAxisFillAlpha;
		const ImU32 AxisRingColors[3] =
		{
			ImGui::GetColorU32(WithAlpha(Palette.GizmoAxisX, RingAlpha)),
			ImGui::GetColorU32(WithAlpha(Palette.GizmoAxisY, RingAlpha)),
			ImGui::GetColorU32(WithAlpha(Palette.GizmoAxisZ, RingAlpha)),
		};
		const ImU32 AxisFillColors[3] =
		{
			ImGui::GetColorU32(WithAlpha(Palette.GizmoAxisX, FillAlpha)),
			ImGui::GetColorU32(WithAlpha(Palette.GizmoAxisY, FillAlpha)),
			ImGui::GetColorU32(WithAlpha(Palette.GizmoAxisZ, FillAlpha)),
		};

		struct AxisHandle
		{
			float Depth;
			ImVec2 Position;
			int32_t Axis;
			bool Positive;
		};
		AxisHandle Handles[6];
		for (int32_t Axis = 0; Axis < 3; ++Axis)
		{
			for (int32_t Side = 0; Side < 2; ++Side)
			{
				AxisHandle& Handle = Handles[Axis * 2 + Side];
				const bool IsPositive = Side == 0;
				const float Sign = IsPositive ? 1.0f : -1.0f;
				const float Vector[3] =
				{
					AxisVectors[Axis][0] * Sign,
					AxisVectors[Axis][1] * Sign,
					AxisVectors[Axis][2] * Sign,
				};
				const float ScreenX = Vector[0] * Right[0] + Vector[1] * Right[1] + Vector[2] * Right[2];
				const float ScreenY = -(Vector[0] * Up[0] + Vector[1] * Up[1] + Vector[2] * Up[2]);
				Handle.Depth = Vector[0] * Forward[0] + Vector[1] * Forward[1] + Vector[2] * Forward[2];
				Handle.Position = ImVec2(
					GizmoCenter.x + ScreenX * AxisHandleOffset,
					GizmoCenter.y + ScreenY * AxisHandleOffset);
				Handle.Axis = Axis;
				Handle.Positive = IsPositive;
			}
		}
		std::sort(Handles, Handles + 6, [](const AxisHandle& Left, const AxisHandle& Right)
		{
			return Left.Depth < Right.Depth;
		});

		for (const AxisHandle& Handle : Handles)
		{
			const float DepthScale = UIStyle().SceneView.GizmoDepthScaleMin + (Handle.Depth + 1.0f) * UIStyle().SceneView.GizmoDepthScaleRange;
			const float BallRadius = WidgetRadius * AxisHandleSize * DepthScale;
			if (Handle.Positive)
			{
				DrawList.DrawLine(GizmoCenter, Handle.Position, AxisColors[Handle.Axis], UIStyle().SceneView.GizmoLineThicknessScale * UiScale);
				DrawList.FillCircle(Handle.Position, BallRadius, AxisColors[Handle.Axis], 32);

				const char Label[2] = { AxisLabels[Handle.Axis][0], '\0' };
				const ImVec2 LabelSize = ImGui::CalcTextSize(Label);
				DrawList.DrawText(
					ImVec2(Handle.Position.x - LabelSize.x * 0.5f, Handle.Position.y - LabelSize.y * 0.5f),
					ImGui::GetColorU32(UIStyle().Palette.GizmoLabelShadow),
					Label);
			}
			else
			{
				DrawList.FillCircle(Handle.Position, BallRadius, AxisFillColors[Handle.Axis], 32);
				DrawList.StrokeCircle(
					Handle.Position,
					BallRadius,
					AxisRingColors[Handle.Axis],
					32,
					UIStyle().SceneView.GizmoNegativeRingThicknessScale * UiScale);
			}
		}
	}
}

void SceneViewPanel::RefreshModelList()
{
	Models.clear();
	ModelIndex = -1;

	const std::filesystem::path& RootDirectory = Paths::GltfSampleModelPath();
	std::error_code Error;
	if (!std::filesystem::is_directory(RootDirectory, Error))
	{
		return;
	}

	for (const auto& Entry : std::filesystem::directory_iterator(RootDirectory, Error))
	{
		if (Error || !Entry.is_directory(Error))
		{
			continue;
		}

		const std::filesystem::path ModelFile = FindModelFileForModel(Entry.path());
		if (ModelFile.empty())
		{
			continue;
		}

		Models.push_back(ModelEntry{PathToUtf8(Entry.path().filename()), ModelFile});
	}

	std::sort(Models.begin(), Models.end(), [](const ModelEntry& Left, const ModelEntry& Right)
	{
		return Left.Name < Right.Name;
	});

	if (Models.empty())
	{
		return;
	}

	auto DefaultIt = std::find_if(Models.begin(), Models.end(), [](const ModelEntry& Entry)
	{
		return Entry.Name == "DamagedHelmet";
	});
	if (DefaultIt == Models.end())
	{
		DefaultIt = std::find_if(Models.begin(), Models.end(), [](const ModelEntry& Entry)
		{
			return Entry.Name == "BoxTextured";
		});
	}

	ModelIndex = static_cast<int32_t>(DefaultIt != Models.end() ? std::distance(Models.begin(), DefaultIt) : 0);
}

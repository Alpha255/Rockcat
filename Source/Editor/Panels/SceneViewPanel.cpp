#include "Editor/Panels/SceneViewPanel.h"
#include "Editor/Icons/Icons.h"
#include "Paths.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <system_error>

namespace
{
	const Math::Color ViewportBackgroundColor(0.12f, 0.12f, 0.14f, 1.0f);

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

SceneViewPanel::SceneViewPanel(std::shared_ptr<RHISceneViewport> ViewportRenderer)
	: ImGuiPanel(
		"Scene", 
		ICON_SCENE_VIEW,
		nullptr,
		ImGuiWindowFlags_NoCollapse | 
		ImGuiWindowFlags_NoScrollbar | 
		ImGuiWindowFlags_NoScrollWithMouse)
	, m_ViewportRenderer(std::move(ViewportRenderer))
{
	RefreshModelList();
	if (m_ViewportRenderer && m_ModelIndex >= 0 && static_cast<size_t>(m_ModelIndex) < m_Models.size())
	{
		m_ViewportRenderer->RequestModel(m_Models[m_ModelIndex].Path);
	}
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

	DrawModelSelector();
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

void SceneViewPanel::DrawModelSelector()
{
	if (m_Models.empty())
	{
		return;
	}

	if (m_ModelIndex < 0 || static_cast<size_t>(m_ModelIndex) >= m_Models.size())
	{
		m_ModelIndex = 0;
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
	if (ImGui::BeginCombo("##SceneModel", m_Models[static_cast<size_t>(m_ModelIndex)].Name.c_str()))
	{
		for (int32_t Index = 0; Index < static_cast<int32_t>(m_Models.size()); ++Index)
		{
			const bool IsSelected = Index == m_ModelIndex;
			if (ImGui::Selectable(m_Models[static_cast<size_t>(Index)].Name.c_str(), IsSelected))
			{
				m_ModelIndex = Index;
				if (m_ViewportRenderer)
				{
					m_ViewportRenderer->RequestModel(m_Models[static_cast<size_t>(Index)].Path);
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

void SceneViewPanel::DrawViewport()
{
	const ImVec2 ViewportMin = ImGui::GetCursorScreenPos();
	const ImVec2 ViewportSize = ImGui::GetContentRegionAvail();
	if (ViewportSize.x <= 0.0f || ViewportSize.y <= 0.0f)
	{
		return;
	}

	if (m_ViewportRenderer)
	{
		m_ViewportRenderer->SetViewportSize(
			static_cast<uint32_t>(std::max(1.0f, std::ceil(ViewportSize.x))),
			static_cast<uint32_t>(std::max(1.0f, std::ceil(ViewportSize.y))));

		if (m_ViewportRenderer->HasRenderTarget())
		{
			const ImTextureRef TextureRef(static_cast<ImTextureID>(m_ViewportRenderer->GetImGuiTextureId()));
			ImGui::Image(TextureRef, ViewportSize, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f));
		}
		else
		{
			const ImVec2 ViewportMax = ViewportMin + ViewportSize;
			ImGui::GetWindowDrawList()->AddRectFilled(ViewportMin, ViewportMax, ViewportBackgroundColor.RGBA8());
		}

		/// The image is display-only; this invisible button gives the viewport a stable hover/active
		/// item for orbit and zoom input.
		ImGui::SetCursorScreenPos(ViewportMin);
		ImGui::InvisibleButton("##SceneViewport", ViewportSize, ImGuiButtonFlags_MouseButtonLeft);

		if (ImGui::IsItemHovered())
		{
			const float Wheel = ImGui::GetIO().MouseWheel;
			if (Wheel != 0.0f)
			{
				m_ViewportRenderer->Zoom(Wheel);
			}
		}

		if (ImGui::IsItemActive())
		{
			const ImVec2 Delta = ImGui::GetIO().MouseDelta;
			if (Delta.x != 0.0f || Delta.y != 0.0f)
			{
				m_ViewportRenderer->Orbit(Delta.x, Delta.y);
			}
		}
	}
	else
	{
		const ImVec2 ViewportMax = ViewportMin + ViewportSize;
		ImGui::GetWindowDrawList()->AddRectFilled(ViewportMin, ViewportMax, ViewportBackgroundColor.RGBA8());
		ImGui::SetCursorScreenPos(ViewportMin);
		ImGui::InvisibleButton("##SceneViewport", ViewportSize);
	}
}

void SceneViewPanel::RefreshModelList()
{
	m_Models.clear();
	m_ModelIndex = -1;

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

		m_Models.push_back(ModelEntry{PathToUtf8(Entry.path().filename()), ModelFile});
	}

	std::sort(m_Models.begin(), m_Models.end(), [](const ModelEntry& Left, const ModelEntry& Right)
	{
		return Left.Name < Right.Name;
	});

	if (m_Models.empty())
	{
		return;
	}

	auto DefaultIt = std::find_if(m_Models.begin(), m_Models.end(), [](const ModelEntry& Entry)
	{
		return Entry.Name == "DamagedHelmet";
	});
	if (DefaultIt == m_Models.end())
	{
		DefaultIt = std::find_if(m_Models.begin(), m_Models.end(), [](const ModelEntry& Entry)
		{
			return Entry.Name == "BoxTextured";
		});
	}

	m_ModelIndex = static_cast<int32_t>(DefaultIt != m_Models.end() ? std::distance(m_Models.begin(), DefaultIt) : 0);
}

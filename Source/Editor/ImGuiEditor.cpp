#include "Editor/ImGuiEditor.h"
#include "Editor/Panels/LogConsolePanel.h"
#include "Editor/Panels/SceneViewPanel.h"
#include "Editor/Panels/AssetBrowserPanel.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Icons/Icons.h"
#include "Core/SpdLogging.h"
#include "Paths.h"

ImGuiEditor::ImGuiEditor(uint32_t AppWindowWidth, uint32_t AppWindowHeight, std::shared_ptr<RHISceneViewport> ViewportRenderer)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

    ImGuiIO& IO = ImGui::GetIO();
    IO.DisplaySize = ImVec2(static_cast<float>(AppWindowWidth), static_cast<float>(AppWindowHeight));
    //io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    //io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
    IO.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    //io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    IO.ConfigWindowsMoveFromTitleBarOnly = true;
    //io.ConfigDockingTransparentPayload = true;
	
	m_Configs = ImGuiConfiguration::Load(Paths::ConfigPath() / "EditorSettings.json");
    
    auto LogPanel = std::make_shared<LogConsolePanel>();
    SpdLogging::Get().RegisterRedirector(LogPanel);
    m_Panels.emplace_back(LogPanel);

    m_Panels.emplace_back(std::make_shared<SceneViewPanel>(std::move(ViewportRenderer)));

    auto AssetBrowser = std::make_shared<AssetBrowserPanel>();
    auto Inspector = std::make_shared<InspectorPanel>();
    AssetBrowser->SetOnSelectionChanged([Inspector](const std::filesystem::path& Path)
    {
        Inspector->InspectAsset(Path);
    });
    m_Panels.emplace_back(AssetBrowser);
    m_Panels.emplace_back(Inspector);
}

bool ImGuiEditor::SetDisplayScale(float DisplayScale)
{
	return m_Configs ? m_Configs->SetDisplayScale(DisplayScale) : false;
}

void ImGuiEditor::Draw()
{
    DrawMenuBar();
    
    {
        ScopedDockSpace DockPanels("ImGuiEditorPanels", m_Panels);
        IMGUI_SCOPED_STYLE(ImGuiStyleVar_WindowPadding, Math::Vector2(0.0f, 2.0f));
        for (auto& Panel : m_Panels)
        {
            Panel->Draw();
        }
    }

    if (m_ShowThemeEditor)
    {
        auto CurrentTheme = m_Configs->GetTheme();
        if (ImGui::Begin(CurrentTheme->Name.c_str()))
        {
            ImGui::ShowStyleEditor(CurrentTheme);
            ImGui::End();
        }
    }
}

void ImGuiEditor::DrawMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItemWithStress(ICON_FILE_OPEN " O^pen", "Ctrl+O"))
            {
            }

            if (ImGui::BeginMenuWithStress("Open R^ecent", !m_RecentScenes.empty()))
            {
            }

            ImGui::Separator();
            if (ImGui::MenuItemWithStress(ICON_FILE_NEW " N^ew", "Ctrl+N"))
            {
            }
            if (ImGui::MenuItemWithStress(ICON_FILE_SAVE " S^ave", "Ctrl+S"))
            {
            }
            if (ImGui::MenuItemWithStress(ICON_FILE_RELOAD " R^eload", "Ctrl+R"))
            {
            }

            ImGui::Separator();
            if (ImGui::MenuItemWithStress(ICON_EXIT " Q^uit", "Ctrl+Q"))
            {
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit"))
        {
            if (ImGui::BeginMenu("Theme"))
            {
                auto CurrentTheme = m_Configs->GetTheme();

                for (auto& [Name, Theme] : m_Configs->GetThemes())
                {
                    if (ImGui::MenuItem(Name.c_str(), nullptr, CurrentTheme && CurrentTheme->Name == Name))
                    {
                        m_Configs->SetTheme(Name);
                    }
                }

                if (ImGui::MenuItem("ThemeEditor") && CurrentTheme)
                {
                    m_ShowThemeEditor = true;
                }

                ImGui::EndMenu();
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("About"))
        {
            ImGui::ShowAboutWindow();
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}

ImGuiEditor::ScopedDockSpace::ScopedDockSpace(const char* const DockSpaceName, const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels)
    : Open(true)
    , DockNodeFlags(ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton)
    , WindowFlags(ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus)
    , Name(DockSpaceName)
{
    if (DockNodeFlags & ImGuiDockNodeFlags_DockSpace)
    {
        WindowFlags |= ImGuiWindowFlags_NoBackground;
    }

    auto Viewport = ImGui::GetMainViewport();
    auto Size = Viewport->Size;
    auto Pos = Viewport->Pos;

    const float FrameHeight = ImGui::GetFrameHeight();
    Pos.y += FrameHeight;
    Size.y -= FrameHeight;

    ImGui::SetNextWindowPos(Pos);
    ImGui::SetNextWindowSize(Size);
    ImGui::SetNextWindowViewport(Viewport->ID);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    ImGui::Begin(Name, &Open, WindowFlags);
    ImGuiIO& IO = ImGui::GetIO();
    if (IO.ConfigFlags & ImGuiConfigFlags_DockingEnable)
    {
        const ImGuiID DockSpaceId = ImGui::GetID(Name);
        ImGui::DockSpace(DockSpaceId, ImVec2(0.0f, 0.0f), DockNodeFlags);

        /// On the first run there is no saved layout to restore: a fresh dock space has a single
        /// node. Build the default arrangement once, after that the persisted imgui.ini layout
        /// (including whatever the user dragged around) is left alone.
        ImGuiDockNode* RootNode = ImGui::DockBuilderGetNode(DockSpaceId);
        if (RootNode && !RootNode->ChildNodes[0] && !RootNode->ChildNodes[1])
        {
            RebuildDefaultLayout(Panels, Size);
        }
    }
}

ImGuiEditor::ScopedDockSpace::~ScopedDockSpace()
{
    ImGui::PopStyleVar(3);
    ImGui::End();
}

void ImGuiEditor::ScopedDockSpace::RebuildDefaultLayout(const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImVec2& DockSpaceSize)
{
    const char* LogWindow = nullptr;
    const char* SceneWindow = nullptr;
    const char* AssetBrowserWindow = nullptr;
    const char* InspectorWindow = nullptr;

    for (const auto& Panel : Panels)
    {
        if (!Panel)
        {
            continue;
        }

        const std::string_view Title(Panel->GetTitle());
        if (Title == "Log")
        {
            LogWindow = Panel->GetWindowName();
        }
        else if (Title == "Scene")
        {
            SceneWindow = Panel->GetWindowName();
        }
        else if (Title == "Assets")
        {
            AssetBrowserWindow = Panel->GetWindowName();
        }
        else if (Title == "Inspector")
        {
            InspectorWindow = Panel->GetWindowName();
        }
    }

    const ImGuiID DockSpaceId = ImGui::GetID(Name);
    ImGui::DockBuilderRemoveNode(DockSpaceId);
    ImGui::DockBuilderAddNode(DockSpaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(DockSpaceId, DockSpaceSize);

    /// Scene stays as the central node. Inspector takes the right edge and the bottom is shared
    /// between the asset browser on the left and the log console on the right.
    ImGuiID CenterId = DockSpaceId;
    const ImGuiID InspectorId = ImGui::DockBuilderSplitNode(CenterId, ImGuiDir_Right, 0.24f, nullptr, &CenterId);
    ImGuiID BottomId = ImGui::DockBuilderSplitNode(CenterId, ImGuiDir_Down, 0.30f, nullptr, &CenterId);
    const ImGuiID AssetBrowserId = ImGui::DockBuilderSplitNode(BottomId, ImGuiDir_Left, 0.45f, nullptr, &BottomId);
    const ImGuiID LogId = BottomId;

    if (LogWindow)
    {
        ImGui::DockBuilderDockWindow(LogWindow, LogId);
    }
    if (SceneWindow)
    {
        ImGui::DockBuilderDockWindow(SceneWindow, CenterId);
    }
    if (AssetBrowserWindow)
    {
        ImGui::DockBuilderDockWindow(AssetBrowserWindow, AssetBrowserId);
    }
    if (InspectorWindow)
    {
        ImGui::DockBuilderDockWindow(InspectorWindow, InspectorId);
    }

    ImGui::DockBuilderFinish(DockSpaceId);
}

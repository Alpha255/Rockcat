#include "Editor/ImGuiEditor.h"
#include "Editor/Panels/LogConsolePanel.h"
#include "Editor/Panels/SceneViewPanel.h"
#include "Editor/Panels/AssetBrowserPanel.h"
#include "Editor/Panels/SceneOutlinerPanel.h"
#include "Editor/Icons/Icons.h"
#include "Editor/ImGuiDrawing.h"
#include "Core/SpdLogging.h"
#include "Paths.h"

#include <algorithm>

namespace
{
	Math::Color ToColor(const ImVec4& Value)
	{
		return Math::Color(Value.x, Value.y, Value.z, Value.w);
	}
}

ImGuiEditor::ImGuiEditor(
	uint32_t AppWindowWidth,
	uint32_t AppWindowHeight,
	std::shared_ptr<RHISceneViewport> ViewportRenderer,
	uint64_t ViewportToolIconTexture,
	FAssetThumbnailProvider AssetThumbnailProvider)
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
	
	Configs = ImGuiConfiguration::Load(Paths::ConfigPath() / "EditorSettings.json");
    
    auto LogPanel = std::make_shared<LogConsolePanel>();
    SpdLogging::Get().RegisterRedirector(LogPanel);
    Panels.emplace_back(LogPanel);

    Panels.emplace_back(std::make_shared<SceneViewPanel>(std::move(ViewportRenderer), ViewportToolIconTexture));

    auto AssetBrowser = std::make_shared<AssetBrowserPanel>(std::move(AssetThumbnailProvider));
    auto SceneOutliner = std::make_shared<SceneOutlinerPanel>();
    AssetBrowser->SetOnSelectionChanged([SceneOutliner](const std::filesystem::path& Path)
    {
        SceneOutliner->InspectAsset(Path);
    });
    Panels.emplace_back(AssetBrowser);
	Panels.emplace_back(SceneOutliner);
}

const ImGuiEditorStyle& ImGuiEditor::GetEditorStyle() const
{
	static const ImGuiEditorStyle DefaultStyle;
	const ImGuiTheme* Theme = Configs ? Configs->GetTheme() : nullptr;
	return Theme ? Theme->EditorStyle : DefaultStyle;
}

bool ImGuiEditor::SetDisplayScale(float DisplayScale)
{
	return Configs ? Configs->SetDisplayScale(DisplayScale) : false;
}

void ImGuiEditor::Draw()
{
    const ImGuiEditorStyle& EditorStyle = GetEditorStyle();
    DrawMenuBar();
    
    {
        ScopedDockSpace DockPanels("ImGuiEditorPanels", Panels, EditorStyle);
        IMGUI_SCOPED_STYLE(ImGuiStyleVar_WindowPadding, Math::Vector2(EditorStyle.PanelWindowPadding.x, EditorStyle.PanelWindowPadding.y));
        for (auto& Panel : Panels)
        {
            Panel->Draw();
        }

        /// Blender's 3D viewport has no tab strip above it. The Scene panel is the single window in
        /// its dock node, so keep that node's tab bar hidden and let the viewport header sit directly
        /// at the top of the central area.
        for (auto& Panel : Panels)
        {
            if (!Panel || std::string_view(Panel->GetTitle()) != "Scene")
            {
                continue;
            }

            ImGuiWindow* SceneWindow = ImGui::FindWindowByName(Panel->GetWindowName());
            if (SceneWindow && SceneWindow->DockNode && !(SceneWindow->DockNode->LocalFlags & ImGuiDockNodeFlags_NoTabBar))
            {
                SceneWindow->DockNode->SetLocalFlags(SceneWindow->DockNode->LocalFlags | ImGuiDockNodeFlags_NoTabBar);
            }
        }
    }

    if (ShowThemeEditor)
    {
        auto CurrentTheme = Configs->GetTheme();
        if (ImGui::Begin(CurrentTheme->Name.c_str()))
        {
            ImGui::ShowStyleEditor(CurrentTheme);
            ImGui::End();
        }
    }

    if (ShowAboutWindow)
    {
        ImGui::ShowAboutWindow(&ShowAboutWindow);
    }
}

void ImGuiEditor::DrawMenuBar()
{
    const ImGuiEditorStyle& EditorStyle = GetEditorStyle();
    IMGUI_SCOPED_COLOR(ImGuiCol_MenuBarBg, ToColor(EditorStyle.MenuBarBackground));
    IMGUI_SCOPED_COLOR(ImGuiCol_Text, ToColor(EditorStyle.MenuBarText));
    IMGUI_SCOPED_COLOR(ImGuiCol_TextDisabled, ToColor(EditorStyle.MenuBarTextDisabled));
    IMGUI_SCOPED_COLOR(ImGuiCol_Header, ToColor(EditorStyle.MenuHeader));
    IMGUI_SCOPED_COLOR(ImGuiCol_HeaderHovered, ToColor(EditorStyle.MenuHeaderHovered));
    IMGUI_SCOPED_COLOR(ImGuiCol_HeaderActive, ToColor(EditorStyle.MenuHeaderActive));
    IMGUI_SCOPED_COLOR(ImGuiCol_PopupBg, ToColor(EditorStyle.MenuPopupBackground));
    IMGUI_SCOPED_COLOR(ImGuiCol_FrameBg, ToColor(EditorStyle.MenuFrameBackground));
    IMGUI_SCOPED_COLOR(ImGuiCol_FrameBgHovered, ToColor(EditorStyle.MenuFrameBackgroundHovered));
    IMGUI_SCOPED_COLOR(ImGuiCol_FrameBgActive, ToColor(EditorStyle.MenuFrameBackgroundActive));
    IMGUI_SCOPED_COLOR(ImGuiCol_Border, ToColor(EditorStyle.MenuBorder));
    IMGUI_SCOPED_COLOR(ImGuiCol_Separator, ToColor(EditorStyle.MenuSeparator));

    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem(ICON_BLENDER_FILE_NEW " New", "Ctrl+N"))
            {
            }

            if (ImGui::MenuItem(ICON_BLENDER_FILE_FOLDER " Open...", "Ctrl+O"))
            {
            }

            if (ImGui::BeginMenu(ICON_BLENDER_FILE_FOLDER " Open Recent"))
            {
                for (const auto& RecentScene : RecentScenes)
                {
                    if (ImGui::MenuItem(RecentScene.c_str()))
                    {
                    }
                }
                if (!RecentScenes.empty())
                {
                    ImGui::Separator();
                }
                if (ImGui::MenuItem("Clear Recent Files List...", nullptr, false, false))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_FILE_REFRESH " Revert"))
            {
            }
            if (ImGui::BeginMenu(ICON_BLENDER_RECOVER_LAST " Recover"))
            {
                if (ImGui::MenuItem("Auto Save..."))
                {
                }
                if (ImGui::MenuItem("Auto Save Temporary Files..."))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save", "Ctrl+S"))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save As...", "Ctrl+Shift+S"))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save Copy..."))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_TICK " Save Incremental", "Ctrl+Alt+S"))
            {
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_LINK_BLEND " Link..."))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_APPEND_BLEND " Append..."))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_FILE_IMAGE " Data Previews"))
            {
            }

            ImGui::Separator();
            if (ImGui::BeginMenu(ICON_BLENDER_IMPORT " Import"))
            {
                if (ImGui::MenuItem("glTF 2.0 (.glb/.gltf)"))
                {
                }
                if (ImGui::MenuItem("Wavefront (.obj)"))
                {
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(ICON_BLENDER_EXPORT " Export"))
            {
                if (ImGui::MenuItem("glTF 2.0 (.glb/.gltf)"))
                {
                }
                if (ImGui::MenuItem("Wavefront (.obj)"))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::BeginMenu(ICON_BLENDER_FILE_3D " External Data"))
            {
                if (ImGui::MenuItem("Pack Resources"))
                {
                }
                if (ImGui::MenuItem("Unpack Resources"))
                {
                }
                if (ImGui::MenuItem("Report Missing Files"))
                {
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(ICON_BLENDER_TRASH " Clean Up"))
            {
                if (ImGui::MenuItem("Purge All"))
                {
                }
                if (ImGui::MenuItem("Recursive Unused Data-Blocks"))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::BeginMenu(ICON_BLENDER_FILE_BLEND " Defaults"))
            {
                if (ImGui::MenuItem("Save Startup File"))
                {
                }
                if (ImGui::MenuItem("Load Factory Settings"))
                {
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::MenuItem(ICON_BLENDER_QUIT " Quit", "Ctrl+Q"))
            {
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit"))
        {
            if (ImGui::BeginMenu("Theme"))
            {
                auto CurrentTheme = Configs->GetTheme();

                for (auto& [Name, Theme] : Configs->GetThemes())
                {
                    if (ImGui::MenuItem(Name.c_str(), nullptr, CurrentTheme && CurrentTheme->Name == Name))
                    {
                        Configs->SetTheme(Name);
                    }
                }

                if (ImGui::MenuItem("ThemeEditor") && CurrentTheme)
                {
                    ShowThemeEditor = true;
                }

                ImGui::EndMenu();
            }

            ImGui::Separator();
            if (ImGui::MenuItem("Preferences..."))
            {
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem(ICON_BLENDER_QUESTION " Manual"))
            {
            }
            if (ImGui::MenuItem(ICON_BLENDER_INFO " About RockCat"))
            {
                ShowAboutWindow = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("ThemeEditor"))
            {
                ShowThemeEditor = true;
            }
            ImGui::EndMenu();
        }

        const float UiScale = ImGui::GetFontSize() / EditorStyle.UiScaleReferenceFontSize;
        const float RightWidth = (EditorStyle.SceneSelectorWidth + EditorStyle.ViewLayerSelectorWidth + EditorStyle.SelectorSpacing) * UiScale;
        const float WindowWidth = ImGui::GetWindowWidth();
        const float RightStartX = std::max(0.0f, WindowWidth - RightWidth - ImGui::GetStyle().WindowPadding.x);

        ImGui::SameLine(0.0f, EditorStyle.TopbarSectionSpacing * UiScale);
        const ImVec2 SeparatorPos = ImGui::GetCursorScreenPos();
        const float HeaderHeight = ImGui::GetFrameHeight();
        ImGui::Dummy(ImVec2(EditorStyle.TopbarSeparatorWidth, HeaderHeight));
        ImGuiDrawList::Get().DrawLine(
            ImVec2(SeparatorPos.x, SeparatorPos.y + EditorStyle.TopbarSeparatorInset * UiScale),
            ImVec2(SeparatorPos.x, SeparatorPos.y + HeaderHeight - EditorStyle.TopbarSeparatorInset * UiScale),
            ImGui::GetColorU32(EditorStyle.TopbarSeparatorColor),
            EditorStyle.TopbarSeparatorThickness);
        ImGui::SameLine(0.0f, EditorStyle.TopbarTabsSpacing * UiScale);

        DrawWorkspaceTabs(ImGui::GetWindowPos().x + RightStartX - EditorStyle.TopbarTabsEndGap * UiScale);

        if (RightStartX > EditorStyle.TopbarSelectorMinStart * UiScale)
        {
            ImGui::SameLine(RightStartX);
            ImGui::SetNextItemWidth(EditorStyle.SceneSelectorWidth * UiScale);
            if (ImGui::BeginCombo("##TopbarScene", ICON_BLENDER_SCENE " Scene"))
            {
                if (ImGui::Selectable("Scene", true))
                {
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine(0.0f, EditorStyle.SelectorSpacing * UiScale);
            ImGui::SetNextItemWidth(EditorStyle.ViewLayerSelectorWidth * UiScale);
            if (ImGui::BeginCombo("##TopbarViewLayer", ICON_BLENDER_RENDERLAYERS " ViewLayer"))
            {
                if (ImGui::Selectable("ViewLayer", true))
                {
                }
                ImGui::EndCombo();
            }
        }

        ImGui::EndMainMenuBar();
    }
}

void ImGuiEditor::DrawWorkspaceTabs(float MaxScreenX)
{
    const ImGuiEditorStyle& EditorStyle = GetEditorStyle();
    static const char* const Workspaces[] =
    {
        "Layout",
        "Modeling",
        "Texture Paint",
        "Shading",
    };

    const float UiScale = ImGui::GetFontSize() / EditorStyle.UiScaleReferenceFontSize;
    const float TabHeight = ImGui::GetFrameHeight();
    const float TabPaddingX = EditorStyle.WorkspaceTabPaddingX * UiScale;
    const float TabSpacing = EditorStyle.WorkspaceTabSpacing * UiScale;
    IImGuiDrawList& DrawList = ImGuiDrawList::Get();

    for (int32_t Index = 0; Index < static_cast<int32_t>(sizeof(Workspaces) / sizeof(Workspaces[0])); ++Index)
    {
        const char* const Label = Workspaces[Index];
        const ImVec2 TextSize = ImGui::CalcTextSize(Label);
        const ImVec2 TabSize(TextSize.x + TabPaddingX * 2.0f, TabHeight);
        const ImVec2 TabPos = ImGui::GetCursorScreenPos();

        /// Workspace switching does not exist yet. Stop drawing at the right-hand selectors rather
        /// than letting the tabs run underneath them.
        if (TabPos.x + TabSize.x > MaxScreenX)
        {
            break;
        }

        const bool Active = Index == ActiveWorkspace;
        const bool Pressed = ImGui::InvisibleButton(Label, TabSize);
        const bool Hovered = ImGui::IsItemHovered();

        if (Active)
        {
            DrawList.FillRect(TabPos, TabPos + TabSize, ImGui::GetColorU32(EditorStyle.WorkspaceTabActiveBackground), EditorStyle.WorkspaceTabRounding * UiScale);
        }
        else if (Hovered)
        {
            DrawList.FillRect(TabPos, TabPos + TabSize, ImGui::GetColorU32(EditorStyle.WorkspaceTabHoveredBackground), EditorStyle.WorkspaceTabRounding * UiScale);
        }

        const ImU32 TextColor = Active
            ? ImGui::GetColorU32(EditorStyle.WorkspaceTabActiveText)
            : (Hovered ? ImGui::GetColorU32(EditorStyle.WorkspaceTabHoveredText) : ImGui::GetColorU32(EditorStyle.WorkspaceTabText));
        DrawList.DrawText(
            ImVec2(TabPos.x + TabPaddingX, TabPos.y + (TabHeight - TextSize.y) * 0.5f),
            TextColor,
            Label);

        if (Pressed)
        {
            ActiveWorkspace = Index;
        }

        ImGui::SameLine(0.0f, TabSpacing);
    }
}

ImGuiEditor::ScopedDockSpace::ScopedDockSpace(const char* const DockSpaceName, const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImGuiEditorStyle& InEditorStyle)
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

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, InEditorStyle.DockSpaceWindowRounding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, InEditorStyle.DockSpaceWindowBorderSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, InEditorStyle.DockSpaceWindowPadding);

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
            RebuildDefaultLayout(Panels, Size, InEditorStyle);
        }
    }
}

ImGuiEditor::ScopedDockSpace::~ScopedDockSpace()
{
    ImGui::PopStyleVar(3);
    ImGui::End();
}

void ImGuiEditor::ScopedDockSpace::RebuildDefaultLayout(const std::vector<std::shared_ptr<class ImGuiPanel>>& Panels, const ImVec2& DockSpaceSize, const ImGuiEditorStyle& InEditorStyle)
{
    const char* LogWindow = nullptr;
    const char* SceneWindow = nullptr;
    const char* AssetBrowserWindow = nullptr;
    const char* SceneOutlinerWindow = nullptr;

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
        else if (Title == "Scene Outliner")
        {
            SceneOutlinerWindow = Panel->GetWindowName();
        }
    }

    const ImGuiID DockSpaceId = ImGui::GetID(Name);
    ImGui::DockBuilderRemoveNode(DockSpaceId);
    ImGui::DockBuilderAddNode(DockSpaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(DockSpaceId, DockSpaceSize);

    /// Scene stays as the central node. Scene Outliner takes the right edge and the bottom is shared
    /// between the asset browser on the left and the log console on the right.
    ImGuiID CenterId = DockSpaceId;
    const ImGuiID SceneOutlinerId = ImGui::DockBuilderSplitNode(CenterId, ImGuiDir_Right, InEditorStyle.InspectorSplit, nullptr, &CenterId);
    ImGuiID BottomId = ImGui::DockBuilderSplitNode(CenterId, ImGuiDir_Down, InEditorStyle.BottomSplit, nullptr, &CenterId);
    const ImGuiID AssetBrowserId = ImGui::DockBuilderSplitNode(BottomId, ImGuiDir_Left, InEditorStyle.AssetBrowserSplit, nullptr, &BottomId);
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
    if (SceneOutlinerWindow)
    {
        ImGui::DockBuilderDockWindow(SceneOutlinerWindow, SceneOutlinerId);
    }

    ImGui::DockBuilderFinish(DockSpaceId);
}

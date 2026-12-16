#include "Editor/Panels/AssetBrowserPanel.h"
#include "Editor/Icons/Icons.h"
#include "Paths.h"

#include <algorithm>

namespace
{
	string GetDirectoryName(const std::filesystem::path& Directory)
	{
		const std::string Name = Directory.filename().string();
		return Name.empty() ? string(Directory.generic_string()) : string(Name);
	}

	const char* GetEntryIcon(bool IsDirectory, const string& Extension)
	{
		if (IsDirectory)
		{
			return ICON_ASSET_FOLDER;
		}

		if (Extension == "png" || Extension == "jpg" || Extension == "jpeg" || Extension == "bmp" ||
			Extension == "tga" || Extension == "dds" || Extension == "ktx" || Extension == "ktx2" ||
			Extension == "hdr" || Extension == "exr" || Extension == "webp" || Extension == "gif")
		{
			return ICON_ASSET_IMAGE;
		}

		if (Extension == "gltf" || Extension == "glb" || Extension == "obj" || Extension == "fbx")
		{
			return ICON_ASSET_MODEL;
		}

		if (Extension == "json")
		{
			return ICON_ASSET_JSON;
		}

		if (Extension == "hlsl" || Extension == "vert" || Extension == "frag" || Extension == "comp" || Extension == "geom")
		{
			return ICON_ASSET_SHADER;
		}

		if (Extension == "ttf" || Extension == "otf")
		{
			return ICON_ASSET_FONT;
		}

		return ICON_ASSET_FILE;
	}

	string GetEntryTypeName(bool IsDirectory, const string& Extension)
	{
		if (IsDirectory)
		{
			return string("Folder");
		}

		return Extension.empty() ? string("File") : Extension.uppercase();
	}

	string FormatByteSize(uint64_t Size)
	{
		constexpr uint64_t KiB = 1024u;
		constexpr uint64_t MiB = KiB * 1024u;
		constexpr uint64_t GiB = MiB * 1024u;

		if (Size < KiB)
		{
			return string::format("{} B", Size);
		}
		if (Size < MiB)
		{
			return string::format("{:.1f} KiB", static_cast<double>(Size) / static_cast<double>(KiB));
		}
		if (Size < GiB)
		{
			return string::format("{:.1f} MiB", static_cast<double>(Size) / static_cast<double>(MiB));
		}
		return string::format("{:.1f} GiB", static_cast<double>(Size) / static_cast<double>(GiB));
	}
}

AssetBrowserPanel::AssetBrowserPanel()
	: ImGuiPanel("Assets", ICON_ASSET_BROWSER)
	, RootDirectory(Paths::AssetPath().lexically_normal())
	, CurrentDirectory(RootDirectory)
{
}

void AssetBrowserPanel::SetOnSelectionChanged(FOnSelectionChanged&& Callback)
{
	OnSelectionChanged = std::move(Callback);
}

void AssetBrowserPanel::OnDraw()
{
	if (DirectoryDirty)
	{
		RefreshDirectory();
		DirectoryDirty = false;
	}

	DrawToolBar();
	DrawBreadcrumb();
	ImGui::Separator();

	const float TreeWidth = std::min(ImGui::GetFontSize() * 10.0f, ImGui::GetContentRegionAvail().x * 0.45f);
	if (ImGui::BeginChild("AssetBrowserTree", ImVec2(TreeWidth, 0.0f), ImGuiChildFlags_Borders))
	{
		DrawDirectoryTree();
	}
	ImGui::EndChild();

	ImGui::SameLine();

	if (ImGui::BeginChild("AssetBrowserContent", ImVec2(0.0f, 0.0f)))
	{
		DrawContent();
	}
	ImGui::EndChild();
}

void AssetBrowserPanel::DrawToolBar()
{
	ImGui::AlignTextToFramePadding();

	ImGui::BeginDisabled(CurrentDirectory == RootDirectory);
	if (ImGui::Button(ICON_ASSET_UP))
	{
		NavigateTo(CurrentDirectory.parent_path());
	}
	ImGui::EndDisabled();
	ImGui::DrawToolTip("Up");

	ImGui::SameLine();
	if (ImGui::Button(ICON_ASSET_REFRESH))
	{
		DirectoryDirty = true;
	}
	ImGui::DrawToolTip("Refresh");

	ImGui::SameLine();
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
	if (ImGui::InputTextWithHint("###AssetSearch", "Search...", SearchFilter.InputBuf, sizeof(SearchFilter.InputBuf)))
	{
		SearchFilter.Build();
	}
}

void AssetBrowserPanel::DrawBreadcrumb()
{
	const string RootName = GetDirectoryName(RootDirectory);
	if (ImGui::SmallButton(RootName.c_str()))
	{
		NavigateTo(RootDirectory);
	}

	std::error_code Error;
	const std::filesystem::path RelativePath = std::filesystem::relative(CurrentDirectory, RootDirectory, Error);
	if (!Error && !RelativePath.empty() && RelativePath != ".")
	{
		std::filesystem::path AccumulatedPath = RootDirectory;
		int32_t ComponentIndex = 0;
		for (const std::filesystem::path& Part : RelativePath)
		{
			AccumulatedPath /= Part;

			ImGui::SameLine();
			ImGui::TextUnformatted(ICON_ASSET_SEPARATOR);
			ImGui::SameLine();

			IMGUI_SCOPED_ID(ComponentIndex++);
			if (ImGui::SmallButton(Part.string().c_str()))
			{
				NavigateTo(AccumulatedPath);
			}
		}
	}
}

void AssetBrowserPanel::DrawDirectoryTree()
{
	DrawDirectoryNode(RootDirectory);
}

void AssetBrowserPanel::DrawDirectoryNode(const std::filesystem::path& Directory)
{
	ImGuiTreeNodeFlags NodeFlags = ImGuiTreeNodeFlags_OpenOnArrow |
		ImGuiTreeNodeFlags_OpenOnDoubleClick |
		ImGuiTreeNodeFlags_SpanAvailWidth;
	if (Directory == CurrentDirectory)
	{
		NodeFlags |= ImGuiTreeNodeFlags_Selected;
	}
	if (IsDescendantOf(CurrentDirectory, Directory) && CurrentDirectory != Directory)
	{
		ImGui::SetNextItemOpen(true);
	}

	const std::vector<std::filesystem::path>& ChildDirectories = GetSubDirectories(Directory);
	if (ChildDirectories.empty())
	{
		NodeFlags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	}

	const string Label = string::format("{} {}", ICON_ASSET_FOLDER, GetDirectoryName(Directory).c_str());
	const bool IsOpen = ImGui::TreeNodeEx(Label.c_str(), NodeFlags);
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
	{
		NavigateTo(Directory);
	}

	if (IsOpen && !ChildDirectories.empty())
	{
		for (const std::filesystem::path& SubDirectory : ChildDirectories)
		{
			DrawDirectoryNode(SubDirectory);
		}
		ImGui::TreePop();
	}
}

void AssetBrowserPanel::DrawContent()
{
	if (SearchFilter.IsActive() && (SearchCacheDirty || SearchDirectory != CurrentDirectory))
	{
		RefreshSearchEntries();
	}

	bool HasVisibleEntry = false;
	const std::vector<DirectoryEntry>& VisibleEntries = SearchFilter.IsActive() ? SearchEntries : this->Entries;

	if (ImGui::BeginTable("AssetBrowserEntries", 3,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_Borders |
		ImGuiTableFlags_SizingStretchProp |
		ImGuiTableFlags_ScrollY))
	{
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 4.0f);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 4.0f);
		ImGui::TableHeadersRow();

		for (size_t Index = 0u; Index < VisibleEntries.size(); ++Index)
		{
			const DirectoryEntry& Entry = VisibleEntries[Index];
			if (SearchFilter.IsActive() && !SearchFilter.PassFilter(Entry.Name.c_str()))
			{
				continue;
			}

			HasVisibleEntry = true;
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			IMGUI_SCOPED_ID(static_cast<int32_t>(Index));

			const bool IsSelected = Entry.Path == SelectedPath;
			const string Label = string::format("{} {}", GetEntryIcon(Entry.IsDirectory, Entry.Extension), Entry.Name.c_str());
			if (ImGui::Selectable(Label.c_str(), IsSelected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				Select(Entry.Path);
				if (Entry.IsDirectory && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					NavigateTo(Entry.Path);
					break;
				}
			}
			ImGui::DrawToolTip(Entry.Path.generic_string().c_str());

			ImGui::TableSetColumnIndex(1);
			const string TypeName = GetEntryTypeName(Entry.IsDirectory, Entry.Extension);
			ImGui::TextUnformatted(TypeName.c_str());

			ImGui::TableSetColumnIndex(2);
			if (!Entry.IsDirectory)
			{
				const string SizeText = FormatByteSize(Entry.Size);
				ImGui::TextUnformatted(SizeText.c_str());
			}
		}

		ImGui::EndTable();
	}

	if (!HasVisibleEntry)
	{
		ImGui::TextDisabled("%s", SearchFilter.IsActive() ? "No matching assets." : "This folder is empty.");
	}
}

void AssetBrowserPanel::RefreshDirectory()
{
	SubDirectories.clear();

	std::error_code Error;
	if (!std::filesystem::is_directory(CurrentDirectory, Error))
	{
		CurrentDirectory = RootDirectory;
	}

	if (!std::filesystem::is_directory(CurrentDirectory, Error))
	{
		Entries.clear();
		SearchEntries.clear();
		SearchCacheDirty = true;
		if (!SelectedPath.empty())
		{
			SelectedPath.clear();
			NotifySelectionChanged();
		}
		return;
	}

	std::vector<DirectoryEntry> DirectoryEntries;
	std::vector<DirectoryEntry> FileEntries;
	std::filesystem::directory_iterator Iterator(CurrentDirectory, std::filesystem::directory_options::skip_permission_denied, Error);
	const std::filesystem::directory_iterator End;
	while (!Error && Iterator != End)
	{
		DirectoryEntry Entry;
		if (CreateDirectoryEntry(*Iterator, Entry))
		{
			if (Entry.IsDirectory)
			{
				DirectoryEntries.push_back(std::move(Entry));
			}
			else
			{
				FileEntries.push_back(std::move(Entry));
			}
		}

		Iterator.increment(Error);
	}

	auto SortEntries = [](std::vector<DirectoryEntry>& Entries)
	{
		std::sort(Entries.begin(), Entries.end(), [](const DirectoryEntry& Left, const DirectoryEntry& Right)
		{
			return Left.Name < Right.Name;
		});
	};
	SortEntries(DirectoryEntries);
	SortEntries(FileEntries);

	Entries.clear();
	Entries.reserve(DirectoryEntries.size() + FileEntries.size());
	for (auto& Entry : DirectoryEntries)
	{
		Entries.push_back(std::move(Entry));
	}
	for (auto& Entry : FileEntries)
	{
		Entries.push_back(std::move(Entry));
	}
	SearchCacheDirty = true;

	if (!SelectedPath.empty())
	{
		std::error_code SelectedError;
		if (!std::filesystem::exists(SelectedPath, SelectedError) || SelectedPath.parent_path() != CurrentDirectory)
		{
			SelectedPath.clear();
			NotifySelectionChanged();
		}
	}
}

void AssetBrowserPanel::RefreshSearchEntries()
{
	SearchEntries.clear();

	std::error_code Error;
	std::filesystem::recursive_directory_iterator Iterator(
		CurrentDirectory,
		std::filesystem::directory_options::skip_permission_denied,
		Error);
	const std::filesystem::recursive_directory_iterator End;
	while (!Error && Iterator != End)
	{
		DirectoryEntry Entry;
		if (CreateDirectoryEntry(*Iterator, Entry) && !Entry.IsDirectory)
		{
			SearchEntries.push_back(std::move(Entry));
		}

		Iterator.increment(Error);
	}

	std::sort(SearchEntries.begin(), SearchEntries.end(), [](const DirectoryEntry& Left, const DirectoryEntry& Right)
	{
		return Left.Path.generic_string() < Right.Path.generic_string();
	});

	SearchDirectory = CurrentDirectory;
	SearchCacheDirty = false;
}

void AssetBrowserPanel::NavigateTo(const std::filesystem::path& Directory)
{
	const std::filesystem::path NormalizedDirectory = Directory.lexically_normal();
	if (NormalizedDirectory == CurrentDirectory)
	{
		return;
	}

	CurrentDirectory = NormalizedDirectory;
	DirectoryDirty = true;
	SearchCacheDirty = true;

	if (!SelectedPath.empty())
	{
		SelectedPath.clear();
		NotifySelectionChanged();
	}
}

void AssetBrowserPanel::Select(const std::filesystem::path& Path)
{
	if (SelectedPath == Path)
	{
		return;
	}

	SelectedPath = Path;
	NotifySelectionChanged();
}

void AssetBrowserPanel::NotifySelectionChanged()
{
	if (OnSelectionChanged)
	{
		OnSelectionChanged(SelectedPath);
	}
}

const std::vector<std::filesystem::path>& AssetBrowserPanel::GetSubDirectories(const std::filesystem::path& Directory)
{
	if (const auto It = this->SubDirectories.find(Directory); It != this->SubDirectories.end())
	{
		return It->second;
	}

	std::vector<std::filesystem::path> ChildDirectories;
	std::error_code Error;
	std::filesystem::directory_iterator Iterator(Directory, std::filesystem::directory_options::skip_permission_denied, Error);
	const std::filesystem::directory_iterator End;
	while (!Error && Iterator != End)
	{
		std::error_code EntryError;
		if (Iterator->is_directory(EntryError) && !EntryError)
		{
			ChildDirectories.push_back(Iterator->path());
		}
		Iterator.increment(Error);
	}

	std::sort(ChildDirectories.begin(), ChildDirectories.end(), [](const std::filesystem::path& Left, const std::filesystem::path& Right)
	{
		return Left.filename().generic_string() < Right.filename().generic_string();
	});

	return this->SubDirectories.emplace(Directory, std::move(ChildDirectories)).first->second;
}

bool AssetBrowserPanel::CreateDirectoryEntry(const std::filesystem::directory_entry& Entry, DirectoryEntry& Result) const
{
	std::error_code Error;
	Result.Path = Entry.path();
	Result.Name = string(Result.Path.filename().string());
	Result.IsDirectory = Entry.is_directory(Error);
	if (Error)
	{
		return false;
	}

	if (!Result.IsDirectory)
	{
		string Extension(Result.Path.extension().string());
		Extension.tolower();
		if (!Extension.empty() && Extension.front() == '.')
		{
			Extension.erase(0u, 1u);
		}
		Result.Extension = std::move(Extension);

		Result.Size = static_cast<uint64_t>(Entry.file_size(Error));
		if (Error)
		{
			Result.Size = 0u;
		}
	}

	return true;
}

bool AssetBrowserPanel::IsDescendantOf(const std::filesystem::path& Path, const std::filesystem::path& Ancestor) const
{
	const std::string PathString = Path.lexically_normal().generic_string();
	const std::string AncestorString = Ancestor.lexically_normal().generic_string();
	if (PathString == AncestorString)
	{
		return true;
	}

	if (!AncestorString.empty() && AncestorString.back() == '/')
	{
		return PathString.compare(0u, AncestorString.size(), AncestorString) == 0;
	}

	return PathString.size() > AncestorString.size() &&
		PathString.compare(0u, AncestorString.size(), AncestorString) == 0 &&
		PathString[AncestorString.size()] == '/';
}

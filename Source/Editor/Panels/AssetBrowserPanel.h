#pragma once

#include "Editor/ImGuiPanel.h"

class AssetBrowserPanel : public ImGuiPanel
{
public:
	using FOnSelectionChanged = std::function<void(const std::filesystem::path&)>;

	AssetBrowserPanel();

	void SetOnSelectionChanged(FOnSelectionChanged&& Callback);
protected:
	void OnDraw() override final;
private:
	struct DirectoryEntry
	{
		std::filesystem::path Path;
		string Name;
		string Extension;
		uint64_t Size = 0u;
		bool IsDirectory = false;
	};

	void DrawToolBar();
	void DrawBreadcrumb();
	void DrawDirectoryTree();
	void DrawDirectoryNode(const std::filesystem::path& Directory);
	void DrawContent();

	void RefreshDirectory();
	void RefreshSearchEntries();
	void NavigateTo(const std::filesystem::path& Directory);
	void Select(const std::filesystem::path& Path);
	void NotifySelectionChanged();

	const std::vector<std::filesystem::path>& GetSubDirectories(const std::filesystem::path& Directory);
	bool IsDescendantOf(const std::filesystem::path& Path, const std::filesystem::path& Ancestor) const;
	bool CreateDirectoryEntry(const std::filesystem::directory_entry& Entry, DirectoryEntry& Result) const;

	FOnSelectionChanged m_OnSelectionChanged;
	std::filesystem::path m_RootDirectory;
	std::filesystem::path m_CurrentDirectory;
	std::filesystem::path m_SelectedPath;
	std::vector<DirectoryEntry> m_Entries;
	std::vector<DirectoryEntry> m_SearchEntries;
	std::map<std::filesystem::path, std::vector<std::filesystem::path>> m_SubDirectories;
	std::filesystem::path m_SearchDirectory;
	ImGuiTextFilter m_SearchFilter;
	bool m_DirectoryDirty = true;
	bool m_SearchCacheDirty = true;
};

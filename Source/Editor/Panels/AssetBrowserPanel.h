#pragma once

#include "Editor/AssetThumbnailProvider.h"
#include "Editor/ImGuiPanel.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <vector>

class AssetBrowserPanel : public ImGuiPanel
{
public:
	using FOnSelectionChanged = std::function<void(const std::filesystem::path&)>;
	using FOnTreeWidthChanged = std::function<void(float)>;

	explicit AssetBrowserPanel(FAssetThumbnailProvider InThumbnailProvider = {}, float InSavedTreeWidthFraction = 0.0f);

	void SetOnSelectionChanged(FOnSelectionChanged&& Callback);
	void SetOnTreeWidthChanged(FOnTreeWidthChanged&& Callback);
protected:
	void OnDraw() override final;
private:
	enum class EViewMode : uint8_t
	{
		VerticalList,
		HorizontalList,
		Thumbnails
	};

	enum class ESortField : uint8_t
	{
		Name,
		Extension,
		ModifiedDate,
		Size
	};

	struct DirectoryEntry
	{
		std::filesystem::path Path;
		string Name;
		string Extension;
		uint64_t Size = 0u;
		std::filesystem::file_time_type ModifiedTime{};
		bool HasModifiedTime = false;
		bool IsDirectory = false;
	};

	void DrawToolBar();
	void DrawViewControls();
	void DrawViewOptionsMenu();
	void DrawBreadcrumb(float ReservedRightWidth);
	void DrawDirectoryTree();
	void DrawDirectoryNode(const std::filesystem::path& Directory);
	void DrawContent();
	void MeasureListColumnWidths(const std::vector<const DirectoryEntry*>& VisibleEntries, float& OutDateTextWidth, float& OutSizeTextWidth) const;
	void DrawVerticalList(const std::vector<const DirectoryEntry*>& VisibleEntries);
	void DrawHorizontalList(const std::vector<const DirectoryEntry*>& VisibleEntries);
	void DrawThumbnails(const std::vector<const DirectoryEntry*>& VisibleEntries);
	void DrawEntryToolTip(const DirectoryEntry& Entry);
	void DrawSplitter(float& LeftWidth, float MinWidth, float MaxWidth);
	void ResolveFolderIcons();
	bool RegisterDirectoryClick(const DirectoryEntry& Entry);
	void RememberNavigationPath(const std::filesystem::path& Directory);

	void RefreshDirectory();
	void RefreshRecursiveEntries();
	void CollectVisibleEntries(std::vector<const DirectoryEntry*>& OutEntries);
	void SetCurrentDirectory(const std::filesystem::path& Directory);
	void NavigateTo(const std::filesystem::path& Directory);
	void GoBack();
	void GoForward();
	void Select(const std::filesystem::path& Path);
	void NotifySelectionChanged();

	const std::vector<std::filesystem::path>& GetSubDirectories(const std::filesystem::path& Directory);
	bool IsDescendantOf(const std::filesystem::path& Path, const std::filesystem::path& Ancestor) const;
	bool CreateDirectoryEntry(const std::filesystem::directory_entry& Entry, DirectoryEntry& Result) const;

	FOnSelectionChanged OnSelectionChanged;
	FOnTreeWidthChanged OnTreeWidthChanged;
	FAssetThumbnailProvider ThumbnailProvider;
	AssetThumbnail FolderLargeIcon;
	AssetThumbnail FolderSmallIcon;
	bool FolderIconsResolved = false;
	std::filesystem::path LastDirectoryClickPath;
	std::chrono::steady_clock::time_point LastDirectoryClickTime{};
	std::vector<std::filesystem::path> NavigationHistory;
	std::vector<std::filesystem::path> BackHistory;
	std::vector<std::filesystem::path> ForwardHistory;
	std::array<char, 1024> PathEditBuffer{};
	bool PathEditing = false;
	bool PathEditFocusRequested = false;
	std::filesystem::path RootDirectory;
	std::filesystem::path CurrentDirectory;
	std::filesystem::path SelectedPath;
	std::vector<DirectoryEntry> Entries;
	std::vector<DirectoryEntry> RecursiveEntries;
	std::map<std::filesystem::path, std::vector<std::filesystem::path>> SubDirectories;
	ImGuiTextFilter SearchFilter;
	EViewMode ViewMode = EViewMode::VerticalList;
	ESortField SortField = ESortField::Name;
	bool ReverseSorting = false;
	bool ShowSizeColumn = true;
	bool ShowDateColumn = true;
	int32_t RecursionDepth = 0;
	std::filesystem::path RecursiveCacheDirectory;
	int32_t RecursiveCacheDepth = -1;
	float DirectoryTreeWidth = 0.0f;
	float SavedTreeWidthFraction = 0.0f;
	bool DirectoryDirty = true;
	bool RecursiveCacheDirty = true;
};

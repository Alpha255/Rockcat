#include "Editor/Panels/SceneOutlinerPanel.h"
#include "Editor/Icons/Icons.h"
#include "Editor/ImGuiUIStyle.h"
#include "Core/Definitions.h"
#include "Paths.h"

#include <chrono>

namespace
{
	std::string PathToUtf8(const std::filesystem::path& Path, bool Generic = false)
	{
#if defined(__cpp_char8_t)
		const std::u8string Utf8 = Generic ? Path.generic_u8string() : Path.u8string();
		return std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
#else
		return Generic ? Path.generic_u8string() : Path.u8string();
#endif
	}

	string GetAssetTypeName(const std::filesystem::path& Path, bool IsDirectory)
	{
		if (IsDirectory)
		{
			return string("Folder");
		}

		const string Extension(PathToUtf8(Path.extension()));
		return Extension.size() > 1u ? string(Extension.substr(1u)).uppercase() : string("File");
	}

	string GetDisplayPath(const std::filesystem::path& Path)
	{
		std::error_code Error;
		const std::filesystem::path RelativePath = std::filesystem::relative(Path, Paths::AssetPath(), Error);
		if (!Error && !RelativePath.empty() && RelativePath != ".")
		{
			return string(PathToUtf8(RelativePath, true));
		}
		return string(PathToUtf8(Path, true));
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

	std::chrono::system_clock::time_point FileTimeToSystemTime(const std::filesystem::file_time_type& FileTime)
	{
#if defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L
		return std::chrono::clock_cast<std::chrono::system_clock>(FileTime);
#else
		constexpr auto EpochOffset = std::chrono::seconds(11644473600LL);
		return std::chrono::system_clock::time_point(
			std::chrono::duration_cast<std::chrono::system_clock::duration>(FileTime.time_since_epoch() - EpochOffset));
#endif
	}
}

SceneOutlinerPanel::SceneOutlinerPanel()
	: ImGuiPanel("Scene Outliner", ICON_SCENE_OUTLINER, nullptr, 0, "inspector")
{
}

void SceneOutlinerPanel::InspectAsset(const std::filesystem::path& Path)
{
	AssetPath = Path;
}

void SceneOutlinerPanel::OnDraw()
{
	if (AssetPath.empty())
	{
		ImGui::TextDisabled("Select an asset in the Assets panel to inspect it.");
		return;
	}

	std::error_code Error;
	if (!std::filesystem::exists(AssetPath, Error))
	{
		ImGui::TextDisabled("The selected asset no longer exists.");
		return;
	}

	const bool IsDirectory = std::filesystem::is_directory(AssetPath, Error);
	if (Error)
	{
		ImGui::TextDisabled("Unable to inspect the selected asset.");
		return;
	}

	ImGui::SeparatorText("Asset");
	if (ImGui::BeginTable("SceneOutlinerProperties", 2,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingStretchProp))
	{
		ImGui::TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * ImGuiUIStyle::Get().SceneOutliner.PropertyColumnWidthScale);
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

		const std::string Name = PathToUtf8(AssetPath.filename());
		DrawProperty("Name", Name.empty() ? PathToUtf8(AssetPath, true) : Name);
		DrawProperty("Type", GetAssetTypeName(AssetPath, IsDirectory));
		DrawProperty("Path", GetDisplayPath(AssetPath));

		if (!IsDirectory)
		{
			std::error_code SizeError;
			const uintmax_t Size = std::filesystem::file_size(AssetPath, SizeError);
			DrawProperty("Size", SizeError ? std::string("Unavailable") : FormatByteSize(static_cast<uint64_t>(Size)));
		}

		std::error_code TimeError;
		const std::filesystem::file_time_type FileTime = std::filesystem::last_write_time(AssetPath, TimeError);
		if (!TimeError)
		{
			DrawProperty("Modified", Utils::GetTimepointString(FileTimeToSystemTime(FileTime)));
		}

		ImGui::EndTable();
	}
}

void SceneOutlinerPanel::DrawProperty(const char* const Label, const std::string& Value)
{
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::TextUnformatted(Label);
	ImGui::TableSetColumnIndex(1);
	ImGui::TextWrapped("%s", Value.c_str());
}

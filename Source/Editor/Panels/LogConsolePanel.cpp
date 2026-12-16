#include "Editor/Panels/LogConsolePanel.h"
#include "Editor/Icons/Icons.h"

namespace
{
	/// Keeps the console bounded when logging outpaces the UI thread.
	constexpr size_t MaxLogMessages = 10000u;
}

LogConsolePanel::LogMessage::LogMessage(const spdlog::details::log_msg& Message, int32_t MessageID)
	: Level(Message.level)
	, Text(Message.payload.data(), Message.payload.size())
	, Time(Message.time)
	, ID(MessageID)
{
}

LogConsolePanel::LogConsolePanel()
	: ImGuiPanel("Log", ICON_LOG_CONSOLE)
{
	LogLevelConfigs.resize(spdlog::level::level_enum::off);
	LogLevelConfigs[spdlog::level::level_enum::trace] = 
	{
		ICON_LOG_TRACE,
		Math::Color::Silver
	};
	LogLevelConfigs[spdlog::level::level_enum::debug] =
	{
		ICON_LOG_DEBUG,
		Math::Color::Cyan
	};
	LogLevelConfigs[spdlog::level::level_enum::info] = 
	{
		ICON_LOG_INFO,
		Math::Color::White
	};
	LogLevelConfigs[spdlog::level::level_enum::warn] = 
	{
		ICON_LOG_WARNING,
		Math::Color::Yellow
	};
	LogLevelConfigs[spdlog::level::level_enum::err] = 
	{
		ICON_LOG_ERROR,
		Math::Color::Red
	};
	LogLevelConfigs[spdlog::level::level_enum::critical] = 
	{
		ICON_LOG_FATAL,
		Math::Color::Purple
	};

	for (uint32_t Index = spdlog::level::level_enum::trace; Index < spdlog::level::level_enum::off; ++Index)
	{
		LogLevelFilter |= 1 << Index;
	}
}

void LogConsolePanel::Log(const spdlog::details::log_msg& Message)
{
	std::lock_guard Locker(LogLock);
	if (PendingMessages.size() >= MaxLogMessages)
	{
		PendingMessages.erase(PendingMessages.begin(), PendingMessages.begin() + MaxLogMessages / 2u);
	}

	PendingMessages.emplace_back(Message, NextMessageID++);
}

void LogConsolePanel::DrawHeader()
{
	ImGui::AlignTextToFramePadding();
	
	IMGUI_SCOPED_COLOR(ImGuiCol_Button, Math::Color::Black);
	if (ImGui::Button(ICON_LOG_SETTING))
	{
		ImGui::OpenPopup("SettingsPopup");
	}
	if (ImGui::BeginPopup("SettingsPopup"))
	{
		if (ImGui::Button("Clear"))
		{
			ClearLogs();
		}
		ImGui::EndPopup();
	}
	
	ImGui::SameLine();
	ImGui::TextUnformatted(ICON_LOG_SEARCH);

	auto& Style = ImGui::GetStyle();
	
	IMGUI_SCOPED_STYLE(ImGuiStyleVar_ItemSpacing, Math::Vector2(2.0f, Style.ItemSpacing.y));
	float LogLevelButtonWidth = ((ImGui::CalcTextSize(LogLevelConfigs[spdlog::level::debug].Icon) +
		Style.FramePadding * 2.0f).x + Style.ItemSpacing.x) * 6.0f;

	IMGUI_SCOPED_STYLE(ImGuiStyleVar_FrameBorderSize, 0.0f);
	IMGUI_SCOPED_COLOR(ImGuiCol_FrameBg, Math::Color::Black);
	ImGui::SameLine();
	const float FilterWidth = (ImGui::GetContentRegionAvail().x - LogLevelButtonWidth) / 2.0f;
	ImGui::SetNextItemWidth(FilterWidth);
	TextFilter.DrawWithHint("###LogFilter", "Search...");
	ImGui::DrawItemActivityOutline(2.0f, true);

	ImGui::SameLine(0.0f, FilterWidth);
	for (uint32_t Index = spdlog::level::level_enum::trace; Index < spdlog::level::level_enum::off; ++Index)
	{
		IMGUI_SCOPED_COLOR(ImGuiCol_Button, Math::Color::Black);

		uint32_t LogLevel = 1 << Index;
		const auto& TextColor = (LogLevel & LogLevelFilter) ? LogLevelConfigs[Index].TextColor : Math::Color::Gray;
		IMGUI_SCOPED_COLOR(ImGuiCol_Text, TextColor);

		if (ImGui::Button(LogLevelConfigs[Index].Icon))
		{
			LogLevelFilter ^= LogLevel;
		}

		if (ImGui::IsItemHovered())
		{
			/// level_string_views lives in spdlog's common-inl.h, which a compiled spdlog keeps to
			/// itself; to_string_view() is the declared part of the same table.
			const spdlog::string_view_t LevelName = spdlog::level::to_string_view(static_cast<spdlog::level::level_enum>(Index));
			ImGui::SetTooltip("%.*s", static_cast<int>(LevelName.size()), LevelName.data());
		}

		ImGui::SameLine();
	}

}

void LogConsolePanel::DrawLogs()
{
	if (ImGui::BeginTable("Logs", 2,
		ImGuiTableFlags_NoSavedSettings |
		ImGuiTableFlags_Borders |
		ImGuiTableFlags_SizingStretchProp |
		ImGuiTableFlags_ScrollY |
		ImGuiTableFlags_RowBg))
	{
		ImGui::TableSetupScrollFreeze(0, 1);

		for (const auto& Message : LogMessages)
		{
			if (TextFilter.IsActive() && !TextFilter.PassFilter(Message.Text.c_str()))
			{
				continue;
			}

			if (!(LogLevelFilter & (1 << Message.Level)))
			{
				continue;
			}

			IMGUI_SCOPED_COLOR(ImGuiCol_Text, LogLevelConfigs[Message.Level].TextColor);
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(LogLevelConfigs[Message.Level].Icon);

			IMGUI_SCOPED_ID(Message.ID);
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(Message.Text.c_str());

			IMGUI_SCOPED_COLOR(ImGuiCol_Text, Math::Color::White);
			if (ImGui::BeginPopupContextItem(Message.Text.c_str()))
			{
				if (ImGui::MenuItem("Copy"))
				{
					ImGui::SetClipboardText(Message.Text.c_str());
				}

				ImGui::EndPopup();
			}

			ImGui::TableNextRow();
		}

		ImGui::EndTable();
	}
}

void LogConsolePanel::OnDraw()
{
	DrainLogs();
	DrawHeader();
	ImGui::Separator();
	DrawLogs();
}

void LogConsolePanel::DrainLogs()
{
	std::vector<LogMessage> DrainedMessages;
	{
		std::lock_guard Locker(LogLock);
		DrainedMessages.swap(this->PendingMessages);
	}

	for (auto& Message : DrainedMessages)
	{
		LogMessages.push_back(std::move(Message));
	}

	if (LogMessages.size() > MaxLogMessages)
	{
		LogMessages.erase(LogMessages.begin(), LogMessages.begin() + (LogMessages.size() - MaxLogMessages));
	}
}

void LogConsolePanel::ClearLogs()
{
	std::lock_guard Locker(LogLock);
	PendingMessages.clear();
	LogMessages.clear();
}

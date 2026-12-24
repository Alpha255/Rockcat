#include "Editor/Panels/LogConsolePanel.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/Icons/Icons.h"

#include <algorithm>

namespace
{
	/// Keeps the console bounded when logging outpaces the UI thread.
	constexpr size_t MaxLogMessages = 10000u;

	namespace LogStyle
	{
		const ImVec4 Text(0.901961f, 0.901961f, 0.901961f, 1.0f);
		const ImVec4 TextMuted(0.705882f, 0.705882f, 0.705882f, 1.0f);
		const ImVec4 MenuBackground(0.094118f, 0.094118f, 0.094118f, 1.0f);
		const ImVec4 Border(0.062745f, 0.062745f, 0.062745f, 1.0f);
		const ImVec4 Separator(0.235294f, 0.235294f, 0.235294f, 1.0f);
		const ImVec4 Accent(0.278431f, 0.447059f, 0.701961f, 1.0f);
		const ImVec4 AccentHovered(0.337255f, 0.521569f, 0.768627f, 1.0f);
		const ImVec4 AccentActive(0.250980f, 0.368627f, 0.549020f, 1.0f);
		const ImVec4 WidgetBackground(0.329412f, 0.329412f, 0.329412f, 1.0f);
		const ImVec4 WidgetHovered(0.411765f, 0.411765f, 0.411765f, 1.0f);
		const ImVec4 WidgetDark(0.239216f, 0.239216f, 0.239216f, 1.0f);
		const ImVec4 FieldBackground(0.086275f, 0.086275f, 0.086275f, 1.0f);
		const ImVec4 LogBackground(0.117647f, 0.117647f, 0.117647f, 1.0f);
	}

	bool BlenderCheckbox(const char* Label, bool& Value)
	{
		const float FrameHeight = ImGui::GetFrameHeight();
		const float BoxSize = ImGui::GetFontSize() * 0.85f;
		const float LabelSpacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const ImVec2 LabelSize = ImGui::CalcTextSize(Label);
		const ImVec2 Start = ImGui::GetCursorScreenPos();
		const float Width = BoxSize + LabelSpacing + LabelSize.x;

		const bool Pressed = ImGui::InvisibleButton(Label, ImVec2(Width, FrameHeight));
		if (Pressed)
		{
			Value = !Value;
		}

		const bool Hovered = ImGui::IsItemHovered();
		const ImVec2 BoxMin(Start.x, Start.y + (FrameHeight - BoxSize) * 0.5f);
		const ImVec2 BoxMax(BoxMin.x + BoxSize, BoxMin.y + BoxSize);
		IImGuiDrawList& DrawList = ImGuiDrawList::Get();
		const ImU32 BoxColor = Hovered
			? ImGui::GetColorU32(ImGuiCol_FrameBgHovered)
			: ImGui::GetColorU32(ImGuiCol_FrameBg);
		DrawList.FillRect(BoxMin, BoxMax, BoxColor, 2.0f);

		if (Value)
		{
			ImFont* Font = ImGui::GetFont();
			const float CheckSize = BoxSize * 0.9f;
			const ImVec2 CheckTextSize = Font->CalcTextSizeA(CheckSize, FLT_MAX, 0.0f, ICON_BLENDER_CHECKMARK);
			DrawList.DrawText(
				Font,
				CheckSize,
				ImVec2(BoxMin.x + (BoxSize - CheckTextSize.x) * 0.5f, BoxMin.y + (BoxSize - CheckTextSize.y) * 0.5f),
				ImGui::GetColorU32(ImGuiCol_CheckMark),
				ICON_BLENDER_CHECKMARK);
		}

		DrawList.DrawText(
			ImVec2(Start.x + BoxSize + LabelSpacing, Start.y + (FrameHeight - LabelSize.y) * 0.5f),
			ImGui::GetColorU32(ImGuiCol_Text),
			Label);
		return Pressed;
	}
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
		"Trace",
		Math::Color::Silver
	};
	LogLevelConfigs[spdlog::level::level_enum::debug] =
	{
		"Debug",
		Math::Color::Cyan
	};
	LogLevelConfigs[spdlog::level::level_enum::info] =
	{
		"Info",
		Math::Color::White
	};
	LogLevelConfigs[spdlog::level::level_enum::warn] =
	{
		"Warning",
		Math::Color::Yellow
	};
	LogLevelConfigs[spdlog::level::level_enum::err] =
	{
		"Error",
		Math::Color::Red
	};
	LogLevelConfigs[spdlog::level::level_enum::critical] =
	{
		"Critical",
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
	const ImGuiStyle& Style = ImGui::GetStyle();
	const float UiScale = ImGui::GetFontSize() / 12.0f;
	const float FiltersWidth = ImGui::CalcTextSize("Filters").x + Style.FramePadding.x * 2.0f;
	const float SearchWidth = std::max(
		ImGui::GetFontSize() * 5.0f,
		ImGui::GetContentRegionAvail().x - FiltersWidth - Style.ItemSpacing.x);

	ImGui::AlignTextToFramePadding();
	ImGui::PushStyleColor(ImGuiCol_FrameBg, LogStyle::FieldBackground);
	IMGUI_SCOPED_STYLE(ImGuiStyleVar_FrameBorderSize, 0.0f);
	ImGui::SetNextItemWidth(SearchWidth);
	TextFilter.DrawWithHint("###LogFilter", "Search Log");
	ImGui::DrawItemActivityOutline(2.0f, true);

	ImGui::SameLine();
	if (ImGui::Button("Filters"))
	{
		ImGui::OpenPopup("##LogFilters");
	}

	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f * UiScale);
	ImGui::PushStyleColor(ImGuiCol_Text, LogStyle::Text);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, LogStyle::MenuBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, LogStyle::Border);
	ImGui::PushStyleColor(ImGuiCol_Header, LogStyle::Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, LogStyle::AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, LogStyle::AccentActive);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, LogStyle::WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, LogStyle::WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, LogStyle::WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_Button, LogStyle::WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LogStyle::WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, LogStyle::AccentActive);
	ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_Separator, LogStyle::Separator);
	ImGui::PushStyleColor(ImGuiCol_TextDisabled, LogStyle::TextMuted);
	if (ImGui::BeginPopup("##LogFilters"))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Style.FramePadding.x, 1.25f * UiScale));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Style.ItemSpacing.x, 0.0f));
		for (uint32_t Index = spdlog::level::level_enum::trace; Index < spdlog::level::level_enum::off; ++Index)
		{
			bool Enabled = (LogLevelFilter & (1u << Index)) != 0u;
			if (BlenderCheckbox(LogLevelConfigs[Index].Name, Enabled))
			{
				LogLevelFilter ^= 1u << Index;
			}
		}
		ImGui::PopStyleVar(2);
		ImGui::EndPopup();
	}
	ImGui::PopStyleColor(15);
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void LogConsolePanel::DrawLogs()
{
	const ImGuiStyle& Style = ImGui::GetStyle();
	const float UiScale = ImGui::GetFontSize() / 12.0f;
	ImGui::PushStyleColor(ImGuiCol_ChildBg, LogStyle::LogBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, LogStyle::Border);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f * UiScale, 4.0f * UiScale));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Style.ItemSpacing.x, 0.0f));
	if (ImGui::BeginChild(
		"##LogEntries",
		ImVec2(0.0f, 0.0f),
		ImGuiChildFlags_Borders,
		ImGuiWindowFlags_HorizontalScrollbar))
	{
		std::vector<const LogMessage*> VisibleMessages;
		VisibleMessages.reserve(LogMessages.size());
		for (const LogMessage& Message : LogMessages)
		{
			if (TextFilter.IsActive() && !TextFilter.PassFilter(Message.Text.c_str()))
			{
				continue;
			}

			if (!(LogLevelFilter & (1 << Message.Level)))
			{
				continue;
			}

			VisibleMessages.push_back(&Message);
		}

		bool ClearRequested = false;
		auto IsMessageSelected = [this](int32_t MessageID)
		{
			return std::find(SelectedMessageIDs.begin(), SelectedMessageIDs.end(), MessageID) != SelectedMessageIDs.end();
		};
		auto SelectSingle = [this](int32_t MessageID)
		{
			SelectedMessageIDs.assign(1, MessageID);
			SelectionAnchorID = MessageID;
		};
		auto SelectRange = [&](int32_t StartID, int32_t EndID)
		{
			int32_t StartIndex = -1;
			int32_t EndIndex = -1;
			for (size_t Index = 0; Index < VisibleMessages.size(); ++Index)
			{
				if (VisibleMessages[Index]->ID == StartID)
				{
					StartIndex = static_cast<int32_t>(Index);
				}
				if (VisibleMessages[Index]->ID == EndID)
				{
					EndIndex = static_cast<int32_t>(Index);
				}
			}
			if (StartIndex < 0 || EndIndex < 0)
			{
				SelectSingle(EndID);
				return;
			}
			SelectedMessageIDs.clear();
			const int32_t First = std::min(StartIndex, EndIndex);
			const int32_t Last = std::max(StartIndex, EndIndex);
			for (int32_t Index = First; Index <= Last; ++Index)
			{
				SelectedMessageIDs.push_back(VisibleMessages[Index]->ID);
			}
		};

		const float RowWidth = std::max(1.0f, ImGui::GetContentRegionAvail().x);
		ImGui::PushStyleColor(ImGuiCol_Header, LogStyle::Accent);
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, LogStyle::WidgetDark);
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, LogStyle::Accent);
		for (const LogMessage* Message : VisibleMessages)
		{
			const int32_t MessageID = Message->ID;
			const bool IsSelected = IsMessageSelected(MessageID);
			ImGui::PushID(MessageID);
			if (IsSelected)
			{
				ImGui::PushStyleColor(ImGuiCol_HeaderHovered, LogStyle::Accent);
			}
			IMGUI_SCOPED_COLOR(ImGuiCol_Text, LogLevelConfigs[Message->Level].TextColor);
			const bool Pressed = ImGui::Selectable(
				Message->Text.c_str(),
				IsSelected,
				ImGuiSelectableFlags_NoPadWithHalfSpacing,
				ImVec2(RowWidth, 0.0f));
			if (IsSelected)
			{
				ImGui::PopStyleColor();
			}

			if (Pressed)
			{
				if (ImGui::GetIO().KeyCtrl)
				{
					const auto It = std::find(SelectedMessageIDs.begin(), SelectedMessageIDs.end(), MessageID);
					if (It != SelectedMessageIDs.end())
					{
						SelectedMessageIDs.erase(It);
					}
					else
					{
						SelectedMessageIDs.push_back(MessageID);
					}
					SelectionAnchorID = MessageID;
				}
				else if (ImGui::GetIO().KeyShift && SelectionAnchorID != -1)
				{
					SelectRange(SelectionAnchorID, MessageID);
				}
				else
				{
					SelectSingle(MessageID);
				}
			}

			if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && !IsSelected)
			{
				SelectSingle(MessageID);
			}
			if (ImGui::BeginPopupContextItem("##LogItemContext"))
			{
				if (ImGui::MenuItem("Copy", "Ctrl+C", false, !SelectedMessageIDs.empty()))
				{
					CopySelectedMessages();
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Clear"))
				{
					ClearRequested = true;
				}
				ImGui::EndPopup();
			}
			ImGui::PopID();
		}
		ImGui::PopStyleColor(3);

		if (ImGui::BeginPopupContextWindow(
			"##LogWindowContext",
			ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		{
			if (ImGui::MenuItem("Copy", "Ctrl+C", false, !SelectedMessageIDs.empty()))
			{
				CopySelectedMessages();
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Clear"))
			{
				ClearRequested = true;
			}
			ImGui::EndPopup();
		}

		if (!ImGui::GetIO().WantTextInput &&
			ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
			ImGui::GetIO().KeyCtrl &&
			ImGui::IsKeyPressed(ImGuiKey_C))
		{
			CopySelectedMessages();
		}

		if (ClearRequested)
		{
			ClearLogs();
		}
	}
	ImGui::EndChild();
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor(2);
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

void LogConsolePanel::ClearSelection()
{
	SelectedMessageIDs.clear();
	SelectionAnchorID = -1;
}

void LogConsolePanel::CopySelectedMessages() const
{
	string CopyText;
	for (const LogMessage& Message : LogMessages)
	{
		if (std::find(SelectedMessageIDs.begin(), SelectedMessageIDs.end(), Message.ID) == SelectedMessageIDs.end())
		{
			continue;
		}

		if (!CopyText.empty())
		{
			CopyText.push_back('\n');
		}
		CopyText += Message.Text;
	}

	if (!CopyText.empty())
	{
		ImGui::SetClipboardText(CopyText.c_str());
	}
}

void LogConsolePanel::ClearLogs()
{
	std::lock_guard Locker(LogLock);
	PendingMessages.clear();
	LogMessages.clear();
	ClearSelection();
}

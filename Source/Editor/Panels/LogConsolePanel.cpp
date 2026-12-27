#include "Editor/Panels/LogConsolePanel.h"
#include "Editor/ImGuiDrawing.h"
#include "Editor/ImGuiUIStyle.h"
#include "Editor/Icons/Icons.h"

#include <algorithm>

namespace
{
	/// Keeps the console bounded when logging outpaces the UI thread.
	constexpr size_t MaxLogMessages = 10000u;

	const ImGuiUIStyle& UIStyle()
	{
		return ImGuiUIStyle::Get();
	}

	bool BlenderCheckbox(const char* Label, bool& Value)
	{
		const ImGuiUIStyle& UiStyle = UIStyle();
		const ImGuiUIPalette& Palette = UiStyle.Palette;
		const float FrameHeight = ImGui::GetFrameHeight();
		const float BoxSize = ImGui::GetFontSize() * UiStyle.Checkbox.BoxSizeScale;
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
		const bool Held = ImGui::IsItemActive();
		const ImU32 BoxColor = ImGui::GetColorU32(
			Held
				? (Value ? Palette.AccentActive : Palette.WidgetDark)
				: (Hovered
					? (Value ? Palette.AccentHovered : Palette.WidgetHovered)
					: (Value ? Palette.Accent : Palette.WidgetBackground)));
		DrawList.FillRect(BoxMin, BoxMax, BoxColor, UiStyle.Checkbox.Rounding);
		DrawList.StrokeRect(BoxMin, BoxMax, ImGui::GetColorU32(Palette.WidgetDark), UiStyle.Checkbox.Rounding);

		if (Value)
		{
			ImFont* Font = ImGui::GetFont();
			const float CheckSize = BoxSize * UiStyle.Checkbox.CheckScale;
			const ImVec2 CheckTextSize = Font->CalcTextSizeA(CheckSize, FLT_MAX, 0.0f, ICON_BLENDER_CHECKMARK);
			DrawList.DrawText(
				Font,
				CheckSize,
				ImVec2(BoxMin.x + (BoxSize - CheckTextSize.x) * 0.5f, BoxMin.y + (BoxSize - CheckTextSize.y) * 0.5f),
				ImGui::GetColorU32(Palette.White),
				ICON_BLENDER_CHECKMARK);
		}

		const ImVec4 UncheckedLabelColor(0.6f, 0.6f, 0.6f, 1.0f);
		DrawList.DrawText(
			ImVec2(Start.x + BoxSize + LabelSpacing, Start.y + (FrameHeight - LabelSize.y) * 0.5f),
			ImGui::GetColorU32(Value ? Palette.White : UncheckedLabelColor),
			Label);
		return Pressed;
	}
}

LogConsolePanel::LogMessage::LogMessage(const spdlog::details::log_msg& Message, int32_t MessageID)
	: Level(Message.level)
	, Category(Message.logger_name.data(), Message.logger_name.size())
	, Text(Message.payload.data(), Message.payload.size())
	, Time(Message.time)
	, ID(MessageID)
{
}

LogConsolePanel::LogConsolePanel()
	: ImGuiPanel("Output Log", ICON_LOG_CONSOLE, nullptr, 0, "log")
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
	const float UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
	const float TopGapAdjustment = std::max(
		0.0f,
		ImGui::GetStyle().ItemSpacing.y + UIStyle().AssetBrowser.PathBorderThickness - ImGui::GetStyle().WindowPadding.y - 1.0f);
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + TopGapAdjustment);
	const float FiltersWidth = ImGui::CalcTextSize(ICON_FILTER " Filters " ICON_ASSET_VIEW_OPTIONS).x + Style.FramePadding.x * 2.0f;
	const float SearchLeftInset = UIStyle().Log.WindowPaddingXScale * UiScale;
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + SearchLeftInset);
	const float FullSearchWidth = std::max(
		ImGui::GetFontSize() * UIStyle().Log.SearchMinWidthScale,
		ImGui::GetContentRegionAvail().x - FiltersWidth - Style.ItemSpacing.x);
	const float SearchWidth = std::max(
		ImGui::GetFontSize() * UIStyle().Log.SearchMinWidthScale,
		FullSearchWidth * 0.5f);
	const float SearchHeight = std::max(UIStyle().AssetBrowser.ViewControlButtonSize, UIStyle().AssetBrowser.TextBarHeight) * UiScale;

	if (ImGui::SearchInputWithIcon(
		"###LogFilter",
		"Search Log",
		ICON_LOG_SEARCH,
		TextFilter.InputBuf,
		static_cast<int>(sizeof(TextFilter.InputBuf)),
		SearchWidth))
	{
		TextFilter.Build();
	}

	ImGui::SameLine();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.0f, (SearchHeight - ImGui::GetFrameHeight()) * 0.5f));
	ImGui::PushStyleColor(ImGuiCol_Button, UIStyle().Palette.TableHeader);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UIStyle().Palette.WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, UIStyle().Palette.WidgetDark);
	if (ImGui::Button(ICON_FILTER " Filters " ICON_ASSET_VIEW_OPTIONS))
	{
		ImGui::OpenPopup("##LogFilters");
	}
	ImGui::PopStyleColor(3);

	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, UIStyle().Log.PopupRoundingScale * UiScale);
	ImGui::PushStyleColor(ImGuiCol_Text, UIStyle().Palette.Text);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, UIStyle().Palette.MenuBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, UIStyle().Palette.Border);
	ImGui::PushStyleColor(ImGuiCol_Header, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UIStyle().Palette.AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, UIStyle().Palette.AccentActive);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, UIStyle().Palette.WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, UIStyle().Palette.WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, UIStyle().Palette.WidgetDark);
	ImGui::PushStyleColor(ImGuiCol_Button, UIStyle().Palette.WidgetBackground);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UIStyle().Palette.WidgetHovered);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, UIStyle().Palette.AccentActive);
	ImGui::PushStyleColor(ImGuiCol_CheckMark, UIStyle().Palette.White);
	ImGui::PushStyleColor(ImGuiCol_Separator, UIStyle().Palette.Separator);
	ImGui::PushStyleColor(ImGuiCol_TextDisabled, UIStyle().Palette.TextMuted);
	if (ImGui::BeginPopup("##LogFilters"))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Style.FramePadding.x, UIStyle().Log.FilterFramePaddingYScale * UiScale));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Style.ItemSpacing.x, UIStyle().Log.ItemSpacingYScale));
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
}

void LogConsolePanel::DrawLogs()
{
	const ImGuiStyle& Style = ImGui::GetStyle();
	const float UiScale = ImGui::GetFontSize() / UIStyle().UiScaleReferenceFontSize;
	ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, ImGui::GetStyle().ScrollbarSize * UIStyle().AssetBrowser.ScrollbarWidthFactor);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, UIStyle().Palette.ScrollbarBackground);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, UIStyle().Palette.Accent);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, UIStyle().Palette.AccentHovered);
	ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, UIStyle().Palette.AccentActive);
	ImGui::PushStyleColor(ImGuiCol_ChildBg, UIStyle().Palette.FieldBackground);
	ImGui::PushStyleColor(ImGuiCol_Border, UIStyle().Palette.Border);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, UIStyle().Palette.FieldBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, UIStyle().Palette.FieldBackground);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, UIStyle().Palette.FieldBackground);
	ImGui::PushStyleColor(ImGuiCol_Text, UIStyle().Palette.Text);
	ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, UIStyle().Palette.Accent);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(UIStyle().Log.WindowPaddingXScale * UiScale, UIStyle().Log.WindowPaddingYScale * UiScale));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Style.ItemSpacing.x, UIStyle().Log.ItemSpacingYScale));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
	if (ImGui::BeginChild(
		"##LogEntries",
		ImVec2(0.0f, 0.0f),
		ImGuiChildFlags_None,
		ImGuiWindowFlags_None))
	{
		std::string VisibleText;
		for (const LogMessage& Message : LogMessages)
		{
			if (!(LogLevelFilter & (1u << Message.Level)))
			{
				continue;
			}

			const char* LevelName = "Log";
			if (Message.Level >= 0 && static_cast<size_t>(Message.Level) < LogLevelConfigs.size() && LogLevelConfigs[Message.Level].Name)
			{
				LevelName = LogLevelConfigs[Message.Level].Name;
			}

			std::string Line = Message.Category;
			if (!Line.empty())
			{
				Line += ": ";
			}
			Line += LevelName;
			Line += ": ";
			Line += Message.Text;

			if (TextFilter.IsActive() && !TextFilter.PassFilter(Line.c_str()))
			{
				continue;
			}

			VisibleText += Line;
			VisibleText.push_back('\n');
		}
		VisibleText.push_back('\0');

		/// Align the visible first glyph with the search field's left border (the text control adds
		/// its own frame padding inside the widget).
		const float TextLeftInset = std::max(0.0f, UIStyle().Log.WindowPaddingXScale * UiScale - Style.FramePadding.x);
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + TextLeftInset);

		/// One read-only editor provides continuous drag selection, Shift/Ctrl shortcuts and copying
		/// across wrapped lines, while each line still carries its logger Category and verbosity.
		ImGui::InputTextMultiline(
			"##LogText",
			VisibleText.data(),
			VisibleText.size(),
			ImVec2(-1.0f, -1.0f),
			ImGuiInputTextFlags_ReadOnly | ImGuiInputTextFlags_WordWrap);

		/// Follow the newest line unless the user is holding a text selection. After the selection
		/// is cleared (or the editor loses focus), following resumes on the same frame.
		const ImGuiID LogTextID = ImGui::GetItemID();
		ImGuiInputTextState* LogTextState = ImGui::GetInputTextState(LogTextID);
		const bool HasLogSelection = LogTextState && ImGui::GetActiveID() == LogTextID && LogTextState->HasSelection();
		if (!HasLogSelection)
		{
			ImGuiWindow* LogTextView = nullptr;
			ImGuiWindow* ParentWindow = ImGui::GetCurrentWindow();
			ImGuiContext& Context = *ImGui::GetCurrentContext();
			for (ImGuiWindow* Window : Context.Windows)
			{
				if (Window->ParentWindow == ParentWindow && Window->ChildId == LogTextID)
				{
					LogTextView = Window;
					break;
				}
			}
			if (LogTextView)
			{
				ImGui::SetScrollY(LogTextView, LogTextView->ScrollMax.y);
			}
		}
	}
	ImGui::EndChild();
	ImGui::PopStyleVar(5);
	ImGui::PopStyleColor(11);
}
void LogConsolePanel::OnDraw()
{
	DrainLogs();
	DrawHeader();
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

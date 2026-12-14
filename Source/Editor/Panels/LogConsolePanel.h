#pragma once

#include "Editor/ImGuiPanel.h"
#include "Core/SpdLogging.h"

#include <chrono>
#include <mutex>

class LogConsolePanel : public ImGuiPanel, public SpdLogging::LogRedirector
{
public:
	LogConsolePanel();

	/// Called on whichever thread emits a log message; the message is queued until OnDraw drains it.
	void Log(const spdlog::details::log_msg& Message) override final;
protected:
	void OnDraw() override final;
private:
	struct LogMessage
	{
		LogMessage(const spdlog::details::log_msg& Message, int32_t MessageID);

		spdlog::level::level_enum Level;
		std::string Text;
		std::chrono::system_clock::time_point Time;
		int32_t ID;
	};

	void DrawHeader();
	void DrawLogs();
	void DrainLogs();
	void ClearLogs();

	struct LogLevelConfig
	{
		const char* Icon = nullptr;
		Math::Color TextColor = Math::Color::White;
	};

	uint32_t m_LogLevelFilter = 0u;
	std::vector<LogLevelConfig> m_LogLevelConfigs;
	std::mutex m_LogLock;
	std::vector<LogMessage> m_PendingMessages;
	std::vector<LogMessage> m_LogMessages;
	int32_t m_NextMessageID = 0;
	ImGuiTextFilter m_TextFilter;
};

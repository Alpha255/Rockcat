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

	uint32_t LogLevelFilter = 0u;
	std::vector<LogLevelConfig> LogLevelConfigs;
	std::mutex LogLock;
	std::vector<LogMessage> PendingMessages;
	std::vector<LogMessage> LogMessages;
	int32_t NextMessageID = 0;
	ImGuiTextFilter TextFilter;
};

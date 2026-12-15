#include "Application/Application.h"
#include "Core/Spdlogging.h"
#include "Profile/CpuTimer.h"
#include "Async/TaskExecutorManager.h"
#include "Asset/AssetDatabase.h"
#include "Application/ApplicationSettings.h"
#include "Application/PlatformMisc.h"

namespace
{
	Application::FApplicationFactory GApplicationFactory = nullptr;
}

void Application::Loop()
{
	Initialize();

	while (!IsQuit())
	{
		PumpMessages();

		if (!IsActive())
		{
			continue;
		}

		Tick(m_Timer->GetElapsedSeconds());
		Render();
	}

	Finalize();
}

void Application::Initialize()
{
	LOG_INFO(LogDefault, "Use spdlog @{}", SPDLOG_VERSION);

	TFTaskExecutorManager::Get().Initialize();

	// Initialize Renderbackend

	AssetDatabase::Get().Initialize();

	auto Settings = ApplicationSettings::Load("ApplicationSettings.json");
	m_MainWindow = MakeWindow(Settings->WindowWidth, Settings->WindowHeight, Settings->WindowMode, nullptr);

	m_Timer->Start();
}

void Application::Finalize()
{
	AssetDatabase::Get().Finalize();
	TFTaskExecutorManager::Get().Finalize();
	// Finalize Renderbackend
	// Finalize AssetRegistry
}

void Application::Tick(float ElapsedSeconds)
{
	AssetDatabase::Get().Tick();

#if WITH_EDITOR
	//m_Editor->Tick(ElapsedSeconds);
#else
	//m_GameInstance->Tick(ElapsedSeconds);
#endif
}

void Application::Render()
{
}

void Application::AddMessageHandler(MessageHandler* Handler)
{
	if (Handler &&
		std::find(m_MessageHandlers.begin(), m_MessageHandlers.end(), Handler) == m_MessageHandlers.end())
	{
		m_MessageHandlers.push_back(Handler);
	}
}

void Application::RemoveMessageHandler(MessageHandler* Handler)
{
	if (Handler)
	{
		auto It = std::find(m_MessageHandlers.begin(), m_MessageHandlers.end(), Handler);
		if (It != m_MessageHandlers.end())
		{
			m_MessageHandlers.erase(It);
		}
	}
}

void Application::DispatchKeyUpMessage(const KeyEvent& Event, const KeyModifiers& Modifiers)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&Event, &Modifiers, this](auto Handler) {
		if (Handler)
		{
			Handler->OnKeyUp(Event, Modifiers);
		}
	});
}

void Application::DispatchKeyDownMessage(const KeyEvent& Event, const KeyModifiers& Modifiers)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&Event, &Modifiers, this](auto Handler) {
		if (Handler)
		{
			Handler->OnKeyDown(Event, Modifiers);
		}
	});
}

void Application::DispatchKeyCharMessage(const char Character)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&Character](auto Handler) {
		if (Handler)
		{
			Handler->OnKeyChar(Character);
		}
	});
}

void Application::DispatchMouseButtonUpMessage(const EMouseButton Button)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&Button](auto Handler) {
		if (Handler)
		{
			Handler->OnMouseButtonUp(Button);
		}
	});
}

void Application::DispatchMouseButtonDownMessage(const EMouseButton Button, const Math::Vector2& CursorPos)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&Button, &CursorPos](auto Handler) {
		if (Handler)
		{
			Handler->OnMouseButtonDown(Button, CursorPos);
		}
	});
}

void Application::DispatchMouseButtonDoubleClickMessage(const EMouseButton Button, const Math::Vector2& CursorPos)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&Button, &CursorPos](auto Handler) {
		if (Handler)
		{
			Handler->OnMouseButtonDoubleClick(Button, CursorPos);
		}
	});
}

void Application::DispatchMouseMoveMessage(const Math::Vector2& CursorPos)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&CursorPos](auto Handler) {
		if (Handler)
		{
			Handler->OnMouseMove(CursorPos);
		}
	});
}

void Application::DispatchMouseWheelMessage(float WheelDelta, const Math::Vector2& CursorPos)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&WheelDelta, &CursorPos](auto Handler) {
		if (Handler)
		{
			Handler->OnMouseWheel(WheelDelta, CursorPos);
		}
	});
}

void Application::DispatchMainWindowResizedMessage(uint32_t Width, uint32_t Height)
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [&Width, &Height](auto Handler) {
		if (Handler)
		{
			Handler->OnMainWindowResized(Width, Height);
		}
	});
}

void Application::DispatchAppActiveMessage()
{
	m_Timer->Start();

	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [](auto Handler) {
		if (Handler)
		{
			Handler->OnAppActive();
		}
	});
}

void Application::DispatchAppInactiveMessage()
{
	m_Timer->Pause();

	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [](auto Handler) {
		if (Handler)
		{
			Handler->OnAppInactive();
		}
	});
}

void Application::DispatchAppQuitMessage()
{
	std::for_each(m_MessageHandlers.begin(), m_MessageHandlers.end(), [](auto Handler) {
		if (Handler)
		{
			Handler->OnAppQuit();
		}
	});
}

#if PLATFORM_WINDOWS
	#include "Application/Windows/WindowsApplication.h"
#elif PLATFORM_LINUX
	#include "Application/Linux/LinuxApplication.h"
#else
	#error "Unknown Platform"
#endif

static std::unique_ptr<Application> CreateApplication()
{
	if (GApplicationFactory)
	{
		return GApplicationFactory();
	}

#if PLATFORM_WINDOWS
	return std::make_unique<WindowsApplication>();
#elif PLATFORM_LINUX
	return std::make_unique<LinuxApplication>();
#else
	#error "Unknown Platform"
#endif
}

Application& Application::Get()
{
	static std::unique_ptr<Application> GApplication;
	if (!GApplication)
	{
		GApplication = std::move(CreateApplication());
	}

	return *GApplication;
}

bool Application::RegisterApplication(FApplicationFactory Factory)
{
	if (!Factory)
	{
		return false;
	}

	GApplicationFactory = Factory;
	return true;
}

Application::Application()
{
	m_Handle = PlatformMisc::GetApplicationHandle();
	m_Timer = std::make_shared<CpuTimer>(1.0f, false);
}

string Application::GetSystemErrorMessage(uint32_t ErrorCode)
{
	return PlatformMisc::GetSystemErrorMessage(ErrorCode);
}

std::filesystem::path Application::GetExecutablePath()
{
	return PlatformMisc::GetExecutablePath();
}

std::filesystem::path Application::GetWorkingDirectory()
{
	return PlatformMisc::GetWorkingDirectory();
}

void Application::SetWorkingDirectory(const std::filesystem::path& Directory)
{
	PlatformMisc::SetWorkingDirectory(Directory);
}

void Application::Sleep(uint32_t Seconds)
{
	PlatformMisc::Sleep(Seconds);
}

string Application::GetEnvironmentVariable(const char* Name)
{
	return PlatformMisc::GetEnvironmentVariable(Name);
}

void Application::SetEnvironmentVariable(const char* Name, const char* Value)
{
	PlatformMisc::SetEnvironmentVariable(Name, Value);
}

string Application::GetCommandline()
{
	return PlatformMisc::GetCommandline();
}

void Application::ExecuteProcess(const char* Commandline, bool WaitDone)
{
	return PlatformMisc::ExecuteProcess(Commandline, WaitDone);
}

uint32_t Application::GetNumHardwareConcurrencyThreads(bool UseHyperThreading)
{
	return PlatformMisc::GetNumHardwareConcurrencyThreads(UseHyperThreading);
}

void Application::SetThreadPriority(std::thread::id ThreadID, ETFTaskPriority Priority)
{
	return PlatformMisc::SetThreadPriority(ThreadID, Priority);
}

Application::~Application() = default; // Fix compile error C2027 (unique_ptr)

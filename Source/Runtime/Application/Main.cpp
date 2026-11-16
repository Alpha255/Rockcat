#include "Application/Application.h"

#if PLATFORM_WINDOWS

#include <Windows.h>

int32_t WINAPI WinMain(_In_ HINSTANCE /*hInstance*/, _In_opt_ HINSTANCE /*hPrevInstance*/, _In_ LPSTR /*Commandline*/, _In_ int32_t /*ShowCmd*/)
{
	Application::Get().Loop();

	return 0;
}

#elif PLATFORM_LINUX

/// The Linux counterpart of the WinMain above, and deliberately identical to it - which means it
/// does not drive the application yet. Neither entry point creates a window or calls
/// Application::Loop() so far; that is the next step, and it has to happen on both platforms
/// together so the two do not drift apart again.
///
/// argv is not parsed here because the platform layer reads the command line through PlatformMisc,
/// which is where the Windows side gets it from as well.
int main(int /*argc*/, char** /*argv*/)
{
	return 0;
}

#else
	#error Unknown platform
#endif

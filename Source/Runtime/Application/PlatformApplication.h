#pragma once

#include "Core/Definitions.h"

#if PLATFORM_WINDOWS
	#include "Application/Windows/WindowsApplication.h"
	using PlatformApplication = WindowsApplication;
#elif PLATFORM_LINUX
	#include "Application/Linux/LinuxApplication.h"
	using PlatformApplication = LinuxApplication;
#else
	#error Unknown platform
#endif

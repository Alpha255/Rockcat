#include "Profile/Stats.h"

StatEvent::StatEvent(const char* Name, EEventFlags Flags)
	: EventName(Name)
	, Flags(Flags)
{
}

void StatEvent::Start()
{
	if (EnumHasAnyFlags(Flags, EEventFlags::Cpu))
	{
		CpuTime.Time = 0.0f; // TODO: Get CPU time
		if (!CpuTimerPtr)
		{
			CpuTimerPtr = std::make_unique<CpuTimer>();
		}
		else
		{
			CpuTimerPtr->Start();
		}
	}
	if (EnumHasAnyFlags(Flags, EEventFlags::Gpu))
	{
		GpuTime.Time = 0.0f; // TODO: Get GPU time
	}
}

void StatEvent::Stop()
{
	if (EnumHasAnyFlags(Flags, EEventFlags::Cpu))
	{
		CpuTimerPtr->Pause();
	}
}

void StatEvent::SetFlags(EEventFlags InFlags)
{ 
	this->Flags = this->Flags | InFlags;
}

void Stats::OnFrameBegin(bool Active)
{
	if (!FrameCpuTimer)
	{
		FrameCpuTimer = std::make_unique<CpuTimer>();
	}

	if (Active)
	{
		FrameCpuTimer->Start();
	}
	else
	{
		FrameCpuTimer->Pause();
	}
}

void Stats::OnFrameEnd()
{
	CalculateFrameTime();

	NumPrimitives.store(0u, std::memory_order_relaxed);
	NumDraw.store(0u, std::memory_order_relaxed);
}

void Stats::CalculateFrameTime()
{
	if (!FrameCpuTimer->IsPaused())
	{
		FrameTime = FrameCpuTimer->GetElapsedSeconds();
		FPS = 1.0f / FrameTime;

		AccumFrameTime += FrameTime;
		AccumFPS += FPS;

		++AccumFrameNum;
		++NumFrame;

		if (AccumFrameTime > 1.0f)
		{
			AverageFrameTime = AccumFrameTime / AccumFrameNum;
			AverageFPS = AccumFPS / AccumFrameNum;

			AccumFrameTime = 0.0f;
			AccumFPS = 0.0f;
			AccumFrameNum = 0u;
		}
	}
}

//Profiler::ScopedEvent Profiler::ScopeEvent(const char* Name, EEventFlags Flags)
//{
//	auto It = Events.find(Name);
//	if (It == Events.end())
//	{
//		auto NewEvent = std::make_shared<Event>(Name, Flags);
//		It = Events.insert(std::make_pair(std::string_view(NewEvent->GetName()), NewEvent)).first;
//	}
//	else
//	{
//		It->second->SetFlags(Flags);
//	}
//
//	return ScopedEvent(*It->second);
//}

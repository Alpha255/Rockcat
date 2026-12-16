#pragma once

#include "Core/Tickable.h"
#include "Core/Singleton.h"
#include "Profile/CpuTimer.h"

class StatEvent
{
public:
	enum class EEventFlags
	{
		None,
		Cpu = 1 << 0,
		Gpu = 1 << 1,
		All = Cpu | Gpu
	};

	StatEvent(const char* Name, EEventFlags Flags);

	const char* GetName() { return EventName.data(); }

	float GetCpuTime() const { return CpuTime.Time; }
	float GetAverageCpuTime() const { return CpuTime.AverageTime; }

	float GetGpuTime() const { return GpuTime.Time; }
	float GetAverageGpuTime() const { return GpuTime.AverageTime; }

	void SetFlags(EEventFlags Flags);

	void Start();
	void Stop();
protected:
private:
	struct EventTime
	{
		float Time = 0.0f;
		float AverageTime = 0.0f;
		float TotalTime = 0.0f;
	};

	std::string_view EventName;
	EventTime CpuTime;
	EventTime GpuTime;
	EEventFlags Flags;

	std::unique_ptr<CpuTimer> CpuTimerPtr;
};

//class ScopedEvent
//{
//public:
//	ScopedEvent(Event& InEvent)
//		: Event(InEvent)
//	{
//	}
//
//	~ScopedEvent()
//	{
//		Event.Stop();
//	}
//private:
//	Event& Event;
//};

class Stats : public Singleton<Stats>
{
public:
	void OnFrameBegin(bool Active);
	void OnFrameEnd();

	inline bool IsEnabled() const { return Enabled; }
	inline void SetEnable(bool Enable) { Enabled = Enable; }

	inline float GetFrameTime() const { return FrameTime; }
	inline float GetAverageFrameTime() const { return AverageFrameTime; }

	inline float GetFPS() const { return FPS; }
	inline float GetAverageFPS() const { return AverageFPS; }

	inline uint64_t GetNumFrame() const { return NumFrame; }

	inline uint32_t GetNumPrimitives() const { return NumPrimitives.load(std::memory_order_relaxed); }
	inline uint32_t GetNumDraws() const { return NumDraw.load(std::memory_order_relaxed); }

	inline void DrawPrimitves(uint32_t InNumPrimitives, uint32_t NumDraws)
	{
		this->NumPrimitives.fetch_add(InNumPrimitives, std::memory_order_relaxed);
		NumDraw.fetch_add(NumDraws, std::memory_order_relaxed);
	}
protected:
private:
	void CalculateFrameTime();

	std::unordered_map<std::string_view, std::unique_ptr<StatEvent>> Events;
	bool Enabled = true;

	float FrameTime = 0.0f;
	float AverageFrameTime = 0.0f;

	float FPS = 0.0f;
	float AccumFPS = 0.0f;
	float AverageFPS = 0.0f;

	float AccumFrameTime = 0.0f;
	uint32_t AccumFrameNum = 1u;

	uint64_t NumFrame = 0u;

	std::atomic<uint32_t> NumPrimitives = 0u;
	std::atomic<uint32_t> NumDraw = 0u;

	std::unique_ptr<CpuTimer> FrameCpuTimer;
};

ENUM_FLAG_OPERATORS(StatEvent::EEventFlags)

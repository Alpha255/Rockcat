#pragma once

#include "Core/Definitions.h"

class CpuTimer
{
public:
	CpuTimer(float Speed = 1.0f, bool Start = true)
		: Speed(Speed)
		, TimerState(Start ? EState::Tick : EState::Paused)
	{
		assert(Speed > 0.0f);
		LastTime = std::chrono::high_resolution_clock::now();
	}

	inline float GetElapsedMilliseconds()
	{
		if (!IsPaused())
		{
			auto CurrentTime = std::chrono::high_resolution_clock::now();
			auto Elapsed = std::chrono::duration_cast<Milliseconds>(CurrentTime - LastTime).count();
			//LastTime = CurrentTime;
			return Elapsed * Speed;
		}

		return 0.0;
	}

	inline float GetElapsedSeconds()
	{
		if (!IsPaused())
		{
			auto CurrentTime = std::chrono::high_resolution_clock::now();
			auto Elapsed = std::chrono::duration_cast<Seconds>(CurrentTime - LastTime).count();
			//LastTime = CurrentTime;
			return Elapsed * Speed;
		}

		return 0.0;
	}

	inline void Start()
	{
		if (IsPaused())
		{
			auto CurrentTime = std::chrono::high_resolution_clock::now();
			PausedTime = std::chrono::duration_cast<Seconds>(CurrentTime - LastTime).count();

			LastTime = std::chrono::high_resolution_clock::now();
			TimerState = EState::Tick;
		}
	}
	
	inline void Pause()
	{
		if (!IsPaused())
		{
			TimerState = EState::Paused;
			LastTime = std::chrono::high_resolution_clock::now();
		}
	}

	inline bool IsPaused() const { return TimerState == EState::Paused; }

	inline float GetPausedTime() const { return PausedTime; }

	using Seconds = std::chrono::duration<float, std::ratio<1, 1>>;
	using Milliseconds = std::chrono::duration<float, std::milli>;
protected:
	enum class EState
	{
		Tick,
		Paused
	};
private:
	std::chrono::high_resolution_clock::time_point LastTime;
	float Speed = 1.0f;
	float PausedTime = 0.0f;
	EState TimerState = EState::Tick;
};

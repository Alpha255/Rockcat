#pragma once

#include "Core/Singleton.h"

class ITickable
{
public:
	enum ETickType : uint8_t
	{
		Conditional,
		Always,
		Never
	};

	ITickable();

	virtual ~ITickable() = default;

	virtual void Tick(float ElapsedSeconds) = 0;

	virtual bool IsTickable() const { return true; }

	ETickType GetTickType() const { return TickType; }
	void SetTickType(ETickType InTickType) { this->TickType = InTickType; }
protected:
	ETickType TickType = ETickType::Always;
};

class TickManager : public Singleton<TickManager>
{
public:
	void AddTickableObject(ITickable* Tickable)
	{
		assert(Tickable);
		TickableObjets.emplace(Tickable);
	}

	void RemoveTickableObject(ITickable* Tickable)
	{
		assert(Tickable);
		TickableObjets.erase(Tickable);
	}

	void TickObjects(float ElapsedSeconds);

	void EnqueueAsyncTickableObject(ITickable*);
private:
	std::unordered_set<ITickable*> TickableObjets;
};


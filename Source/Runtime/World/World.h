#pragma once

#include "Core/Tickable.h"
#include "World/WorldSettings.h"

class World final : public NoneCopyable, public ITickable
{
public:
	World();
	~World();

	void Tick(float ElapsedSeconds) override final;

	const WorldSettings& GetWorldSettings() const { assert(Settings); return *Settings; }
private:
	std::shared_ptr<WorldSettings> Settings;
};
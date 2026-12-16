#include "Core/Definitions.h"

class GameInstance
{
public:
	GameInstance(const char* Name)
		: InstanceName(Name)
	{
	}

	inline std::string_view GetName() const { return InstanceName; }

	virtual void OnBeginPlay() {}

	virtual void Tick(float ElapsedSeconds) {}

	virtual void OnEndPlay() {}

	void OnAttachToViewport(class Viewport& Viewport);
private:
	std::string_view InstanceName;
};

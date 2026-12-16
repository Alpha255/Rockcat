#if 0
#include "Asset/RenderResource.h"
#include "Core/Singleton.h"

class FGlobalRenderResourceList : public Singleton<FGlobalRenderResourceList>
{
public:
	uint32_t Allocate(RenderResource* Resource)
	{
		std::lock_guard Locker(Lock);

		uint32_t Index = NONE_INDEX;
		if (FreeIndices.empty())
		{
			Index = static_cast<uint32_t>(Resources.size());
			Resources.push_back(Resource);
		}
		else
		{
			Index = FreeIndices.front();
			FreeIndices.pop();
			Resources[Index] = Resource;
		}

		return Index;
	}

	void Free(uint32_t Index)
	{
		std::lock_guard Locker(Lock);

		Resources[Index] = nullptr;
		FreeIndices.push(Index);
	}

	template<class Func>
	void ForEach(Func&& Function)
	{
		std::lock_guard Locker(Lock);

		std::for_each(Resources.begin(), Resources.end(), std::forward<Func>(Function));
	}
private:
	std::vector<RenderResource*> Resources;
	std::queue<uint32_t> FreeIndices;
	std::mutex Lock;
};

void RenderResource::CreateGlobalResources()
{
	FGlobalRenderResourceList::Get().ForEach([](RenderResource* Resource) {
		Resource->CreateRHI();
	});
}

void RenderResource::DestroyGlobalResources()
{
	FGlobalRenderResourceList::Get().ForEach([](RenderResource* Resource) {
		Resource->ReleaseRHI();
	});
}

void RenderResource::Initialize()
{
	if (Index == NONE_INDEX)
	{
		Index = FGlobalRenderResourceList::Get().Allocate(this);
	}
}
#endif

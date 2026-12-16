#if 0
#include "Rendering/RenderGraph/ResourceManager.h"
#include "Rendering/RHI/RHIDevice.h"

ResourceManager::ResourceManager(RHIDevice& Device)
	: Device(Device)
{
}

ResourceManager::~ResourceManager()
{
}

RDGResource& ResourceManager::GetOrAllocateResource(RDGResource::EType Type, const char* Name, RDGResource::EVisibility Visibility)
{
	auto It = Resources.find(Name);
	if (It != Resources.end())
	{
		assert(Type == It->second->GetType());
		It->second->SetVisibility(Visibility);
		return *It->second;
	}

	auto Resource = std::make_shared<RDGResource>(RDGResourceID(NextResourceID++), Type, Name, Visibility);
	Resources.insert(std::make_pair(std::string_view(Name), Resource));
	return *Resource;
}

void ResourceManager::ResolveResources()
{
	for (auto& [Name, Resource] : Resources)
	{
		Resource->CreateRHI(Device);
	}
}
#endif

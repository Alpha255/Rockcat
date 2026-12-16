#if 0
#include "Rendering/RenderGraph/RenderPass.h"
#include "Rendering/RenderGraph/RenderGraph.h"
#include "Rendering/RenderGraph/ResourceManager.h"

RenderPass::RenderPass(DAGNodeID ID, const char* Name, RenderGraph& Graph)
	: NodeID(ID)
	, PassName(Name)
	, Graph(Graph)
{
	assert(Name);
}

ResourceManager& RenderPass::GetResourceManager()
{
	return Graph.GetResourceManager();
}

const RenderSettings& RenderPass::GetRenderSettings() const
{
	return Graph.GetRenderSettings();
}

void RenderPass::AddField(RDGResourceID ID, RDGResource::EVisibility Visibility)
{
	for (auto& Field : Fields)
	{
		if (Field.ResourceID == ID)
		{
			Field.Visibility = Field.Visibility | Visibility;
			break;
		}
	}

	Fields.emplace_back(RenderPassField{ ID, Visibility });
}

std::vector<const RDGResource*> RenderPass::GetResources(RDGResource::EVisibility Visibility) const
{
	return std::vector<const RDGResource*>();
}

RDGResource& RenderPass::AddResource(RDGResource::EType Type, const char* Name, RDGResource::EVisibility Visibility)
{
	return GetResourceManager().GetOrAllocateResource(Type, Name, Visibility);
}
#endif

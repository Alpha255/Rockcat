#include "Rendering/RHI/RHIDevice.h"

RHIGraphicsPipeline* RHIDevice::GetOrCreateGraphicsPipeline(const RHIGraphicsPipelineDesc& Desc)
{
	size_t Hash = ComputeHash<RHIGraphicsPipelineDesc>(Desc);

	auto It = GraphicsPipelineCache.find(Hash);
	if (It == GraphicsPipelineCache.end())
	{
		auto Result = GraphicsPipelineCache.emplace(std::make_pair(Hash, CreateGraphicsPipeline(Desc)));
		if (Result.second)
		{
			return Result.first->second.get();
		}
		else
		{
			return nullptr;
		}
	}
	else
	{
		return It->second.get();
	}
}

RHIFrameBuffer* RHIDevice::GetOrCreateFrameBuffer(const RHIFrameBufferDesc& Desc)
{
	size_t Hash = ComputeHash<RHIFrameBufferDesc>(Desc);

	auto It = FrameBufferCache.find(Hash);
	if (It == FrameBufferCache.end())
	{
		auto Result = FrameBufferCache.emplace(std::make_pair(Hash, CreateFrameBuffer(Desc)));
		if (Result.second)
		{
			return Result.first->second.get();
		}
		else
		{
			return nullptr;
		}
	}
	else
	{
		return It->second.get();
	}
}

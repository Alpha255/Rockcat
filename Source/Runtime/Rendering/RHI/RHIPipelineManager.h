#pragma once

#include "RHI/RHIPipeline.h"

class RHIPipelineManager
{
public:
	RHIPipelineManager(class RHIDevice& Device)
		: Device(Device)
	{
	}

	const RHIGraphicsPipeline* GetGraphicsPipeline(const RHIGraphicsPipelineDesc& Desc);
	const RHIComputePipeline* GetComputePipeline(const RHIComputePipelineDesc& Desc);
protected:
	template<class TDescription, class TPipeline>
	struct RHIPipelineProxy
	{
		TDescription Desc;
		std::shared_ptr<TPipeline> Pipeline;
		std::shared_ptr<TPipeline> FallbackPipeline;

		RHIPipelineProxy(const TDescription& InDesc)
			: Desc(InDesc)
		{
		}
	};

	using RHIGraphicsPipelineProxy = RHIPipelineProxy<RHIGraphicsPipelineDesc, RHIGraphicsPipeline>;
	using RHIComputePipelineProxy = RHIPipelineProxy<RHIComputePipelineDesc, RHIComputePipeline>;

	void RegisterShaderPipelineMap(std::string_view ShaderFile, RHIGraphicsPipelineProxy* Proxy);
private:
	std::unordered_map<size_t, RHIGraphicsPipelineProxy> GraphicsPipelineProxies;
	std::unordered_map<size_t, RHIComputePipelineProxy> ComputePipelineProxies;

	class RHIDevice& Device;
};
#pragma once

#include "RHI/Vulkan/VulkanAsync.h"
#include "RHI/Vulkan/VulkanDescriptor.h"
#include "RHI/Vulkan/VulkanRenderPass.h"

class VulkanPipelineCache : public VkHwResource<vk::PipelineCache>
{
public:
	VulkanPipelineCache(const class VulkanDevice& Device);

	~VulkanPipelineCache() = default;

	void Load() {}
	void Save() {}
};

class VulkanPipeline : public VkHwResource<vk::Pipeline>
{
public:
	VulkanPipeline(const class VulkanDevice& Device);

	virtual ~VulkanPipeline() = default;
protected:
	std::shared_ptr<VulkanRenderPass> RenderPassPtr;
};

class VulkanGraphicsPipeline final : public VulkanPipeline, public RHIGraphicsPipeline
{
public:
	VulkanGraphicsPipeline(const class VulkanDevice& Device, vk::PipelineCache PipelineCache, const RHIGraphicsPipelineDesc& Desc);
};

class VulkanComputePipeline final : public VulkanPipeline, public RHIComputePipeline
{
public:
	VulkanComputePipeline(const class VulkanDevice& Device, vk::PipelineCache PipelineCache, const RHIComputePipelineDesc& Desc);
};

class VulkanRayTracingPipeline final : public VulkanPipeline
{
};

class VulkanPipelineState : public RHIPipelineState, public VkBaseDeviceResource
{
public:
	VulkanPipelineState(const class VulkanDevice& Device, const RHIGraphicsPipelineDesc& Desc);
	VulkanPipelineState(const class VulkanDevice& Device, const RHIComputePipelineDesc& Desc);

	vk::DescriptorSetLayout GetDescriptorSetLayout() const { return DescriptorSetLayout->GetNative(); }
	vk::PipelineLayout GetPipelineLayout() const { return PipelineLayout->GetNative(); }
private:
	inline bool SetDirty(bool InDirty) { this->Dirty = InDirty; return this->Dirty; }

	void CreateLayouts(const class VulkanDevice& InDevice, const RHIGraphicsPipelineDesc& Desc);
	void InitWriteDescriptorSets(const RHIGraphicsPipelineDesc& Desc);

	std::unique_ptr<VulkanDescriptorSetLayout> DescriptorSetLayout;
	std::unique_ptr<VulkanPipelineLayout> PipelineLayout;

	std::vector<vk::DescriptorImageInfo> ImageInfos;
	std::vector<vk::DescriptorBufferInfo> BufferInfos;
	std::vector<vk::WriteDescriptorSet> Writes;

	vk::DescriptorSet Set;

	bool Dirty = false;
};

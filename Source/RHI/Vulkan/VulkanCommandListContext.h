#pragma once

#include "RHI/Vulkan/VulkanCommandPool.h"
#include "RHI/Vulkan/VulkanDescriptor.h"
#include "Rendering/RHI/RHICommandListContext.h"

class VulkanCommandListContext : public RHICommandListContext
{
public:
	VulkanCommandListContext(const class VulkanDevice& Device, class VulkanQueue& Queue);

	void SubmitUploadCommandBuffer(RHICommandBuffer* UploadCommandBuffer) override final;

	VulkanDescriptorPool& AcquireDescriptorPool();
protected:
	void SubmitCommandBuffer(RHICommandBuffer* CommandBuffer) override final;
	RHICommandBufferPtr AllocateCommandBuffer(ERHICommandBufferLevel Level) override final
	{
		return Pool.AllocateCommandBuffer(Level);
	}
private:
	VulkanCommandPool Pool;
	std::vector<std::unique_ptr<VulkanDescriptorPool>> FulledDescriptorPools;
	std::unique_ptr<VulkanDescriptorPool> DescriptorPool;
	class VulkanQueue& Queue;
	const class VulkanDevice& Device;
};

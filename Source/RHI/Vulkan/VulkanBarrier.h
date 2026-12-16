#pragma once

#include "RHI/Vulkan/VulkanTypes.h"
#include "Rendering/RHI/RHIDevice.h"

class VulkanPipelineBarrier : public VkBaseDeviceResource
{
public:
	using VkBaseDeviceResource::VkBaseDeviceResource;

	VulkanPipelineBarrier& AddImageLayoutTransition(
		ERHIDeviceQueue SrcQueue, 
		ERHIDeviceQueue DstQueue, 
		vk::Image Image, 
		vk::ImageLayout SrcLayout, 
		vk::ImageLayout DstLayout, 
		const vk::ImageSubresourceRange& Subresource);

	void Submit(class VulkanCommandBuffer* CommandBuffer);
private:
	std::vector<vk::MemoryBarrier> MemoryBarriers;
	std::vector<vk::ImageMemoryBarrier> ImageMemoryBarriers;
	std::vector<vk::BufferMemoryBarrier> BufferMemoryBarriers;

	std::vector<vk::MemoryBarrier2> MemoryBarriers2;
	std::vector<vk::ImageMemoryBarrier2> ImageMemoryBarriers2;
	std::vector<vk::BufferMemoryBarrier2> BufferMemoryBarriers2;

	vk::PipelineStageFlags SrcPipelineStageFlags;
	vk::PipelineStageFlags DstPipelineStageFlags;

	bool UseBarrier2 = false;
};

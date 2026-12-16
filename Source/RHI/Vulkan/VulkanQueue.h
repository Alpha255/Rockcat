#pragma once

#include "RHI/Vulkan/VulkanTypes.h"
#include "Rendering/RHI/RHIDevice.h"

class VulkanQueue : public VkDeviceResource<vk::Queue>
{
public:
	VulkanQueue(const class VulkanDevice& Device, ERHIDeviceQueue QueueType, uint32_t QueueFamilyIndex);

	~VulkanQueue();

	const uint32_t GetFamilyIndex() const { return FamilyIndex; }
	const ERHIDeviceQueue GetType() const { return Type; }

	void Submit(class VulkanCommandBuffer* CommandBuffer, uint32_t NumSignalSemaphores, class VulkanSemaphore* SignalSemaphores) const;

	void WaitIdle() const;
protected:
private:
	ERHIDeviceQueue Type = ERHIDeviceQueue::Num;
	uint32_t FamilyIndex = ~0u;
};

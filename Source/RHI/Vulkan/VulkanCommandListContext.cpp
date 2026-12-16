#include "RHI/Vulkan/VulkanQueue.h"
#include "RHI/Vulkan/VulkanDevice.h"
#include "RHI/Vulkan/VulkanCommandBuffer.h"
#include "RHI/Vulkan/VulkanCommandListContext.h"

VulkanCommandListContext::VulkanCommandListContext(const VulkanDevice& Device, VulkanQueue& Queue)
	: Pool(Device, Queue.GetFamilyIndex())
	, DescriptorPool(new VulkanDescriptorPool(Device))
	, Queue(Queue)
	, Device(Device)
{
	GetGraphicsCommandBuffer();
}

void VulkanCommandListContext::SubmitCommandBuffer(RHICommandBuffer* CommandBuffer)
{
	if (!CommandBuffer)
	{
		return;
	}

	auto VulkanCommand = static_cast<VulkanCommandBuffer*>(CommandBuffer);
	assert(VulkanCommand->IsEnded());

	Queue.Submit(VulkanCommand, 0u, nullptr);
}

void VulkanCommandListContext::SubmitUploadCommandBuffer(RHICommandBuffer* UploadCommandBuffer)
{
	{
		std::lock_guard Locker(PrimaryCommandBufferList.Lock);

		auto CommandBuffer = UploadCommandBuffer ? UploadCommandBuffer : PrimaryCommandBufferList.Upload;
		if (CommandBuffer)
		{
			/// RHIUploadManager records its staging -> device copies here. Without this the upload
			/// command buffer is never ended nor submitted, so anything uploaded through it
			/// (textures, buffer initial data) would silently never reach the GPU.
			EndAndMarkSubmitted(CommandBuffer);

			Queue.Submit(static_cast<VulkanCommandBuffer*>(CommandBuffer), 0u, nullptr);

			/// Drop the cached handle so the next upload goes through GetCommandBuffer() again and
			/// gets recycled. Recording into a submitted command buffer is invalid.
			PrimaryCommandBufferList.Upload = nullptr;
		}
	}

	//{
	//	std::lock_guard Locker(SecondaryCommandBufferList.Lock);
	//	auto CommandBuffer = UploadCommandBuffer ? UploadCommandBuffer : SecondaryCommandBufferList.Upload;
	//	if (CommandBuffer)
	//	{
	//	}
	//}
}

VulkanDescriptorPool& VulkanCommandListContext::AcquireDescriptorPool()
{
	if (DescriptorPool->IsFull())
	{
		FulledDescriptorPools.emplace_back(std::move(DescriptorPool));
		DescriptorPool = std::make_unique<VulkanDescriptorPool>(Device);
	}

	return *DescriptorPool;
}

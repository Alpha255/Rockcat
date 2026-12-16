#if 0
#include "Colorful/Vulkan/VulkanQueue.h"
#include "Colorful/Vulkan/VulkanDevice.h"
#include "Colorful/Vulkan/VulkanSwapchain.h"

NAMESPACE_START(RHI)

VulkanQueue::VulkanQueue(VulkanDevice* Device, EQueueType QueueType, uint32_t QueueFamilyIndex)
	: VkHWObject(Device)
	, Type(QueueType)
	, QueueFamilyIndex(QueueFamilyIndex)
	, CompleteSemaphore(std::move(std::make_unique<VulkanSemaphore>(Device)))
{
	/// vkGetDeviceQueue must only be used to get queues that were created with the flags parameter of VkDeviceQueueCreateInfo set to zero. 
	/// To get queues that were created with a non-zero flags parameter use vkGetDeviceQueue2.

	/// All queues associated with a logical device are destroyed when vkDestroyDevice is called on that device

	/// queueIndex must be less than the value of VkDeviceQueueCreateInfo::queueCount for the queue family indicated by queueFamilyIndex when device was created
	assert(this->QueueFamilyIndex != ~0u);
	vkGetDeviceQueue(this->Device->Get(), this->QueueFamilyIndex, 0u, Reference());
}

std::shared_ptr<VulkanCommandBuffer> VulkanQueue::GetOrAllocateCommandBuffer(ECommandBufferLevel Level, bool AutoBegin, bool UseForTransfer)
{
	auto ThreadID = std::this_thread::get_id();
	auto CommandPool = CmdPools.second.end();

	{
		std::lock_guard<std::mutex> Scopedocker(CmdPools.first);

		CommandPool = std::find_if(CmdPools.second.begin(), CmdPools.second.end(), [ThreadID](const VkCommandBufferPool& Pool) {
			return ThreadID == Pool.first;
			});

		if (CommandPool == CmdPools.second.end())
		{
			CmdPools.second.emplace_back(std::make_pair(ThreadID, std::make_unique<VulkanCommandBufferPool>(
				Device,
				QueueFamilyIndex,
				Type,
				VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT
				)));

			CommandPool = --CmdPools.second.end();
		}
	}

	return CommandPool->second->GetOrAllocate(Level, AutoBegin, UseForTransfer);
}

void VulkanQueue::QueueSubmit(const std::vector<ICommandBufferSharedPtr>& CommandBuffers)
{
	std::lock_guard<std::mutex> ScopedLocker(CommandsTracker.Mutex);

	for (auto Command : CommandBuffers)
	{
		CommandsTracker.Queued.emplace_back(Command);
	}
}

void VulkanQueue::SubmitQueuedCommandBuffers()
{
	if (!CommandsTracker.Queued.empty())
	{
		Submit(CommandsTracker.Queued);

		CommandsTracker.Queued.clear();
	}
}

void VulkanQueue::Submit(const std::vector<ICommandBufferSharedPtr>& CommandBuffers)
{
	/// #TODO: Async submit

	assert(CommandBuffers.size() > 0u);

	std::vector<VkCommandBuffer> NativeCommands(CommandBuffers.size());
	std::vector<VulkanCommandBuffer*> VkCommands(CommandBuffers.size());

	for (uint32_t CommandIndex = 0u; CommandIndex < CommandBuffers.size(); ++CommandIndex)
	{
		auto VkCommand = std::static_pointer_cast<VulkanCommandBuffer>(CommandBuffers[CommandIndex]);
		assert(VkCommand && VkCommand->Pool()->QueueType() == Type);

		if (VkCommand->State() == VulkanCommandBuffer::EState::Recording)
		{
			VkCommand->End();
		}

		VkCommands[CommandIndex] = VkCommand.get();
		NativeCommands[CommandIndex] = VkCommand->Get();

#if 0
		auto& WaitSemaphores = VkCommands[i]->WaitSemaphores();
		this->WaitSemaphores.insert(this->WaitSemaphores.end(), WaitSemaphores.begin(), WaitSemaphores.end());
#endif

		CommandsTracker.InFlight.push_back(VkCommand);
	}

	VkSubmitInfo SubmitInfo
	{
		VK_STRUCTURE_TYPE_SUBMIT_INFO,
		nullptr,
		static_cast<uint32_t>(this->WaitSemaphores.size()),
		this->WaitSemaphores.data(),
		WaitDstStageMasks.data(),
		static_cast<uint32_t>(NativeCommands.size()),
		NativeCommands.data(),
		static_cast<uint32_t>(SignalSemaphores.size()),
		SignalSemaphores.data()
	};

	auto FenceToSignal = Device->GetOrCreateFence();

#if VK_KHR_timeline_semaphore
	if (Device->EnabledExtensions().TimelineSemaphore)
	{
		VkTimelineSemaphoreSubmitInfo TimelineSemaphoreSubmitInfo
		{
			VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO_KHR,
			nullptr,
			static_cast<uint32_t>(this->WaitSemaphores.size()),
			nullptr,
			static_cast<uint32_t>(SignalSemaphores.size()),
			nullptr
		};
		SubmitInfo.pNext = &TimelineSemaphoreSubmitInfo;
	}
#endif

	VERIFY_VK(vkQueueSubmit(Handle, 1u, &SubmitInfo, FenceToSignal->Get()));

	this->WaitSemaphores.clear();
	WaitDstStageMasks.clear();
	SignalSemaphores.clear();

	for (auto Command : VkCommands)
	{
		Command->SetState(VulkanCommandBuffer::EState::Pending);
		Command->BindSubmittedFence(FenceToSignal);
	}

	Sync();
}

void VulkanQueue::Sync()
{
	if (Device->Options().SyncType == ESyncType::SyncByFence)
	{
		for (auto CommandIt = CommandsTracker.InFlight.begin(); CommandIt != CommandsTracker.InFlight.end();)
		{
			auto& Command = *CommandIt;
			auto Fence = Command->SubmittedFence();

			if (Command->IsUseForTransfer() && !Fence->IsSignaled())
			{
				Fence->Wait(std::numeric_limits<uint64_t>().max());
			}

			if (Fence->IsSignaled())
			{
				Command->Pool()->Recycle(Command);

				if (Fence.use_count() == 2u)
				{
					Device->FreeFence(Fence);
				}

				CommandIt = CommandsTracker.InFlight.erase(CommandIt);
				continue;
			}

			++CommandIt;
		}
	}
}

NAMESPACE_END(RHI)
#endif

#include "RHI/Vulkan/VulkanQueue.h"
#include "RHI/Vulkan/VulkanCommandBuffer.h"
#include "RHI/Vulkan/VulkanDevice.h"

VulkanQueue::VulkanQueue(const VulkanDevice& Device, ERHIDeviceQueue QueueType, uint32_t FamilyIndex)
	: VkDeviceResource(Device)
	, Type(QueueType)
	, FamilyIndex(FamilyIndex)
{
	GetNativeDevice().getQueue(FamilyIndex, 0u, &Native);
}

void VulkanQueue::Submit(VulkanCommandBuffer* CommandBuffer, uint32_t NumSignalSemaphores, VulkanSemaphore* SignalSemaphores) const
{
	assert(CommandBuffer);
	assert((NumSignalSemaphores == 0u && !SignalSemaphores) || (NumSignalSemaphores > 0u && SignalSemaphores));

	std::vector<vk::Semaphore> Semaphores(NumSignalSemaphores);
	for (uint32_t Index = 0u; Index < NumSignalSemaphores; ++Index)
	{
		Semaphores[Index] = (SignalSemaphores + Index)->GetNative();
	}

	std::vector<vk::Semaphore> WaitSemaphores;
	WaitSemaphores.reserve(CommandBuffer->GetWaitSemaphores().size());
	for (auto Semaphore : CommandBuffer->GetWaitSemaphores())
	{
		WaitSemaphores.push_back(Semaphore->GetNative());
	}

	vk::SubmitInfo SubmitInfo;
	SubmitInfo.setCommandBufferCount(1u)
		.setPCommandBuffers(&CommandBuffer->GetNative())
		.setSignalSemaphores(Semaphores)
		.setWaitSemaphores(WaitSemaphores)
		.setWaitDstStageMask(CommandBuffer->GetWaitDstStageFlags());

	VERIFY_VK(GetNative().submit(1u, &SubmitInfo, CommandBuffer->GetFence().GetNative()));
}

void VulkanQueue::WaitIdle() const
{
	/**************************************************************************************************************************
		vkQueueWaitIdle is equivalent to having submitted a valid fence to every previously executed queue submission command that accepts a fence,
		then waiting for all of those fences to signal using vkWaitForFences with an infinite timeout and waitAll set to VK_TRUE.
	***************************************************************************************************************************/
	GetNative().waitIdle();
}

VulkanQueue::~VulkanQueue()
{
	WaitIdle();
}
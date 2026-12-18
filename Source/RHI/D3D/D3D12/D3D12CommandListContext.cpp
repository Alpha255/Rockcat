#include "RHI/D3D/D3D12/D3D12CommandListContext.h"
#include "RHI/D3D/D3D12/D3D12CommandList.h"
#include "RHI/D3D/D3D12/D3D12CommandQueue.h"
#include "RHI/D3D/D3D12/D3D12Device.h"

D3D12CommandListContext::D3D12CommandListContext(const D3D12Device& InDevice, D3D12CommandQueue& InQueue)
	: Device(InDevice)
	, Queue(InQueue)
{
}

void D3D12CommandListContext::SubmitCommandBuffer(RHICommandBuffer* CommandBuffer)
{
	if (!CommandBuffer)
	{
		return;
	}

	auto D3D12Command = static_cast<D3D12CommandList*>(CommandBuffer);
	assert(D3D12Command->IsEnded());
	Queue.SubmitCommandList(D3D12Command);
}

void D3D12CommandListContext::SubmitUploadCommandBuffer(RHICommandBuffer* UploadCommandBuffer)
{
	std::lock_guard Locker(PrimaryCommandBufferList.Lock);

	RHICommandBuffer* CommandBuffer = UploadCommandBuffer ? UploadCommandBuffer : PrimaryCommandBufferList.Upload;
	if (!CommandBuffer)
	{
		return;
	}

	EndAndMarkSubmitted(CommandBuffer);
	Queue.SubmitCommandList(static_cast<D3D12CommandList*>(CommandBuffer));

	if (PrimaryCommandBufferList.Upload == CommandBuffer)
	{
		PrimaryCommandBufferList.Upload = nullptr;
	}
}

RHICommandBufferPtr D3D12CommandListContext::AllocateCommandBuffer(const ERHICommandBufferLevel Level)
{
	return std::make_shared<D3D12CommandList>(Device, Queue.GetQueueType(), Level);
}

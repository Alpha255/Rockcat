#include "RHI/D3D/D3D12/D3D12CommandQueue.h"
#include "RHI/D3D/D3D12/D3D12CommandList.h"
#include "RHI/D3D/D3D12/D3D12Device.h"

D3D12CommandQueue::D3D12CommandQueue(const D3D12Device& InDevice, ERHIDeviceQueue Type)
	: Device(InDevice)
	, QueueType(Type)
	, IdleFence(InDevice)
{
	D3D12_COMMAND_QUEUE_DESC Desc
	{
		.Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
		.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL,
		.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
		.NodeMask = 0u
	};

	std::string_view Name;
	switch (Type)
	{
	case ERHIDeviceQueue::Graphics:
		Desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
		Name = "D3D12 Graphics Queue";
		break;
	case ERHIDeviceQueue::Transfer:
		Desc.Type = D3D12_COMMAND_LIST_TYPE_COPY;
		Name = "D3D12 Transfer Queue";
		break;
	case ERHIDeviceQueue::Compute:
		Desc.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
		Name = "D3D12 Compute Queue";
		break;
	default:
		assert(false);
		break;
	}

	VERIFY_D3D12(Device->CreateCommandQueue(&Desc, IID_PPV_ARGS(Reference())));
	SetDebugName(Name);
}

D3D12CommandQueue::~D3D12CommandQueue()
{
	if (GetNative())
	{
		WaitIdle();
	}
}

uint64_t D3D12CommandQueue::SubmitCommandList(D3D12CommandList* CommandList)
{
	assert(CommandList);

	ID3D12CommandList* Lists[] = { CommandList->GetNative() };
	GetNative()->ExecuteCommandLists(1u, Lists);

	const uint64_t FenceValue = NextFenceValue++;
	VERIFY_D3D12(GetNative()->Signal(CommandList->GetFence()->GetNative(), FenceValue));
	CommandList->SetSubmittedFenceValue(FenceValue);

	return FenceValue;
}

void D3D12CommandQueue::WaitIdle()
{
	if (!GetNative())
	{
		return;
	}

	const uint64_t FenceValue = NextFenceValue++;
	VERIFY_D3D12(GetNative()->Signal(IdleFence.GetNative(), FenceValue));
	IdleFence.Wait(FenceValue);
}

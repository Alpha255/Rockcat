#pragma once

#include "Rendering/RHI/RHIDevice.h"
#include "RHI/D3D/D3D12/D3D12Async.h"
#include "RHI/D3D/D3D12/D3D12Types.h"

class D3D12CommandQueue : public D3DHwResource<ID3D12CommandQueue>
{
public:
	D3D12CommandQueue(const class D3D12Device& Device, ERHIDeviceQueue Type);

	~D3D12CommandQueue();

	ERHIDeviceQueue GetQueueType() const { return QueueType; }

	/// Executes a single command list and signals that list's fence. The fence value is stored on the
	/// command list so RefreshStatus() can retire the list once the GPU has finished it.
	uint64_t SubmitCommandList(class D3D12CommandList* CommandList);

	void WaitIdle();
private:
	const class D3D12Device& Device;
	ERHIDeviceQueue QueueType = ERHIDeviceQueue::Num;

	D3D12Fence IdleFence;
	uint64_t NextFenceValue = 1u;
};

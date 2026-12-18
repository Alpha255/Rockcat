#include "RHI/D3D/D3D12/D3D12Async.h"
#include "RHI/D3D/D3D12/D3D12Device.h"

D3D12Fence::D3D12Fence(const D3D12Device& Device)
{
	VERIFY_D3D12(Device->CreateFence(0u, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(Reference())));
}

uint64_t D3D12Fence::GetCompletedValue() const
{
	return GetNative()->GetCompletedValue();
}

void D3D12Fence::Wait(const uint64_t Value) const
{
	if (GetCompletedValue() >= Value)
	{
		return;
	}

	HANDLE Event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	VERIFY(Event != nullptr);

	VERIFY_D3D12(GetNative()->SetEventOnCompletion(Value, Event));
	WaitForSingleObject(Event, INFINITE);
	CloseHandle(Event);
}

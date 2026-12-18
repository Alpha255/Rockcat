#pragma once

#include "RHI/D3D/D3D12/D3D12Types.h"

class D3D12Fence : public D3DHwResource<ID3D12Fence>
{
public:
	D3D12Fence(const class D3D12Device& Device);

	uint64_t GetCompletedValue() const;

	/// Blocks the calling thread until the GPU has reached Value on this fence.
	void Wait(uint64_t Value) const;
};

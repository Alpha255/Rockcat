#pragma once

#include "RHI/D3D/D3D12/D3D12Types.h"

class D3D12Buffer : public D3DHwResource<ID3D12Resource>, public RHIBuffer
{
public:
	D3D12Buffer(const class D3D12Device& Device, const RHIBufferDesc& Desc);

	~D3D12Buffer();

	void* Map(ERHIMapMode Mode, size_t Size, size_t Offset) override final;

	void Unmap() override final;

	void FlushMappedRange(size_t Size, size_t Offset) override final;

	void InvalidateMappedRange(size_t Size, size_t Offset) override final;

	D3D12_GPU_VIRTUAL_ADDRESS GetGpuVirtualAddress() const { return GpuVirtualAddress; }
	D3D12_RESOURCE_STATES GetState() const { return State; }
	void SetState(D3D12_RESOURCE_STATES InState) { State = InState; }
	bool IsHostVisible() const { return HostVisible; }
	bool IsUploadHeap() const { return UploadHeap; }
	bool IsReadbackHeap() const { return ReadbackHeap; }
protected:
private:
	bool HostVisible = false;
	bool UploadHeap = false;
	bool ReadbackHeap = false;
	D3D12_GPU_VIRTUAL_ADDRESS GpuVirtualAddress{};
	D3D12_RESOURCE_STATES State = D3D12_RESOURCE_STATE_COMMON;
};

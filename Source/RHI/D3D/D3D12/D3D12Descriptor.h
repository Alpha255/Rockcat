#pragma once

#include "RHI/D3D/D3D12/D3D12Types.h"

/// A contiguous allocation inside a descriptor heap. Count is kept so that blocks (descriptor
/// tables for a pipeline state) can be freed as a unit.
struct D3D12DescriptorHandle
{
	uint32_t HeapIndex = 0u;
	uint32_t Index = 0u;
	uint32_t Count = 0u;

	D3D12_CPU_DESCRIPTOR_HANDLE Cpu{};
	D3D12_GPU_DESCRIPTOR_HANDLE Gpu{};
};

class D3D12DescriptorHeap : public D3DHwResource<ID3D12DescriptorHeap>
{
public:
	D3D12DescriptorHeap(const class D3D12Device& Device, const D3D12_DESCRIPTOR_HEAP_DESC& InDesc, uint32_t DescriptorSize);

	/// Allocates a contiguous range and returns the handle for its first descriptor.
	D3D12DescriptorHandle Allocate(uint32_t Count);

	void Free(uint32_t Index, uint32_t Count);

	bool CanAllocate(uint32_t Count) const;

	D3D12_CPU_DESCRIPTOR_HANDLE GetCpuHandle(uint32_t Index) const;
	D3D12_GPU_DESCRIPTOR_HANDLE GetGpuHandle(uint32_t Index) const;

	inline const D3D12_DESCRIPTOR_HEAP_DESC& GetDesc() const { return Desc; }
	inline uint32_t GetCapacity() const { return Capacity; }
	inline uint32_t GetDescriptorSize() const { return DescriptorSize; }
private:
	struct FreeRange
	{
		uint32_t Start = 0u;
		uint32_t End = 0u;
	};

	D3D12_DESCRIPTOR_HEAP_DESC Desc{};
	D3D12_CPU_DESCRIPTOR_HANDLE CpuStart{};
	D3D12_GPU_DESCRIPTOR_HANDLE GpuStart{};
	uint32_t Capacity = 0u;
	uint32_t DescriptorSize = 0u;
	std::vector<FreeRange> FreeRanges;
};

class D3D12DescriptorAllocator
{
public:
	D3D12DescriptorAllocator(const class D3D12Device& Device, D3D12_DESCRIPTOR_HEAP_TYPE DescriptorHeapType, uint32_t InDescriptorsPerHeap, bool bShaderVisible = false);

	/// Allocates Count consecutive descriptors. Every heap of a type is searched before a new heap
	/// is created, so small per-frame descriptor blocks do not needlessly grow the heap count.
	D3D12DescriptorHandle Allocate(uint32_t Count = 1u);

	void Free(const D3D12DescriptorHandle& DescriptorHandle);

	ID3D12DescriptorHeap* GetHeap(uint32_t HeapIndex) const;

	inline D3D12_DESCRIPTOR_HEAP_TYPE GetHeapType() const { return Description.Type; }
	inline uint32_t GetDescriptorSize() const { return DescriptorSize; }
private:
	const class D3D12Device& Device;

	D3D12_DESCRIPTOR_HEAP_DESC Description{};
	uint32_t DescriptorSize = 0u;
	uint32_t DescriptorsPerHeap = 0u;

	std::vector<std::unique_ptr<D3D12DescriptorHeap>> Heaps;
};

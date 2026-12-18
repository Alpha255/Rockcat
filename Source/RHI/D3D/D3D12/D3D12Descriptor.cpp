#include "RHI/D3D/D3D12/D3D12Descriptor.h"
#include "RHI/D3D/D3D12/D3D12Device.h"

D3D12DescriptorHeap::D3D12DescriptorHeap(const D3D12Device& Device, const D3D12_DESCRIPTOR_HEAP_DESC& InDesc, const uint32_t InDescriptorSize)
	: Desc(InDesc)
	, Capacity(InDesc.NumDescriptors)
	, DescriptorSize(InDescriptorSize)
{
	assert(Desc.Type < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES);

	VERIFY_D3D12(Device->CreateDescriptorHeap(&Desc, IID_PPV_ARGS(Reference())));

	CpuStart = GetNative()->GetCPUDescriptorHandleForHeapStart();
	if (Desc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE)
	{
		GpuStart = GetNative()->GetGPUDescriptorHandleForHeapStart();
	}

	FreeRanges.push_back(FreeRange{ 0u, Capacity });
}

bool D3D12DescriptorHeap::CanAllocate(const uint32_t Count) const
{
	for (const FreeRange& Range : FreeRanges)
	{
		if ((Range.End - Range.Start) >= Count)
		{
			return true;
		}
	}

	return false;
}

D3D12DescriptorHandle D3D12DescriptorHeap::Allocate(const uint32_t Count)
{
	assert(Count > 0u);

	D3D12DescriptorHandle Handle;
	for (auto RangeIt = FreeRanges.begin(); RangeIt != FreeRanges.end(); ++RangeIt)
	{
		if ((RangeIt->End - RangeIt->Start) < Count)
		{
			continue;
		}

		Handle.Index = RangeIt->Start;
		Handle.Count = Count;
		Handle.Cpu = GetCpuHandle(Handle.Index);
		Handle.Gpu = GetGpuHandle(Handle.Index);

		RangeIt->Start += Count;
		if (RangeIt->Start == RangeIt->End)
		{
			FreeRanges.erase(RangeIt);
		}

		return Handle;
	}

	return {};
}

void D3D12DescriptorHeap::Free(const uint32_t Index, const uint32_t Count)
{
	if (Count == 0u)
	{
		return;
	}

	FreeRanges.push_back(FreeRange{ Index, Index + Count });
	std::sort(FreeRanges.begin(), FreeRanges.end(), [](const FreeRange& Left, const FreeRange& Right)
	{
		return Left.Start < Right.Start;
	});

	for (size_t RangeIndex = 1u; RangeIndex < FreeRanges.size();)
	{
		FreeRange& Previous = FreeRanges[RangeIndex - 1u];
		FreeRange& Current = FreeRanges[RangeIndex];
		if (Previous.End == Current.Start)
		{
			Previous.End = Current.End;
			FreeRanges.erase(FreeRanges.begin() + static_cast<std::ptrdiff_t>(RangeIndex));
		}
		else
		{
			++RangeIndex;
		}
	}
}

D3D12_CPU_DESCRIPTOR_HANDLE D3D12DescriptorHeap::GetCpuHandle(const uint32_t Index) const
{
	assert(Index < Capacity);
	return D3D12_CPU_DESCRIPTOR_HANDLE{ CpuStart.ptr + static_cast<SIZE_T>(Index) * DescriptorSize };
}

D3D12_GPU_DESCRIPTOR_HANDLE D3D12DescriptorHeap::GetGpuHandle(const uint32_t Index) const
{
	assert(Index < Capacity);
	if (!(Desc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE))
	{
		return {};
	}

	return D3D12_GPU_DESCRIPTOR_HANDLE{ GpuStart.ptr + static_cast<UINT64>(Index) * DescriptorSize };
}

D3D12DescriptorAllocator::D3D12DescriptorAllocator(const D3D12Device& InDevice, const D3D12_DESCRIPTOR_HEAP_TYPE DescriptorHeapType, const uint32_t InDescriptorsPerHeap, const bool bShaderVisible)
	: Device(InDevice)
	, DescriptorsPerHeap(std::max(1u, InDescriptorsPerHeap))
{
	DescriptorSize = Device->GetDescriptorHandleIncrementSize(DescriptorHeapType);

	Description = D3D12_DESCRIPTOR_HEAP_DESC
	{
		.Type = DescriptorHeapType,
		.NumDescriptors = DescriptorsPerHeap,
		.Flags = (bShaderVisible && (DescriptorHeapType == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV || DescriptorHeapType == D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER))
			? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
			: D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
		.NodeMask = 0u
	};
}

D3D12DescriptorHandle D3D12DescriptorAllocator::Allocate(const uint32_t Count)
{
	assert(Count > 0u);

	for (uint32_t HeapIndex = 0u; HeapIndex < static_cast<uint32_t>(Heaps.size()); ++HeapIndex)
	{
		D3D12DescriptorHeap& Heap = *Heaps[HeapIndex];
		if (!Heap.CanAllocate(Count))
		{
			continue;
		}

		D3D12DescriptorHandle Handle = Heap.Allocate(Count);
		Handle.HeapIndex = HeapIndex;
		return Handle;
	}

	Heaps.emplace_back(std::make_unique<D3D12DescriptorHeap>(Device, Description, DescriptorSize));
	D3D12DescriptorHandle Handle = Heaps.back()->Allocate(Count);
	Handle.HeapIndex = static_cast<uint32_t>(Heaps.size() - 1u);
	assert(Handle.Count == Count);
	return Handle;
}

void D3D12DescriptorAllocator::Free(const D3D12DescriptorHandle& DescriptorHandle)
{
	if (!DescriptorHandle.Count)
	{
		return;
	}

	assert(DescriptorHandle.HeapIndex < Heaps.size());
	Heaps[DescriptorHandle.HeapIndex]->Free(DescriptorHandle.Index, DescriptorHandle.Count);
}

ID3D12DescriptorHeap* D3D12DescriptorAllocator::GetHeap(const uint32_t HeapIndex) const
{
	assert(HeapIndex < Heaps.size());
	return Heaps[HeapIndex]->GetNative();
}

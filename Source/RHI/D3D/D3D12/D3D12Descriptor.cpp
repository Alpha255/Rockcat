#include "RHI/D3D/D3D12/D3D12Descriptor.h"
#include "RHI/D3D/D3D12/D3D12Device.h"

static constexpr uint32_t DescriptorHeapLimits[] =
{
	1024u, DESCRIPTION(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
	128u,  DESCRIPTION(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER)
	256u,  DESCRIPTION(D3D12_DESCRIPTOR_HEAP_TYPE_RTV)
	256u,  DESCRIPTION(D3D12_DESCRIPTOR_HEAP_TYPE_DSV)
};

D3D12DescriptorHeap::D3D12DescriptorHeap(const D3D12Device& Device, const D3D12_DESCRIPTOR_HEAP_DESC& DescriptorHeapDesc, const uint32_t DescriptorSize)
	: DescriptorSize(DescriptorSize)
{
	assert(DescriptorHeapDesc.Type < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES);

	/******************************************************************************************************
		D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
		The flag D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE can optionally be set on a descriptor heap to indicate it is be bound on a command list for reference by shaders. 
		Descriptor heaps created without this flag allow applications the option to stage descriptors in CPU memory before copying them to a shader visible descriptor heap, 
		as a convenience. But it is also fine for applications to directly create descriptors into shader visible descriptor heaps with no requirement to stage anything on the CPU.
	*******************************************************************************************************/

	VERIFY_D3D(Device->CreateDescriptorHeap(&DescriptorHeapDesc, IID_PPV_ARGS(Reference())));

	CpuHandleStart = GetNative()->GetCPUDescriptorHandleForHeapStart();
	if (DescriptorHeapDesc.Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE)
	{
		GpuHandleStart = GetNative()->GetGPUDescriptorHandleForHeapStart();
	}

	FreeRanges.push_back(FreeRange{ CpuHandleStart.ptr, CpuHandleStart.ptr + DescriptorHeapDesc.NumDescriptors * this->DescriptorSize });
}

D3D12DescriptorHeap::HeapOffset D3D12DescriptorHeap::Allocate()
{
	auto& Range = FreeRanges.front();

	HeapOffset Ret = Range.Start;
	Range.Start += DescriptorSize;

	if (Range.Start == Range.End)
	{
		FreeRanges.pop_front();
	}

	return Ret;
}

void D3D12DescriptorHeap::Free(const D3D12_CPU_DESCRIPTOR_HANDLE& CpuDescriptorHandle)
{
	for (auto FreeRangeIt = FreeRanges.begin(); FreeRangeIt != FreeRanges.end(); ++FreeRangeIt)
	{
		assert(FreeRangeIt->Start < FreeRangeIt->End);

		if (FreeRangeIt->Start == CpuDescriptorHandle.ptr + DescriptorSize)
		{
			FreeRangeIt->Start = CpuDescriptorHandle.ptr;
			break;
		}
		else if (FreeRangeIt->End == CpuDescriptorHandle.ptr)
		{
			FreeRangeIt->End += DescriptorSize;
			break;
		}
		else
		{
			assert(FreeRangeIt->End < CpuDescriptorHandle.ptr || FreeRangeIt->Start > CpuDescriptorHandle.ptr);
			if (FreeRangeIt->Start > CpuDescriptorHandle.ptr)
			{
				FreeRanges.push_back(FreeRange{ CpuDescriptorHandle.ptr, CpuDescriptorHandle.ptr + DescriptorSize});
				break;
			}
		}
	}

	assert(false);
}

D3D12DescriptorAllocator::D3D12DescriptorAllocator(const D3D12Device& Device, D3D12_DESCRIPTOR_HEAP_TYPE DescriptorHeapType)
	: Device(Device)
{
	DescriptorSize = Device->GetDescriptorHandleIncrementSize(DescriptorHeapType);

	Description = D3D12_DESCRIPTOR_HEAP_DESC
	{
		DescriptorHeapType,
		DescriptorHeapLimits[DescriptorHeapType],
		DescriptorHeapType > D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER ? D3D12_DESCRIPTOR_HEAP_FLAG_NONE : D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
		0u
	};
}

D3D12DescriptorHandle D3D12DescriptorAllocator::Allocate()
{
	if (FreeHeaps.empty())
	{
		Heaps.push_back(std::make_unique<D3D12DescriptorHeap>(Device, Description, DescriptorSize));
		FreeHeaps.push_back(static_cast<D3D12DescriptorHeap::HeapIndex>(Heaps.size() - 1u));
	}
	assert(!FreeHeaps.empty());

	D3D12DescriptorHandle Ret
	{
		FreeHeaps.front()
	};

	auto Heap = Heaps[Ret.Index].get();
	assert(Heap && !Heap->IsFull());
	Ret.Handle.ptr = Heap->Allocate();

	if (Heap->IsFull())
	{
		FreeHeaps.pop_front();
	}

	return Ret;
}

void D3D12DescriptorAllocator::Free(const D3D12DescriptorHandle& DescriptorHandle)
{
	assert(DescriptorHandle.Index < Heaps.size());
	Heaps[DescriptorHandle.Index]->Free(DescriptorHandle.Handle);
}

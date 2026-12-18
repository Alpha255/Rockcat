#include "RHI/D3D/D3D12/D3D12Buffer.h"
#include "RHI/D3D/D3D12/D3D12Device.h"
#include "Rendering/RHI/RHIUploadManager.h"

D3D12Buffer::D3D12Buffer(const D3D12Device& Device, const RHIBufferDesc& Desc)
	: RHIBuffer(Desc)
{
	assert(Desc.Size > 0u);

	static const size_t ConstantsBufferAlignment = 256ull;

	DXGI_SAMPLE_DESC SampleDesc
	{
		.Count = 1u,
		.Quality = 0u
	};

	D3D12_RESOURCE_DESC CreateDesc
	{
		.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
		.Alignment = 0u,
		.Width = Desc.Size,
		.Height = 1u,
		.DepthOrArraySize = 1u,
		.MipLevels = 1u,
		.Format = DXGI_FORMAT_UNKNOWN,
		.SampleDesc = SampleDesc,
		.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
		.Flags = D3D12_RESOURCE_FLAG_NONE
	};

	if (EnumHasAnyFlags(Desc.BufferUsageFlags, ERHIBufferUsageFlags::UnorderedAccess))
	{
		CreateDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
	}

	D3D12_HEAP_PROPERTIES HeapProperties
	{
		.Type = D3D12_HEAP_TYPE_DEFAULT,
		.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
		.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
		.CreationNodeMask = 1u,
		.VisibleNodeMask = 1u
	};

	D3D12_RESOURCE_STATES States = D3D12_RESOURCE_STATE_COMMON;

	if (EnumHasAnyFlags(Desc.AccessFlags, ERHIDeviceAccessFlags::CpuRead))
	{
		HeapProperties.Type = D3D12_HEAP_TYPE_READBACK;
		States = D3D12_RESOURCE_STATE_COPY_DEST;
		HostVisible = true;
		ReadbackHeap = true;
	}
	if (EnumHasAnyFlags(Desc.AccessFlags, ERHIDeviceAccessFlags::CpuWrite) || EnumHasAnyFlags(Desc.AccessFlags, ERHIDeviceAccessFlags::GpuReadCpuWrite))
	{
		HeapProperties.Type = D3D12_HEAP_TYPE_UPLOAD;
		States = D3D12_RESOURCE_STATE_GENERIC_READ;
		HostVisible = true;
		UploadHeap = true;
	}

	if (HeapProperties.Type == D3D12_HEAP_TYPE_DEFAULT && Desc.PermanentStates != ERHIResourceState::Unknown)
	{
		States = GetResourceStates(Desc.PermanentStates);
	}

	State = States;

	VERIFY_D3D12(Device->CreateCommittedResource(
		&HeapProperties,
		D3D12_HEAP_FLAG_NONE,
		&CreateDesc,
		States,
		nullptr,
		IID_PPV_ARGS(Reference())));

	D3DHwResource::SetDebugName(Desc.DebugName.Get());
	GpuVirtualAddress = GetNative()->GetGPUVirtualAddress();

	if (Desc.InitialData)
	{
		if (UploadHeap)
		{
			void* Destination = Map(ERHIMapMode::WriteOnly, Desc.Size, 0u);
			VERIFY(memcpy_s(Destination, Desc.Size, Desc.InitialData, Desc.Size) == 0);
			Unmap();
		}
		else if (HeapProperties.Type == D3D12_HEAP_TYPE_DEFAULT && RHIUploadManager::IsCreated())
		{
			RHIUploadManager::Get().QueueUploadBuffer(this, Desc.InitialData, Desc.Size);
		}
	}

	(void)ConstantsBufferAlignment;
}

void* D3D12Buffer::Map(ERHIMapMode Mode, const size_t InSize, const size_t Offset)
{
	assert(HostVisible && MappedMemory.Memory == nullptr && Offset <= Size && (InSize == RHI_WHOLE_SIZE || Offset + InSize <= Size));

	const size_t MapSize = InSize == RHI_WHOLE_SIZE ? Size - Offset : InSize;
	D3D12_RANGE Range
	{
		.Begin = Offset,
		.End = Offset + MapSize
	};

	void* Pointer = nullptr;
	VERIFY_D3D12(GetNative()->Map(0u, Mode == ERHIMapMode::ReadOnly ? &Range : nullptr, &Pointer));

	MappedMemory.Memory = Pointer;
	MappedMemory.Size = MapSize;
	MappedMemory.Offset = Offset;
	MappedMemory.Mode = Mode;

	return static_cast<uint8_t*>(Pointer) + Offset;
}

void D3D12Buffer::Unmap()
{
	assert(HostVisible && MappedMemory.Memory);

	GetNative()->Unmap(0u, nullptr);
	MappedMemory = {};
}

void D3D12Buffer::FlushMappedRange(const size_t Size, const size_t Offset)
{
	(void)Size;
	(void)Offset;
	/// Upload heaps are write-combined; D3D12 does not expose an explicit flush operation.
}

void D3D12Buffer::InvalidateMappedRange(const size_t Size, const size_t Offset)
{
	(void)Size;
	(void)Offset;
	/// Readback heaps are CPU-readable; D3D12 does not expose an explicit invalidate operation.
}

D3D12Buffer::~D3D12Buffer()
{
	if (MappedMemory.Memory)
	{
		Unmap();
	}
}

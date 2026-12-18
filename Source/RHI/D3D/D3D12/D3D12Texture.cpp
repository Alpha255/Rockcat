#include "RHI/D3D/D3D12/D3D12Texture.h"
#include "RHI/D3D/D3D12/D3D12Device.h"
#include "Core/Math/Color.h"
#include "Rendering/RHI/RHIUploadManager.h"

namespace
{
	D3D12_RESOURCE_FLAGS GetTextureResourceFlags(const ERHIBufferUsageFlags UsageFlags)
	{
		D3D12_RESOURCE_FLAGS Flags = D3D12_RESOURCE_FLAG_NONE;
		if (EnumHasAnyFlags(UsageFlags, ERHIBufferUsageFlags::RenderTarget))
		{
			Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
		}
		if (EnumHasAnyFlags(UsageFlags, ERHIBufferUsageFlags::DepthStencil))
		{
			Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
		}
		if (EnumHasAnyFlags(UsageFlags, ERHIBufferUsageFlags::UnorderedAccess))
		{
			Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
		}
		return Flags;
	}

	bool IsDepthFormat(const ERHIFormat Format)
	{
		return RHI::IsDepth(Format) || RHI::IsDepthStencil(Format);
	}

	D3D12_RTV_DIMENSION GetRenderTargetViewDimension(const ERHITextureDimension Dimension)
	{
		switch (Dimension)
		{
		case ERHITextureDimension::T_1D:
		case ERHITextureDimension::T_1D_Array:
			return D3D12_RTV_DIMENSION_TEXTURE1DARRAY;
		case ERHITextureDimension::T_3D:
			return D3D12_RTV_DIMENSION_TEXTURE3D;
		case ERHITextureDimension::T_2D_Array:
		case ERHITextureDimension::T_Cube:
		case ERHITextureDimension::T_Cube_Array:
			return D3D12_RTV_DIMENSION_TEXTURE2DARRAY;
		default:
			return D3D12_RTV_DIMENSION_TEXTURE2D;
		}
	}

	D3D12_DSV_DIMENSION GetDepthStencilViewDimension(const ERHITextureDimension Dimension)
	{
		switch (Dimension)
		{
		case ERHITextureDimension::T_1D:
		case ERHITextureDimension::T_1D_Array:
			return D3D12_DSV_DIMENSION_TEXTURE1DARRAY;
		case ERHITextureDimension::T_2D_Array:
		case ERHITextureDimension::T_Cube:
		case ERHITextureDimension::T_Cube_Array:
			return D3D12_DSV_DIMENSION_TEXTURE2DARRAY;
		default:
			return D3D12_DSV_DIMENSION_TEXTURE2D;
		}
	}

	D3D12_SRV_DIMENSION GetShaderResourceViewDimension(const ERHITextureDimension Dimension)
	{
		switch (Dimension)
		{
		case ERHITextureDimension::T_1D:
			return D3D12_SRV_DIMENSION_TEXTURE1D;
		case ERHITextureDimension::T_1D_Array:
			return D3D12_SRV_DIMENSION_TEXTURE1DARRAY;
		case ERHITextureDimension::T_3D:
			return D3D12_SRV_DIMENSION_TEXTURE3D;
		case ERHITextureDimension::T_2D_Array:
			return D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
		case ERHITextureDimension::T_Cube:
			return D3D12_SRV_DIMENSION_TEXTURECUBE;
		case ERHITextureDimension::T_Cube_Array:
			return D3D12_SRV_DIMENSION_TEXTURECUBEARRAY;
		default:
			return D3D12_SRV_DIMENSION_TEXTURE2D;
		}
	}
}

D3D12Texture::D3D12Texture(
	const D3D12Device& InDevice,
	const RHITextureDesc& Desc,
	ID3D12Resource* ExternalResource,
	const D3D12_RESOURCE_STATES ExternalState)
	: Device(InDevice)
	, RHITexture(Desc)
{
	assert(Desc.Format != ERHIFormat::Unknown && Desc.Dimension != ERHITextureDimension::Unknown);

	if (ExternalResource)
	{
		Native = ExternalResource;
		State = ExternalState;
	}
	else
	{
		DXGI_SAMPLE_DESC SampleDesc
		{
			.Count = static_cast<uint32_t>(Desc.SampleCount),
			.Quality = 0u
		};

		D3D12_RESOURCE_DESC CreateDesc
		{
			.Dimension = ::GetDimension(Desc.Dimension),
			.Alignment = 0u,
			.Width = Desc.Width,
			.Height = Desc.Dimension == ERHITextureDimension::T_1D || Desc.Dimension == ERHITextureDimension::T_1D_Array ? 1u : Desc.Height,
			.DepthOrArraySize = static_cast<uint16_t>(Desc.Dimension == ERHITextureDimension::T_3D ? Desc.Depth : Desc.NumArrayLayer),
			.MipLevels = static_cast<uint16_t>(Desc.NumMipLevel),
			.Format = ::GetFormat(Desc.Format),
			.SampleDesc = SampleDesc,
			.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN,
			.Flags = GetTextureResourceFlags(Desc.BufferUsageFlags)
		};

		D3D12_CLEAR_VALUE ClearValue{};
		D3D12_CLEAR_VALUE* ClearValuePtr = nullptr;
		if (EnumHasAnyFlags(Desc.BufferUsageFlags, ERHIBufferUsageFlags::DepthStencil))
		{
			ClearValue.Format = CreateDesc.Format;
			ClearValue.DepthStencil.Depth = 1.0f;
			ClearValue.DepthStencil.Stencil = 0u;
			ClearValuePtr = &ClearValue;
		}

		D3D12_HEAP_PROPERTIES HeapProperties
		{
			.Type = D3D12_HEAP_TYPE_DEFAULT,
			.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
			.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
			.CreationNodeMask = 1u,
			.VisibleNodeMask = 1u
		};

		State = Desc.PermanentState == ERHIResourceState::Unknown ? D3D12_RESOURCE_STATE_COMMON : GetResourceStates(Desc.PermanentState);

		VERIFY_D3D12(Device->CreateCommittedResource(
			&HeapProperties,
			D3D12_HEAP_FLAG_NONE,
			&CreateDesc,
			State,
			ClearValuePtr,
			IID_PPV_ARGS(Reference())));

		D3DHwResource::SetDebugName(Desc.DebugName.Get());

		if (Desc.BulkData && Desc.BulkData->IsValid() && RHIUploadManager::IsCreated())
		{
			RHIUploadManager::Get().QueueUploadTexture(this, Desc.BulkData->GetRawData(), Desc.BulkData->GetSize(), Desc.BulkData->GetOffset());
		}
	}

	const DXGI_FORMAT NativeFormat = ::GetFormat(Desc.Format);

	if (EnumHasAnyFlags(Desc.BufferUsageFlags, ERHIBufferUsageFlags::RenderTarget))
	{
		RTV = InDevice.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_RTV)->Allocate();

		D3D12_RENDER_TARGET_VIEW_DESC ViewDesc{};
		ViewDesc.Format = NativeFormat;
		ViewDesc.ViewDimension = GetRenderTargetViewDimension(Desc.Dimension);
		switch (ViewDesc.ViewDimension)
		{
		case D3D12_RTV_DIMENSION_TEXTURE1DARRAY:
			ViewDesc.Texture1DArray.MipSlice = 0u;
			ViewDesc.Texture1DArray.FirstArraySlice = 0u;
			ViewDesc.Texture1DArray.ArraySize = Desc.NumArrayLayer;
			break;
		case D3D12_RTV_DIMENSION_TEXTURE2DARRAY:
			ViewDesc.Texture2DArray.MipSlice = 0u;
			ViewDesc.Texture2DArray.FirstArraySlice = 0u;
			ViewDesc.Texture2DArray.ArraySize = Desc.NumArrayLayer;
			break;
		case D3D12_RTV_DIMENSION_TEXTURE3D:
			ViewDesc.Texture3D.MipSlice = 0u;
			ViewDesc.Texture3D.FirstWSlice = 0u;
			ViewDesc.Texture3D.WSize = Desc.Depth;
			break;
		case D3D12_RTV_DIMENSION_TEXTURE2D:
		default:
			ViewDesc.Texture2D.MipSlice = 0u;
			break;
		}

		Device->CreateRenderTargetView(GetNative(), &ViewDesc, RTV.Cpu);
	}

	if (EnumHasAnyFlags(Desc.BufferUsageFlags, ERHIBufferUsageFlags::DepthStencil))
	{
		DSV = InDevice.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_DSV)->Allocate();

		D3D12_DEPTH_STENCIL_VIEW_DESC ViewDesc{};
		ViewDesc.Format = NativeFormat;
		ViewDesc.ViewDimension = GetDepthStencilViewDimension(Desc.Dimension);
		switch (ViewDesc.ViewDimension)
		{
		case D3D12_DSV_DIMENSION_TEXTURE1DARRAY:
			ViewDesc.Texture1DArray.MipSlice = 0u;
			ViewDesc.Texture1DArray.FirstArraySlice = 0u;
			ViewDesc.Texture1DArray.ArraySize = Desc.NumArrayLayer;
			break;
		case D3D12_DSV_DIMENSION_TEXTURE2DARRAY:
			ViewDesc.Texture2DArray.MipSlice = 0u;
			ViewDesc.Texture2DArray.FirstArraySlice = 0u;
			ViewDesc.Texture2DArray.ArraySize = Desc.NumArrayLayer;
			break;
		case D3D12_DSV_DIMENSION_TEXTURE2D:
		default:
			ViewDesc.Texture2D.MipSlice = 0u;
			break;
		}

		Device->CreateDepthStencilView(GetNative(), &ViewDesc, DSV.Cpu);
	}

	if (!IsDepthFormat(Desc.Format) || EnumHasAnyFlags(Desc.BufferUsageFlags, ERHIBufferUsageFlags::ShaderResource))
	{
		SRV = InDevice.GetStorageDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)->Allocate();

		D3D12_SHADER_RESOURCE_VIEW_DESC ViewDesc{};
		ViewDesc.Format = NativeFormat;
		ViewDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		ViewDesc.ViewDimension = GetShaderResourceViewDimension(Desc.Dimension);
		switch (ViewDesc.ViewDimension)
		{
		case D3D12_SRV_DIMENSION_TEXTURE1D:
			ViewDesc.Texture1D.MostDetailedMip = 0u;
			ViewDesc.Texture1D.MipLevels = Desc.NumMipLevel;
			ViewDesc.Texture1D.ResourceMinLODClamp = 0.0f;
			break;
		case D3D12_SRV_DIMENSION_TEXTURE1DARRAY:
			ViewDesc.Texture1DArray.MostDetailedMip = 0u;
			ViewDesc.Texture1DArray.MipLevels = Desc.NumMipLevel;
			ViewDesc.Texture1DArray.FirstArraySlice = 0u;
			ViewDesc.Texture1DArray.ArraySize = Desc.NumArrayLayer;
			ViewDesc.Texture1DArray.ResourceMinLODClamp = 0.0f;
			break;
		case D3D12_SRV_DIMENSION_TEXTURE2DARRAY:
			ViewDesc.Texture2DArray.MostDetailedMip = 0u;
			ViewDesc.Texture2DArray.MipLevels = Desc.NumMipLevel;
			ViewDesc.Texture2DArray.FirstArraySlice = 0u;
			ViewDesc.Texture2DArray.ArraySize = Desc.NumArrayLayer;
			ViewDesc.Texture2DArray.PlaneSlice = 0u;
			ViewDesc.Texture2DArray.ResourceMinLODClamp = 0.0f;
			break;
		case D3D12_SRV_DIMENSION_TEXTURE3D:
			ViewDesc.Texture3D.MostDetailedMip = 0u;
			ViewDesc.Texture3D.MipLevels = Desc.NumMipLevel;
			ViewDesc.Texture3D.ResourceMinLODClamp = 0.0f;
			break;
		case D3D12_SRV_DIMENSION_TEXTURECUBE:
			ViewDesc.TextureCube.MostDetailedMip = 0u;
			ViewDesc.TextureCube.MipLevels = Desc.NumMipLevel;
			ViewDesc.TextureCube.ResourceMinLODClamp = 0.0f;
			break;
		case D3D12_SRV_DIMENSION_TEXTURECUBEARRAY:
			ViewDesc.TextureCubeArray.MostDetailedMip = 0u;
			ViewDesc.TextureCubeArray.MipLevels = Desc.NumMipLevel;
			ViewDesc.TextureCubeArray.First2DArrayFace = 0u;
			ViewDesc.TextureCubeArray.NumCubes = std::max(1u, static_cast<uint32_t>(Desc.NumArrayLayer) / 6u);
			ViewDesc.TextureCubeArray.ResourceMinLODClamp = 0.0f;
			break;
		case D3D12_SRV_DIMENSION_TEXTURE2D:
		default:
			ViewDesc.Texture2D.MostDetailedMip = 0u;
			ViewDesc.Texture2D.MipLevels = Desc.NumMipLevel;
			ViewDesc.Texture2D.PlaneSlice = 0u;
			ViewDesc.Texture2D.ResourceMinLODClamp = 0.0f;
			break;
		}

		Device->CreateShaderResourceView(GetNative(), &ViewDesc, SRV.Cpu);
	}
}

D3D12Texture::~D3D12Texture()
{
	if (RTV.Count)
	{
		Device.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_RTV)->Free(RTV);
	}
	if (DSV.Count)
	{
		Device.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_DSV)->Free(DSV);
	}
	if (SRV.Count)
	{
		Device.GetStorageDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)->Free(SRV);
	}
}

D3D12Sampler::D3D12Sampler(const D3D12Device& InDevice, const RHISamplerDesc& Desc)
	: Device(InDevice)
	, RHISampler(Desc)
{
	Math::Vector4 BorderColor = GetBorderColor(Desc.BorderColor);
	const bool bComparison = Desc.Reduction == ESamplerReduction::Comparison;

	D3D12_SAMPLER_DESC CreateDesc
	{
		.Filter = GetFilter(Desc.MinMagFilter, Desc.MipmapMode, static_cast<uint32_t>(Desc.MaxAnisotropy), bComparison),
		.AddressU = GetSamplerAddressMode(Desc.AddressModeU),
		.AddressV = GetSamplerAddressMode(Desc.AddressModeV),
		.AddressW = GetSamplerAddressMode(Desc.AddressModeW),
		.MipLODBias = Desc.MipLODBias,
		.MaxAnisotropy = static_cast<uint32_t>(Desc.MaxAnisotropy),
		.ComparisonFunc = bComparison ? GetCompareFunc(Desc.CompareOp) : D3D12_COMPARISON_FUNC_NEVER,
		.BorderColor = { BorderColor.x, BorderColor.y, BorderColor.z, BorderColor.w },
		.MinLOD = Desc.MinLOD,
		.MaxLOD = Desc.MaxLOD
	};

	Descriptor = InDevice.GetStorageDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER)->Allocate();
	Device->CreateSampler(&CreateDesc, Descriptor.Cpu);
}

D3D12Sampler::~D3D12Sampler()
{
	if (Descriptor.Count)
	{
		Device.GetStorageDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER)->Free(Descriptor);
	}
}

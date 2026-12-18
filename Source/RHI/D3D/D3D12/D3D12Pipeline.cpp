#include "RHI/D3D/D3D12/D3D12Pipeline.h"
#include "RHI/D3D/D3D12/D3D12Buffer.h"
#include "RHI/D3D/D3D12/D3D12Device.h"
#include "RHI/D3D/D3D12/D3D12Shader.h"
#include "RHI/D3D/D3D12/D3D12Texture.h"
#include "Rendering/Shader/Shader.h"

#include <algorithm>
#include <cstdlib>

namespace
{
	D3D12_CPU_DESCRIPTOR_HANDLE OffsetDescriptor(const D3D12_CPU_DESCRIPTOR_HANDLE Handle, const uint32_t Index, const uint32_t DescriptorSize)
	{
		return D3D12_CPU_DESCRIPTOR_HANDLE{ Handle.ptr + static_cast<SIZE_T>(Index) * DescriptorSize };
	}

	void WriteNullBufferDescriptor(const D3D12Device& Device, const D3D12_CPU_DESCRIPTOR_HANDLE Destination, const ERHIResourceType Type)
	{
		if (Type == ERHIResourceType::UniformBuffer || Type == ERHIResourceType::UniformBufferDynamic)
		{
			Device->CreateConstantBufferView(nullptr, Destination);
		}
		else if (Type == ERHIResourceType::StorageBuffer || Type == ERHIResourceType::StorageBufferDynamic)
		{
			D3D12_UNORDERED_ACCESS_VIEW_DESC ViewDesc{};
			ViewDesc.Format = DXGI_FORMAT_R32_TYPELESS;
			ViewDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
			ViewDesc.Buffer.NumElements = 1u;
			ViewDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
			Device->CreateUnorderedAccessView(nullptr, nullptr, &ViewDesc, Destination);
		}
		else
		{
			D3D12_SHADER_RESOURCE_VIEW_DESC ViewDesc{};
			ViewDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			ViewDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
			ViewDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			ViewDesc.Buffer.NumElements = 1u;
			Device->CreateShaderResourceView(nullptr, &ViewDesc, Destination);
		}
	}

	void WriteBufferDescriptor(const D3D12Device& Device, const D3D12_CPU_DESCRIPTOR_HANDLE Destination, const ERHIResourceType Type, const RHIBuffer* Buffer)
	{
		if (!Buffer)
		{
			WriteNullBufferDescriptor(Device, Destination, Type);
			return;
		}

		const auto D3D12BufferPtr = static_cast<const D3D12Buffer*>(Buffer);
		if (Type == ERHIResourceType::UniformBuffer || Type == ERHIResourceType::UniformBufferDynamic)
		{
			D3D12_CONSTANT_BUFFER_VIEW_DESC ViewDesc{};
			ViewDesc.BufferLocation = D3D12BufferPtr->GetGpuVirtualAddress();
			ViewDesc.SizeInBytes = static_cast<UINT>(Align<uint64_t>(D3D12BufferPtr->GetSize(), 256ull));
			Device->CreateConstantBufferView(&ViewDesc, Destination);
		}
		else if (Type == ERHIResourceType::StorageBuffer || Type == ERHIResourceType::StorageBufferDynamic)
		{
			D3D12_UNORDERED_ACCESS_VIEW_DESC ViewDesc{};
			ViewDesc.Format = DXGI_FORMAT_R32_TYPELESS;
			ViewDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
			ViewDesc.Buffer.FirstElement = 0u;
			ViewDesc.Buffer.NumElements = static_cast<UINT>(std::max<size_t>(1u, D3D12BufferPtr->GetSize() / 4u));
			ViewDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
			Device->CreateUnorderedAccessView(D3D12BufferPtr->GetNative(), nullptr, &ViewDesc, Destination);
		}
		else
		{
			WriteNullBufferDescriptor(Device, Destination, Type);
		}
	}

	void WriteNullTextureDescriptor(const D3D12Device& Device, const D3D12_CPU_DESCRIPTOR_HANDLE Destination, const ERHIResourceType Type)
	{
		if (Type == ERHIResourceType::StorageImage)
		{
			D3D12_UNORDERED_ACCESS_VIEW_DESC ViewDesc{};
			ViewDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			ViewDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
			Device->CreateUnorderedAccessView(nullptr, nullptr, &ViewDesc, Destination);
		}
		else
		{
			D3D12_SHADER_RESOURCE_VIEW_DESC ViewDesc{};
			ViewDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			ViewDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
			ViewDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			ViewDesc.Texture2D.MipLevels = 1u;
			Device->CreateShaderResourceView(nullptr, &ViewDesc, Destination);
		}
	}

	void WriteTextureDescriptor(const D3D12Device& Device, const D3D12_CPU_DESCRIPTOR_HANDLE Destination, const ERHIResourceType Type, const RHITexture* Texture)
	{
		if (!Texture)
		{
			WriteNullTextureDescriptor(Device, Destination, Type);
			return;
		}

		if (Type == ERHIResourceType::StorageImage)
		{
			WriteNullTextureDescriptor(Device, Destination, Type);
			return;
		}

		const auto D3D12TexturePtr = static_cast<const D3D12Texture*>(Texture);
		if (D3D12TexturePtr->HasSRV())
		{
			Device->CopyDescriptorsSimple(
				1u,
				Destination,
				D3D12TexturePtr->GetSRV().Cpu,
				D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		}
		else
		{
			WriteNullTextureDescriptor(Device, Destination, Type);
		}
	}

	void WriteSamplerDescriptor(const D3D12Device& Device, const D3D12_CPU_DESCRIPTOR_HANDLE Destination, const RHISampler* Sampler)
	{
		if (!Sampler)
		{
			D3D12_SAMPLER_DESC DefaultDesc{};
			DefaultDesc.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
			DefaultDesc.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
			DefaultDesc.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
			DefaultDesc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
			DefaultDesc.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
			DefaultDesc.MaxAnisotropy = 1u;
			DefaultDesc.MaxLOD = D3D12_FLOAT32_MAX;
			Device->CreateSampler(&DefaultDesc, Destination);
			return;
		}

		const auto D3D12SamplerPtr = static_cast<const D3D12Sampler*>(Sampler);
		Device->CopyDescriptorsSimple(
			1u,
			Destination,
			D3D12SamplerPtr->GetDescriptor().Cpu,
			D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
	}
}

D3D12GraphicsPipelineState::D3D12GraphicsPipelineState(const D3D12Device& InDevice, const RHIGraphicsPipelineDesc& Desc)
	: Device(InDevice)
	, RHIPipelineState(Desc)
{
	VertexStrides.fill(0u);
	for (const RHIInputLayoutDesc::RHIVertexInputBinding& Binding : Desc.InputLayout.Bindings)
	{
		if (Binding.Binding < VertexStrides.size())
		{
			VertexStrides[Binding.Binding] = Binding.Stride;
		}
	}

	CreateDescriptors(Desc);
	CreateRootSignature(Desc);
	CreatePipelineState(Desc);
}

D3D12GraphicsPipelineState::~D3D12GraphicsPipelineState()
{
	if (DescriptorTable.Count)
	{
		Device.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)->Free(DescriptorTable);
	}
	if (SamplerTable.Count)
	{
		Device.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER)->Free(SamplerTable);
	}
}

const D3D12GraphicsPipelineState::BindingEntry* D3D12GraphicsPipelineState::FindBinding(const EDescriptorTable Table, const uint32_t Binding) const
{
	for (const BindingEntry& Entry : Bindings)
	{
		if (Entry.Table == Table && Entry.Binding == Binding)
		{
			return &Entry;
		}
	}
	return nullptr;
}

void D3D12GraphicsPipelineState::CreateDescriptors(const RHIGraphicsPipelineDesc& Desc)
{
	auto GetTable = [](const ERHIResourceType Type) -> EDescriptorTable
	{
		switch (Type)
		{
		case ERHIResourceType::UniformBuffer:
		case ERHIResourceType::UniformBufferDynamic:
			return EDescriptorTable::CBV;
		case ERHIResourceType::SampledImage:
		case ERHIResourceType::UniformTexelBuffer:
			return EDescriptorTable::SRV;
		case ERHIResourceType::StorageBuffer:
		case ERHIResourceType::StorageBufferDynamic:
		case ERHIResourceType::StorageImage:
		case ERHIResourceType::StorageTexelBuffer:
			return EDescriptorTable::UAV;
		case ERHIResourceType::Sampler:
			return EDescriptorTable::Sampler;
		default:
			return EDescriptorTable::Sampler;
		}
	};

	auto AddBinding = [this](const EDescriptorTable Table, const uint32_t Binding) -> BindingEntry
	{
		for (const BindingEntry& Entry : Bindings)
		{
			if (Entry.Table == Table && Entry.Binding == Binding)
			{
				return Entry;
			}
		}

		BindingEntry Entry;
		Entry.Table = Table;
		Entry.Binding = Binding;
		Entry.TableIndex = Table == EDescriptorTable::CBV ? CbvCount
			: Table == EDescriptorTable::SRV ? SrvCount
			: Table == EDescriptorTable::UAV ? UavCount
			: SamplerCount;

		switch (Table)
		{
		case EDescriptorTable::CBV: ++CbvCount; break;
		case EDescriptorTable::SRV: ++SrvCount; break;
		case EDescriptorTable::UAV: ++UavCount; break;
		case EDescriptorTable::Sampler: ++SamplerCount; break;
		}

		Bindings.push_back(Entry);
		return Entry;
	};

	/// Collect the distinct (table, register) pairs first. Register spaces are not modelled by
	/// ShaderVariable yet, so bindings are assumed to live in space 0.
	for (const std::shared_ptr<Shader>& HighShader : Desc.Shaders)
	{
		if (!HighShader)
		{
			continue;
		}

		for (const ShaderVariable& Variable : static_cast<const Shader&>(*HighShader).GetVariables())
		{
			switch (Variable.Type)
			{
			case ERHIResourceType::UniformBuffer:
			case ERHIResourceType::UniformBufferDynamic:
			case ERHIResourceType::SampledImage:
			case ERHIResourceType::UniformTexelBuffer:
			case ERHIResourceType::StorageBuffer:
			case ERHIResourceType::StorageBufferDynamic:
			case ERHIResourceType::StorageImage:
			case ERHIResourceType::StorageTexelBuffer:
			case ERHIResourceType::Sampler:
				AddBinding(GetTable(Variable.Type), Variable.Binding);
				break;
			default:
				break;
			}
		}
	}

	if (CbvCount + SrvCount + UavCount > 0u)
	{
		D3D12DescriptorAllocator* Allocator = Device.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		SrvDescriptorSize = Allocator->GetDescriptorSize();
		DescriptorTable = Allocator->Allocate(CbvCount + SrvCount + UavCount);
		DescriptorHeap = Allocator->GetHeap(DescriptorTable.HeapIndex);

		CbvTable = DescriptorTable.Gpu;
		SrvTable = D3D12_GPU_DESCRIPTOR_HANDLE{ DescriptorTable.Gpu.ptr + static_cast<UINT64>(CbvCount) * SrvDescriptorSize };
		UavTable = D3D12_GPU_DESCRIPTOR_HANDLE{ DescriptorTable.Gpu.ptr + static_cast<UINT64>(CbvCount + SrvCount) * SrvDescriptorSize };
	}

	if (SamplerCount > 0u)
	{
		D3D12DescriptorAllocator* Allocator = Device.GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
		SamplerDescriptorSize = Allocator->GetDescriptorSize();
		SamplerTable = Allocator->Allocate(SamplerCount);
		SamplerHeap = Allocator->GetHeap(SamplerTable.HeapIndex);
		SamplerTableView = SamplerTable.Gpu;
	}

	RegisterVariableBindings(Desc);
}

void D3D12GraphicsPipelineState::RegisterVariableBindings(const RHIGraphicsPipelineDesc& Desc)
{
	const D3D12Device* DevicePtr = &Device;
	for (const std::shared_ptr<Shader>& HighShader : Desc.Shaders)
	{
		if (!HighShader)
		{
			continue;
		}

		for (const ShaderVariable& Variable : static_cast<const Shader&>(*HighShader).GetVariables())
		{
			EDescriptorTable Table;
			switch (Variable.Type)
			{
			case ERHIResourceType::UniformBuffer:
			case ERHIResourceType::UniformBufferDynamic:
				Table = EDescriptorTable::CBV;
				break;
			case ERHIResourceType::SampledImage:
			case ERHIResourceType::UniformTexelBuffer:
				Table = EDescriptorTable::SRV;
				break;
			case ERHIResourceType::StorageBuffer:
			case ERHIResourceType::StorageBufferDynamic:
			case ERHIResourceType::StorageImage:
			case ERHIResourceType::StorageTexelBuffer:
				Table = EDescriptorTable::UAV;
				break;
			case ERHIResourceType::Sampler:
				Table = EDescriptorTable::Sampler;
				break;
			default:
				continue;
			}

			const BindingEntry* Entry = FindBinding(Table, Variable.Binding);
			if (!Entry)
			{
				continue;
			}

			D3D12_CPU_DESCRIPTOR_HANDLE Destination{};
			if (Table == EDescriptorTable::Sampler)
			{
				Destination = OffsetDescriptor(SamplerTable.Cpu, Entry->TableIndex, SamplerDescriptorSize);
			}
			else
			{
				uint32_t DescriptorIndex = Entry->TableIndex;
				if (Table == EDescriptorTable::SRV)
				{
					DescriptorIndex += CbvCount;
				}
				else if (Table == EDescriptorTable::UAV)
				{
					DescriptorIndex += CbvCount + SrvCount;
				}
				Destination = OffsetDescriptor(DescriptorTable.Cpu, DescriptorIndex, SrvDescriptorSize);
			}

			switch (Variable.Type)
			{
			case ERHIResourceType::UniformBuffer:
			case ERHIResourceType::UniformBufferDynamic:
			case ERHIResourceType::UniformTexelBuffer:
			case ERHIResourceType::StorageBuffer:
			case ERHIResourceType::StorageBufferDynamic:
			case ERHIResourceType::StorageTexelBuffer:
				Variable.BindOnSet([DevicePtr, Destination, Type = Variable.Type](const RHIResource* Resource)
				{
					WriteBufferDescriptor(*DevicePtr, Destination, Type, static_cast<const RHIBuffer*>(Resource));
				});
				WriteBufferDescriptor(Device, Destination, Variable.Type, Variable.Resource.Buffer);
				break;
			case ERHIResourceType::SampledImage:
			case ERHIResourceType::StorageImage:
				Variable.BindOnSet([DevicePtr, Destination, Type = Variable.Type](const RHIResource* Resource)
				{
					WriteTextureDescriptor(*DevicePtr, Destination, Type, static_cast<const RHITexture*>(Resource));
				});
				WriteTextureDescriptor(Device, Destination, Variable.Type, Variable.Resource.Texture);
				break;
			case ERHIResourceType::Sampler:
				Variable.BindOnSet([DevicePtr, Destination](const RHIResource* Resource)
				{
					WriteSamplerDescriptor(*DevicePtr, Destination, static_cast<const RHISampler*>(Resource));
				});
				WriteSamplerDescriptor(Device, Destination, Variable.Resource.Sampler);
				break;
			default:
				break;
			}
		}
	}
}

void D3D12GraphicsPipelineState::CreateRootSignature(const RHIGraphicsPipelineDesc& Desc)
{
	std::vector<D3D12_DESCRIPTOR_RANGE1> CbvRanges;
	std::vector<D3D12_DESCRIPTOR_RANGE1> SrvRanges;
	std::vector<D3D12_DESCRIPTOR_RANGE1> UavRanges;
	std::vector<D3D12_DESCRIPTOR_RANGE1> SamplerRanges;
	CbvRanges.reserve(CbvCount);
	SrvRanges.reserve(SrvCount);
	UavRanges.reserve(UavCount);
	SamplerRanges.reserve(SamplerCount);

	for (const BindingEntry& Entry : Bindings)
	{
		D3D12_DESCRIPTOR_RANGE1 Range{};
		Range.NumDescriptors = 1u;
		Range.BaseShaderRegister = Entry.Binding;
		Range.RegisterSpace = 0u;
		Range.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE;
		Range.OffsetInDescriptorsFromTableStart = Entry.TableIndex;
		switch (Entry.Table)
		{
		case EDescriptorTable::CBV:
			Range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
			CbvRanges.push_back(Range);
			break;
		case EDescriptorTable::SRV:
			Range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
			SrvRanges.push_back(Range);
			break;
		case EDescriptorTable::UAV:
			Range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
			UavRanges.push_back(Range);
			break;
		case EDescriptorTable::Sampler:
			Range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
			SamplerRanges.push_back(Range);
			break;
		}
	}

	std::vector<D3D12_ROOT_PARAMETER1> Parameters;
	auto AddTable = [&Parameters](const std::vector<D3D12_DESCRIPTOR_RANGE1>& Ranges, uint32_t& OutRootParameter)
	{
		if (Ranges.empty())
		{
			OutRootParameter = ~0u;
			return;
		}

		OutRootParameter = static_cast<uint32_t>(Parameters.size());
		D3D12_ROOT_PARAMETER1 Parameter{};
		Parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		Parameter.DescriptorTable.NumDescriptorRanges = static_cast<UINT>(Ranges.size());
		Parameter.DescriptorTable.pDescriptorRanges = Ranges.data();
		Parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
		Parameters.push_back(Parameter);
	};

	AddTable(CbvRanges, RootParameterCbv);
	AddTable(SrvRanges, RootParameterSrv);
	AddTable(UavRanges, RootParameterUav);
	AddTable(SamplerRanges, RootParameterSampler);

	D3D12_ROOT_SIGNATURE_FLAGS Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;
	if (!Desc.InputLayout.Bindings.empty())
	{
		Flags |= D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
	}

	D3D12_VERSIONED_ROOT_SIGNATURE_DESC RootSignatureDesc{};
	RootSignatureDesc.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
	RootSignatureDesc.Desc_1_1.NumParameters = static_cast<UINT>(Parameters.size());
	RootSignatureDesc.Desc_1_1.pParameters = Parameters.data();
	RootSignatureDesc.Desc_1_1.NumStaticSamplers = 0u;
	RootSignatureDesc.Desc_1_1.pStaticSamplers = nullptr;
	RootSignatureDesc.Desc_1_1.Flags = Flags;

	D3DBlob Signature;
	D3DBlob Error;
	if (FAILED(D3D12SerializeVersionedRootSignature(&RootSignatureDesc, Signature.Reference(), Error.Reference())))
	{
		LOG_ERROR(LogD3D12, "Failed to serialize D3D12 root signature: {}",
			Error.IsValid() ? static_cast<const char*>(Error->GetBufferPointer()) : "unknown error");
		assert(false);
		return;
	}

	const HRESULT Result = Device->CreateRootSignature(0u, Signature->GetBufferPointer(), Signature->GetBufferSize(), IID_PPV_ARGS(RootSignature.Reference()));
	if (FAILED(Result))
	{
		LOG_ERROR(LogD3D12, "Failed to create D3D12 root signature: {} (0x{:08X})", D3DResult::ToString(Result), static_cast<uint32_t>(Result));

		ID3D12InfoQueue* InfoQueue = nullptr;
		if (SUCCEEDED(Device->QueryInterface(IID_PPV_ARGS(&InfoQueue))))
		{
			const UINT64 MessageCount = InfoQueue->GetNumStoredMessages();
			for (UINT64 MessageIndex = 0u; MessageIndex < MessageCount; ++MessageIndex)
			{
				SIZE_T MessageLength = 0u;
				InfoQueue->GetMessage(MessageIndex, nullptr, &MessageLength);
				if (MessageLength == 0u)
				{
					continue;
				}

				D3D12_MESSAGE* Message = static_cast<D3D12_MESSAGE*>(std::malloc(MessageLength));
				if (SUCCEEDED(InfoQueue->GetMessage(MessageIndex, Message, &MessageLength)))
				{
					LOG_ERROR(LogD3D12, "D3D12 debug layer: {}", Message->pDescription);
				}
				std::free(Message);
			}
			InfoQueue->Release();
		}

		assert(false);
		return;
	}
}

void D3D12GraphicsPipelineState::CreatePipelineState(const RHIGraphicsPipelineDesc& Desc)
{
	D3D12_SHADER_BYTECODE Bytecodes[5]{};

	auto ResolveShader = [this, &Desc](const ERHIShaderStage Stage, Shader* Fallback) -> const D3D12Shader*
	{
		Shader* HighShader = Desc.Shaders[Stage].get();
		if (!HighShader)
		{
			HighShader = Fallback;
		}
		if (!HighShader)
		{
			return nullptr;
		}

		const RHIShader* RhiShader = HighShader->GetRHI(Device);
		if (!RhiShader)
		{
			return nullptr;
		}

		return static_cast<const D3D12Shader*>(RhiShader);
	};

	const D3D12Shader* Shaders[5]
	{
		ResolveShader(ERHIShaderStage::Vertex, Desc.VS),
		ResolveShader(ERHIShaderStage::Hull, nullptr),
		ResolveShader(ERHIShaderStage::Domain, nullptr),
		ResolveShader(ERHIShaderStage::Geometry, Desc.GS),
		ResolveShader(ERHIShaderStage::Fragment, Desc.FS)
	};
	for (uint32_t Stage = 0u; Stage < 5u; ++Stage)
	{
		if (Shaders[Stage])
		{
			Bytecodes[Stage].pShaderBytecode = Shaders[Stage]->GetBytecode();
			Bytecodes[Stage].BytecodeLength = Shaders[Stage]->GetBytecodeSize();
		}
	}

	D3D12_INPUT_LAYOUT_DESC InputLayoutDesc{};
	D3D12InputLayout InputLayout(Desc.InputLayout);
	if (!InputLayout.GetInputElements().empty())
	{
		InputLayoutDesc.pInputElementDescs = InputLayout.GetInputElements().data();
		InputLayoutDesc.NumElements = static_cast<UINT>(InputLayout.GetInputElements().size());
	}

	D3D12_GRAPHICS_PIPELINE_STATE_DESC CreateDesc{};
	CreateDesc.pRootSignature = RootSignature.GetNative();
	CreateDesc.VS = Bytecodes[static_cast<size_t>(ERHIShaderStage::Vertex)];
	CreateDesc.PS = Bytecodes[static_cast<size_t>(ERHIShaderStage::Fragment)];
	CreateDesc.DS = Bytecodes[static_cast<size_t>(ERHIShaderStage::Domain)];
	CreateDesc.HS = Bytecodes[static_cast<size_t>(ERHIShaderStage::Hull)];
	CreateDesc.GS = Bytecodes[static_cast<size_t>(ERHIShaderStage::Geometry)];

	CreateDesc.BlendState.AlphaToCoverageEnable = Desc.MultisampleState.EnableAlphaToCoverage;
	CreateDesc.BlendState.IndependentBlendEnable = TRUE;
	for (uint32_t Index = 0u; Index < ERHILimitations::MaxRenderTargets; ++Index)
	{
		const RHIRenderTargetBlendDesc& Blend = Desc.BlendState.RenderTargetBlends[Index];
		D3D12_RENDER_TARGET_BLEND_DESC& Target = CreateDesc.BlendState.RenderTarget[Index];
		Target.BlendEnable = Blend.Enable;
		Target.LogicOpEnable = Desc.BlendState.EnableLogicOp;
		Target.SrcBlend = GetBlendFactor(Blend.SrcColor);
		Target.DestBlend = GetBlendFactor(Blend.DstColor);
		Target.BlendOp = GetBlendOp(Blend.ColorOp);
		Target.SrcBlendAlpha = GetBlendFactor(Blend.SrcAlpha);
		Target.DestBlendAlpha = GetBlendFactor(Blend.DstAlpha);
		Target.BlendOpAlpha = GetBlendOp(Blend.AlphaOp);
		Target.LogicOp = GetLogicOp(Desc.BlendState.LogicOp);
		Target.RenderTargetWriteMask = GetColorComponentMask(Blend.ColorMask);
	}

	CreateDesc.SampleMask = Desc.MultisampleState.SampleMask ? *Desc.MultisampleState.SampleMask : 0xFFFFFFFFu;

	CreateDesc.RasterizerState.FillMode = GetPolygonMode(Desc.RasterizationState.PolygonMode);
	CreateDesc.RasterizerState.CullMode = GetCullMode(Desc.RasterizationState.CullMode);
	CreateDesc.RasterizerState.FrontCounterClockwise = Desc.RasterizationState.FrontFace == ERHIFrontFace::Counterclockwise;
	CreateDesc.RasterizerState.DepthBias = static_cast<INT>(Desc.RasterizationState.DepthBias);
	CreateDesc.RasterizerState.DepthBiasClamp = Desc.RasterizationState.DepthBiasClamp;
	CreateDesc.RasterizerState.SlopeScaledDepthBias = Desc.RasterizationState.DepthBiasSlope;
	CreateDesc.RasterizerState.DepthClipEnable = !Desc.RasterizationState.EnableDepthClamp;
	CreateDesc.RasterizerState.MultisampleEnable = Desc.MultisampleState.SampleCount > ERHISampleCount::Sample_1_Bit;
	CreateDesc.RasterizerState.AntialiasedLineEnable = FALSE;
	CreateDesc.RasterizerState.ForcedSampleCount = 0u;
	CreateDesc.RasterizerState.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;

	CreateDesc.DepthStencilState.DepthEnable = Desc.DepthStencilState.EnableDepth;
	CreateDesc.DepthStencilState.DepthWriteMask = Desc.DepthStencilState.EnableDepth && Desc.DepthStencilState.EnableDepthWrite
		? D3D12_DEPTH_WRITE_MASK_ALL
		: D3D12_DEPTH_WRITE_MASK_ZERO;
	CreateDesc.DepthStencilState.DepthFunc = GetCompareFunc(Desc.DepthStencilState.DepthCompareFunc);
	CreateDesc.DepthStencilState.StencilEnable = Desc.DepthStencilState.EnableStencil;
	CreateDesc.DepthStencilState.StencilReadMask = Desc.DepthStencilState.StencilReadMask;
	CreateDesc.DepthStencilState.StencilWriteMask = Desc.DepthStencilState.StencilWriteMask;
	CreateDesc.DepthStencilState.FrontFace.StencilFailOp = GetStencilOp(Desc.DepthStencilState.FrontFaceStencil.FailOp);
	CreateDesc.DepthStencilState.FrontFace.StencilDepthFailOp = GetStencilOp(Desc.DepthStencilState.FrontFaceStencil.DepthFailOp);
	CreateDesc.DepthStencilState.FrontFace.StencilPassOp = GetStencilOp(Desc.DepthStencilState.FrontFaceStencil.PassOp);
	CreateDesc.DepthStencilState.FrontFace.StencilFunc = GetCompareFunc(Desc.DepthStencilState.FrontFaceStencil.CompareFunc);
	CreateDesc.DepthStencilState.BackFace.StencilFailOp = GetStencilOp(Desc.DepthStencilState.BackFaceStencil.FailOp);
	CreateDesc.DepthStencilState.BackFace.StencilDepthFailOp = GetStencilOp(Desc.DepthStencilState.BackFaceStencil.DepthFailOp);
	CreateDesc.DepthStencilState.BackFace.StencilPassOp = GetStencilOp(Desc.DepthStencilState.BackFaceStencil.PassOp);
	CreateDesc.DepthStencilState.BackFace.StencilFunc = GetCompareFunc(Desc.DepthStencilState.BackFaceStencil.CompareFunc);

	CreateDesc.InputLayout = InputLayoutDesc;
	CreateDesc.IBStripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;
	CreateDesc.PrimitiveTopologyType = GetPrimitiveTopologyType(Desc.PrimitiveTopology);
	CreateDesc.NumRenderTargets = static_cast<UINT>(std::min<size_t>(Desc.RenderPass.GetNumColorAttachments(), ERHILimitations::MaxRenderTargets));
	for (uint32_t Index = 0u; Index < CreateDesc.NumRenderTargets; ++Index)
	{
		CreateDesc.RTVFormats[Index] = GetFormat(Desc.RenderPass.ColorAttachments[Index].Format);
	}
	if (Desc.RenderPass.HasDepthStencil())
	{
		CreateDesc.DSVFormat = GetFormat(Desc.RenderPass.DepthStencilAttachment.Format);
	}
	CreateDesc.SampleDesc.Count = static_cast<UINT>(Desc.MultisampleState.SampleCount);
	CreateDesc.SampleDesc.Quality = 0u;
	CreateDesc.NodeMask = 0u;
	CreateDesc.Flags = D3D12_PIPELINE_STATE_FLAG_NONE;

	VERIFY_D3D12(Device->CreateGraphicsPipelineState(&CreateDesc, IID_PPV_ARGS(Reference())));
	SetDebugName(Desc.Shaders[ERHIShaderStage::Vertex] ? Desc.Shaders[ERHIShaderStage::Vertex]->GetStem() : "D3D12 Graphics Pipeline");
}

void D3D12GraphicsPipelineState::Bind(ID3D12GraphicsCommandList* CommandList) const
{
	assert(CommandList);

	ID3D12DescriptorHeap* Heaps[2]{};
	UINT HeapCount = 0u;
	if (DescriptorHeap)
	{
		Heaps[HeapCount++] = DescriptorHeap;
	}
	if (SamplerHeap)
	{
		Heaps[HeapCount++] = SamplerHeap;
	}
	if (HeapCount > 0u)
	{
		CommandList->SetDescriptorHeaps(HeapCount, Heaps);
	}

	CommandList->SetGraphicsRootSignature(RootSignature.GetNative());
	CommandList->SetPipelineState(GetNative());

	if (RootParameterCbv != ~0u)
	{
		CommandList->SetGraphicsRootDescriptorTable(RootParameterCbv, CbvTable);
	}
	if (RootParameterSrv != ~0u)
	{
		CommandList->SetGraphicsRootDescriptorTable(RootParameterSrv, SrvTable);
	}
	if (RootParameterUav != ~0u)
	{
		CommandList->SetGraphicsRootDescriptorTable(RootParameterUav, UavTable);
	}
	if (RootParameterSampler != ~0u)
	{
		CommandList->SetGraphicsRootDescriptorTable(RootParameterSampler, SamplerTableView);
	}
}

void D3D12GraphicsPipelineState::SetRootConstants(ID3D12GraphicsCommandList* CommandList, const ERHIShaderStage Stage, const void* Data, const size_t Size, const size_t Offset) const
{
	(void)Stage;
	if (RootParameterConstants == ~0u || !CommandList || !Data)
	{
		return;
	}

	const size_t End = Offset + Size;
	assert((Offset % 4u) == 0u && (Size % 4u) == 0u && End <= static_cast<size_t>(NumConstantDwords) * 4u);
	CommandList->SetGraphicsRoot32BitConstants(
		RootParameterConstants,
		static_cast<UINT>(Size / 4u),
		Data,
		static_cast<UINT>(Offset / 4u));
}

uint32_t D3D12GraphicsPipelineState::GetVertexStride(const uint32_t Slot) const
{
	return Slot < VertexStrides.size() ? VertexStrides[Slot] : 0u;
}

D3D12GraphicsPipeline::D3D12GraphicsPipeline(const D3D12Device& Device, const RHIGraphicsPipelineDesc& Desc)
	: RHIGraphicsPipeline(Desc)
{
	PipelineState = std::make_shared<D3D12GraphicsPipelineState>(Device, Desc);
}

const D3D12GraphicsPipelineState* D3D12GraphicsPipeline::GetState() const
{
	return static_cast<const D3D12GraphicsPipelineState*>(GetPipelineState());
}

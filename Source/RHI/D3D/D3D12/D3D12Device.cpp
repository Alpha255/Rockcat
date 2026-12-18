#include "RHI/D3D/D3D12/D3D12Device.h"
#include "RHI/D3D/D3D12/D3D12Buffer.h"
#include "RHI/D3D/D3D12/D3D12CommandListContext.h"
#include "RHI/D3D/D3D12/D3D12CommandQueue.h"
#include "RHI/D3D/D3D12/D3D12Descriptor.h"
#include "RHI/D3D/D3D12/D3D12Pipeline.h"
#include "RHI/D3D/D3D12/D3D12Shader.h"
#include "RHI/D3D/D3D12/D3D12Swapchain.h"
#include "RHI/D3D/D3D12/D3D12Texture.h"
#include "Rendering/RHI/RHIUploadManager.h"
#include "Core/SpdLogging.h"

namespace
{
	const char* GetFeatureLevelName(const D3D_FEATURE_LEVEL Level)
	{
		switch (Level)
		{
		case D3D_FEATURE_LEVEL_9_1:  return "9.1";
		case D3D_FEATURE_LEVEL_9_2:  return "9.2";
		case D3D_FEATURE_LEVEL_9_3:  return "9.3";
		case D3D_FEATURE_LEVEL_10_0: return "10.0";
		case D3D_FEATURE_LEVEL_10_1: return "10.1";
		case D3D_FEATURE_LEVEL_11_0: return "11.0";
		case D3D_FEATURE_LEVEL_11_1: return "11.1";
		case D3D_FEATURE_LEVEL_12_0: return "12.0";
		case D3D_FEATURE_LEVEL_12_1: return "12.1";
		case D3D_FEATURE_LEVEL_12_2: return "12.2";
		default: return "Unknown";
		}
	}
}

D3D12Device::D3D12Device(const DxgiFactory& InFactory)
	: Adapter(std::make_unique<DxgiAdapter>(InFactory))
	, Factory(&InFactory)
{
	assert(Adapter->IsValid());

	static const D3D_FEATURE_LEVEL FeatureLevels[]
	{
		D3D_FEATURE_LEVEL_12_2,
		D3D_FEATURE_LEVEL_12_1,
		D3D_FEATURE_LEVEL_12_0,
		D3D_FEATURE_LEVEL_11_0,
		D3D_FEATURE_LEVEL_10_1,
		D3D_FEATURE_LEVEL_10_0,
		D3D_FEATURE_LEVEL_9_3,
		D3D_FEATURE_LEVEL_9_2,
		D3D_FEATURE_LEVEL_9_1
	};

	for (const D3D_FEATURE_LEVEL Level : FeatureLevels)
	{
		if (SUCCEEDED(D3D12CreateDevice(Adapter->GetNative(), Level, IID_PPV_ARGS(Reference()))))
		{
			FeatureLevel = Level;
			break;
		}
	}

	if (!IsValid())
	{
		LOG_ERROR(LogD3D12, "Failed to create D3D12 device");
		assert(0);
		return;
	}

	DXGI_ADAPTER_DESC AdapterDesc{};
	VERIFY_D3D12(Adapter->GetNative()->GetDesc(&AdapterDesc));
	const string AdapterName = string::from_wide(AdapterDesc.Description);
	LOG_INFO(LogD3D12, "Created D3D12 device on adapter: \"{}\", DeviceID = {}. Feature Level = {}", AdapterName.c_str(), AdapterDesc.DeviceId, GetFeatureLevelName(FeatureLevel));
	SetDebugName("D3D12 Device");

	const uint32_t DescriptorCounts[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES]
	{
		512u,   /// CBV_SRV_UAV
		256u,   /// Sampler
		256u,   /// RTV
		256u,   /// DSV
	};
	for (uint32_t HeapType = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV; HeapType < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; ++HeapType)
	{
		const bool bShaderVisible = HeapType == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV || HeapType == D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER;
		DescriptorAllocators[HeapType] = std::make_unique<D3D12DescriptorAllocator>(*this, static_cast<D3D12_DESCRIPTOR_HEAP_TYPE>(HeapType), DescriptorCounts[HeapType], bShaderVisible);
	}
	StorageDescriptorAllocators[D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV] = std::make_unique<D3D12DescriptorAllocator>(*this, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, DescriptorCounts[D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV], false);
	StorageDescriptorAllocators[D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER] = std::make_unique<D3D12DescriptorAllocator>(*this, D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, DescriptorCounts[D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER], false);

	Queues[static_cast<size_t>(ERHIDeviceQueue::Graphics)] = std::make_unique<D3D12CommandQueue>(*this, ERHIDeviceQueue::Graphics);

	auto GraphicsContext = std::make_shared<D3D12CommandListContext>(*this, *GetCommandQueue(ERHIDeviceQueue::Graphics));
	ImmediateCmdListContexts.fill(GraphicsContext);

	auto CreateCommandSignature = [this](D3DHwResource<ID3D12CommandSignature>& Signature, D3D12_INDIRECT_ARGUMENT_TYPE Type, UINT Stride)
	{
		D3D12_INDIRECT_ARGUMENT_DESC ArgumentDesc{};
		ArgumentDesc.Type = Type;

		D3D12_COMMAND_SIGNATURE_DESC SignatureDesc{};
		SignatureDesc.ByteStride = Stride;
		SignatureDesc.NumArgumentDescs = 1u;
		SignatureDesc.pArgumentDescs = &ArgumentDesc;
		SignatureDesc.NodeMask = 0u;

		VERIFY_D3D12(GetNative()->CreateCommandSignature(&SignatureDesc, nullptr, IID_PPV_ARGS(Signature.Reference())));
	};
	CreateCommandSignature(DrawSignature, D3D12_INDIRECT_ARGUMENT_TYPE_DRAW, sizeof(D3D12_DRAW_ARGUMENTS));
	CreateCommandSignature(DrawIndexedSignature, D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED, sizeof(D3D12_DRAW_INDEXED_ARGUMENTS));
	CreateCommandSignature(DispatchSignature, D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH, sizeof(D3D12_DISPATCH_ARGUMENTS));

	SetupCapabilities();

	RHIUploadManager::Create(*this);
}

D3D12Device::~D3D12Device()
{
	if (GetNative())
	{
		WaitIdle();
	}

	RHIUploadManager::Destroy();

	while (!ThreadedCmdListContexts.empty())
	{
		ThreadedCmdListContexts.pop();
	}
	for (auto& Context : ImmediateCmdListContexts)
	{
		Context.reset();
	}
	for (auto& Queue : Queues)
	{
		Queue.reset();
	}
}

void D3D12Device::WaitIdle() const
{
	if (Queues[static_cast<size_t>(ERHIDeviceQueue::Graphics)])
	{
		Queues[static_cast<size_t>(ERHIDeviceQueue::Graphics)]->WaitIdle();
	}
}

RHIShaderPtr D3D12Device::CreateShader(const RHIShaderDesc& Desc) const
{
	return std::make_shared<D3D12Shader>(Desc);
}

RHITexturePtr D3D12Device::CreateTexture(const RHITextureDesc& Desc) const
{
	return std::make_shared<D3D12Texture>(*this, Desc);
}

RHIInputLayoutPtr D3D12Device::CreateInputLayout(const RHIInputLayoutDesc& Desc) const
{
	return std::make_shared<D3D12InputLayout>(Desc);
}

RHIFrameBufferPtr D3D12Device::CreateFrameBuffer(const RHIFrameBufferDesc& Desc) const
{
	return std::make_shared<D3D12FrameBuffer>(Desc);
}

RHIGraphicsPipelinePtr D3D12Device::CreateGraphicsPipeline(const RHIGraphicsPipelineDesc& Desc) const
{
	return std::make_shared<D3D12GraphicsPipeline>(*this, Desc);
}

RHIPipelineStatePtr D3D12Device::CreatePipelineState(const RHIGraphicsPipelineDesc& Desc) const
{
	return std::make_shared<D3D12GraphicsPipelineState>(*this, Desc);
}

RHIBufferPtr D3D12Device::CreateBuffer(const RHIBufferDesc& Desc) const
{
	return std::make_shared<D3D12Buffer>(*this, Desc);
}

RHISamplerPtr D3D12Device::CreateSampler(const RHISamplerDesc& Desc) const
{
	return std::make_shared<D3D12Sampler>(*this, Desc);
}

RHISwapchainPtr D3D12Device::CreateSwapchain(const RHISwapchainDesc& Desc) const
{
	assert(Factory);
	return std::make_shared<D3D12Swapchain>(*this, *Factory, Desc);
}

RHICommandListContext* D3D12Device::GetImmediateCommandListContext(const ERHIDeviceQueue Queue)
{
	const size_t QueueIndex = static_cast<size_t>(Queue);
	assert(QueueIndex < ImmediateCmdListContexts.size());
	return ImmediateCmdListContexts[QueueIndex].get();
}

RHICommandListContextPtr D3D12Device::AcquireDeferredCommandListContext()
{
	std::lock_guard Locker(CmdListContextLock);

	if (!ThreadedCmdListContexts.empty())
	{
		auto CommandListContext = ThreadedCmdListContexts.front();
		ThreadedCmdListContexts.pop();
		return CommandListContext;
	}

	return std::make_shared<D3D12CommandListContext>(*this, *GetCommandQueue(ERHIDeviceQueue::Graphics));
}

void D3D12Device::ReleaseDeferredCommandListContext(RHICommandListContextPtr& CmdListContext)
{
	std::lock_guard Locker(CmdListContextLock);
	ThreadedCmdListContexts.push(CmdListContext);
	CmdListContext.reset();
}

D3D12CommandQueue* D3D12Device::GetCommandQueue(const ERHIDeviceQueue Queue) const
{
	const size_t QueueIndex = static_cast<size_t>(Queue);
	if (QueueIndex < Queues.size() && Queues[QueueIndex])
	{
		return Queues[QueueIndex].get();
	}

	return Queues[static_cast<size_t>(ERHIDeviceQueue::Graphics)].get();
}

D3D12DescriptorAllocator* D3D12Device::GetDescriptorAllocator(const D3D12_DESCRIPTOR_HEAP_TYPE Type) const
{
	assert(Type < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES);
	return DescriptorAllocators[Type].get();
}

D3D12DescriptorAllocator* D3D12Device::GetStorageDescriptorAllocator(const D3D12_DESCRIPTOR_HEAP_TYPE Type) const
{
	assert(Type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV || Type == D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
	return StorageDescriptorAllocators[Type].get();
}

void D3D12Device::SetupCapabilities()
{
	Capabilities.MaxTextureDimension1D = D3D12_REQ_TEXTURE1D_U_DIMENSION;
	Capabilities.MaxTextureDimension2D = D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION;
	Capabilities.MaxTextureDimension3D = D3D12_REQ_TEXTURE3D_U_V_OR_W_DIMENSION;
	Capabilities.MaxTextureDimensionCube = D3D12_REQ_TEXTURECUBE_DIMENSION;
	Capabilities.MaxTextureArrayLayers = D3D12_REQ_TEXTURE2D_ARRAY_AXIS_DIMENSION;
	Capabilities.MaxInputBindings = 32u;
	Capabilities.MaxInputAttributes = 32u;
	Capabilities.MaxComputeWorkGroupCountX = D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION;
	Capabilities.MaxComputeWorkGroupCountY = D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION;
	Capabilities.MaxComputeWorkGroupCountZ = D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION;
	Capabilities.MaxViewports = D3D12_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
	Capabilities.MaxFrameBufferWidth = 16384u;
	Capabilities.MaxFrameBufferHeight = 16384u;
	Capabilities.MaxFrameBufferLayers = D3D12_REQ_TEXTURE2D_ARRAY_AXIS_DIMENSION;
	Capabilities.MaxColorAttachments = D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT;
	Capabilities.MaxDrawIndexedIndexValue = UINT32_MAX;
	Capabilities.MaxDrawIndirectNum = 1u;
	Capabilities.MaxSamplersPerStage = D3D12_COMMONSHADER_SAMPLER_SLOT_COUNT;
	Capabilities.MaxResourcesPerStage = D3D12_COMMONSHADER_INPUT_RESOURCE_REGISTER_COUNT;
	Capabilities.MaxDescriptorSets = 2u;
	Capabilities.MaxSamplerAnisotropy = 16.0f;
	Capabilities.SupportsAsyncCompute = false;
	Capabilities.SupportsTransferQueue = false;
}

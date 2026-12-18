#pragma once

#include "Rendering/RHI/RHIDevice.h"
#include "RHI/D3D/D3D12/D3D12Async.h"
#include "RHI/D3D/D3D12/D3D12Types.h"

#include <array>
#include <queue>

class D3D12CommandQueue;
class D3D12DescriptorAllocator;

class D3D12Device final : public D3DHwResource<ID3D12Device>, public RHIDevice
{
public:
	D3D12Device(const DxgiFactory& InFactory);
	~D3D12Device();

	ERHIDeviceType GetType() const override final { return ERHIDeviceType::D3D12; }

	void WaitIdle() const override final;

	RHIShaderPtr CreateShader(const RHIShaderDesc& Desc) const override final;
	RHITexturePtr CreateTexture(const RHITextureDesc& Desc) const override final;
	RHIInputLayoutPtr CreateInputLayout(const RHIInputLayoutDesc& Desc) const override final;
	RHIFrameBufferPtr CreateFrameBuffer(const RHIFrameBufferDesc& Desc) const override final;
	RHIGraphicsPipelinePtr CreateGraphicsPipeline(const RHIGraphicsPipelineDesc& Desc) const override final;
	RHIPipelineStatePtr CreatePipelineState(const RHIGraphicsPipelineDesc& Desc) const override final;
	RHIBufferPtr CreateBuffer(const RHIBufferDesc& Desc) const override final;
	RHISamplerPtr CreateSampler(const RHISamplerDesc& Desc) const override final;
	RHISwapchainPtr CreateSwapchain(const RHISwapchainDesc& Desc) const override final;

	RHICommandListContext* GetImmediateCommandListContext(ERHIDeviceQueue Queue) override final;
	RHICommandListContextPtr AcquireDeferredCommandListContext() override final;
	void ReleaseDeferredCommandListContext(RHICommandListContextPtr& CmdListContext) override final;

	D3D12CommandQueue* GetCommandQueue(ERHIDeviceQueue Queue) const;
	D3D12DescriptorAllocator* GetDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE Type) const;
	D3D12DescriptorAllocator* GetStorageDescriptorAllocator(D3D12_DESCRIPTOR_HEAP_TYPE Type) const;

	ID3D12CommandSignature* GetDrawCommandSignature() const { return DrawSignature.GetNative(); }
	ID3D12CommandSignature* GetDrawIndexedCommandSignature() const { return DrawIndexedSignature.GetNative(); }
	ID3D12CommandSignature* GetDispatchCommandSignature() const { return DispatchSignature.GetNative(); }

	D3D_FEATURE_LEVEL GetFeatureLevel() const { return FeatureLevel; }
protected:
	void SetupCapabilities() override final;
private:
	std::unique_ptr<DxgiAdapter> Adapter;
	const DxgiFactory* Factory = nullptr;

	std::array<std::unique_ptr<D3D12CommandQueue>, static_cast<size_t>(ERHIDeviceQueue::Num)> Queues;
	std::array<std::shared_ptr<RHICommandListContext>, static_cast<size_t>(ERHIDeviceQueue::Num)> ImmediateCmdListContexts;
	std::queue<std::shared_ptr<RHICommandListContext>> ThreadedCmdListContexts;

	std::array<std::unique_ptr<D3D12DescriptorAllocator>, D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES> DescriptorAllocators;
	std::array<std::unique_ptr<D3D12DescriptorAllocator>, D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES> StorageDescriptorAllocators;

	D3DHwResource<ID3D12CommandSignature> DrawSignature;
	D3DHwResource<ID3D12CommandSignature> DrawIndexedSignature;
	D3DHwResource<ID3D12CommandSignature> DispatchSignature;

	D3D_FEATURE_LEVEL FeatureLevel = D3D_FEATURE_LEVEL_1_0_CORE;
};

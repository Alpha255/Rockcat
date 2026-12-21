#pragma once

#include "Rendering/RHI/RHISwapchain.h"
#include "RHI/D3D12/DXGIInterface.h"

class D3D12Swapchain final : public D3DHwResource<IDXGISwapChain3>, public RHISwapchain
{
public:
	D3D12Swapchain(const class D3D12Device& Device, const DxgiFactory& Factory, const RHISwapchainDesc& Desc);

	~D3D12Swapchain();

	void Resize(uint32_t InWidth, uint32_t InHeight) override final;
	void Present() override final;
	void AdvanceFrame() override final;
	void TransitionToPresent(class RHICommandBuffer* CommandBuffer) override final;
protected:
private:
	void CreateBackBufferTextures();

	const class D3D12Device& Device;
	DXGI_FORMAT ColorFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
	UINT SwapChainFlags = 0u;
	uint32_t BufferCount = 3u;
	bool AllowTearing = false;
};

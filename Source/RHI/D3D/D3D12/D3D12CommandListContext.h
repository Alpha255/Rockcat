#pragma once

#include "Rendering/RHI/RHICommandListContext.h"

class D3D12CommandListContext : public RHICommandListContext
{
public:
	D3D12CommandListContext(const class D3D12Device& Device, class D3D12CommandQueue& Queue);

	void SubmitUploadCommandBuffer(RHICommandBuffer* UploadCommandBuffer) override final;
protected:
	void SubmitCommandBuffer(RHICommandBuffer* CommandBuffer) override final;
	RHICommandBufferPtr AllocateCommandBuffer(ERHICommandBufferLevel Level) override final;
private:
	const class D3D12Device& Device;
	class D3D12CommandQueue& Queue;
};

#include "RHI/D3D/D3D12/D3D12CommandList.h"
#include "RHI/D3D/D3D12/D3D12Buffer.h"
#include "RHI/D3D/D3D12/D3D12Device.h"
#include "RHI/D3D/D3D12/D3D12Pipeline.h"
#include "RHI/D3D/D3D12/D3D12Texture.h"

#include <cstring>

namespace
{
	D3D12_RESOURCE_BARRIER MakeTransitionBarrier(ID3D12Resource* Resource, const D3D12_RESOURCE_STATES Before, const D3D12_RESOURCE_STATES After)
	{
		D3D12_RESOURCE_BARRIER Barrier{};
		Barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		Barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
		Barrier.Transition.pResource = Resource;
		Barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		Barrier.Transition.StateBefore = Before;
		Barrier.Transition.StateAfter = After;
		return Barrier;
	}

	uint32_t GetMipWidth(const uint32_t Width, const uint32_t MipLevel)
	{
		return std::max(1u, Width >> MipLevel);
	}

	uint32_t GetMipHeight(const uint32_t Height, const uint32_t MipLevel)
	{
		return std::max(1u, Height >> MipLevel);
	}

	uint32_t GetMipDepth(const uint32_t Depth, const uint32_t MipLevel)
	{
		return std::max(1u, Depth >> MipLevel);
	}
}

D3D12CommandList::D3D12CommandList(const D3D12Device& InDevice, const ERHIDeviceQueue InQueueType, const ERHICommandBufferLevel Level)
	: Device(InDevice)
	, QueueType(InQueueType)
	, RHICommandBuffer(Level)
	, Fence(InDevice)
{
	D3D12_COMMAND_LIST_TYPE Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	if (Level == ERHICommandBufferLevel::Secondary)
	{
		Type = D3D12_COMMAND_LIST_TYPE_BUNDLE;
	}
	else
	{
		switch (QueueType)
		{
		case ERHIDeviceQueue::Graphics:
			Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
			break;
		case ERHIDeviceQueue::Transfer:
			Type = D3D12_COMMAND_LIST_TYPE_COPY;
			break;
		case ERHIDeviceQueue::Compute:
			Type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
			break;
		default:
			assert(false);
			break;
		}
	}

	VERIFY_D3D12(Device->CreateCommandAllocator(Type, IID_PPV_ARGS(Allocator.Reference())));
	VERIFY_D3D12(Device->CreateCommandList(0u, Type, Allocator.GetNative(), nullptr, IID_PPV_ARGS(Reference())));
	VERIFY_D3D12(GetNative()->Close());
	SetStatus(EStatus::Initial);
}

D3D12CommandList::~D3D12CommandList()
{
	UploadBuffers.clear();
}

void D3D12CommandList::Begin()
{
	assert(IsReady());

	UploadBuffers.clear();
	CurrentPipelineState = nullptr;
	VertexStrides.fill(0u);

	VERIFY_D3D12(Allocator->Reset());
	VERIFY_D3D12(GetNative()->Reset(Allocator.GetNative(), nullptr));

	SetStatus(EStatus::Recording);
}

void D3D12CommandList::End()
{
	assert(IsRecording());

	VERIFY_D3D12(GetNative()->Close());
	SetStatus(EStatus::Ended);
}

void D3D12CommandList::Reset()
{
	assert(!IsRecording());

	SetStatus(EStatus::Initial);
}

void D3D12CommandList::RefreshStatus()
{
	if (IsSubmitted() && SubmittedFenceValue && Fence.GetCompletedValue() >= SubmittedFenceValue)
	{
		SubmittedFenceValue = 0u;
		FenceSignaledCounter.fetch_add(1u, std::memory_order_relaxed);
		SetStatus(EStatus::NeedReset);
	}
}

void D3D12CommandList::BeginDebugMarker(const char* Name, const Math::Color& Color)
{
	(void)Color;
	if (Name)
	{
		GetNative()->BeginEvent(0u, Name, static_cast<UINT>(std::strlen(Name) + 1u));
	}
}

void D3D12CommandList::EndDebugMarker()
{
	GetNative()->EndEvent();
}

void D3D12CommandList::SetVertexBuffer(const RHIBuffer* Buffer, const uint32_t StartSlot, const size_t Offset)
{
	assert(IsRecording() && Buffer && StartSlot < ERHILimitations::MaxVertexStreams);

	auto D3D12BufferPtr = static_cast<const D3D12Buffer*>(Buffer);
	TransitionBuffer(D3D12BufferPtr, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);

	D3D12_VERTEX_BUFFER_VIEW BufferView{};
	BufferView.BufferLocation = D3D12BufferPtr->GetGpuVirtualAddress() + Offset;
	BufferView.SizeInBytes = static_cast<UINT>(D3D12BufferPtr->GetSize() - Offset);
	BufferView.StrideInBytes = VertexStrides[StartSlot];
	GetNative()->IASetVertexBuffers(StartSlot, 1u, &BufferView);
}

void D3D12CommandList::SetVertexStream(const uint32_t StartSlot, const RHIVertexStream& VertexStream)
{
	for (uint32_t Index = 0u; Index < static_cast<uint32_t>(VertexStream.VertexBuffers.size()); ++Index)
	{
		const RHIVertexBuffer& VertexBuffer = VertexStream.VertexBuffers[Index];
		SetVertexBuffer(VertexBuffer.Buffer, StartSlot + Index, VertexBuffer.Offset);
	}
}

void D3D12CommandList::SetIndexBuffer(const RHIBuffer* Buffer, const size_t Offset, const ERHIIndexFormat Format)
{
	assert(IsRecording() && Buffer);

	auto D3D12BufferPtr = static_cast<const D3D12Buffer*>(Buffer);
	TransitionBuffer(D3D12BufferPtr, D3D12_RESOURCE_STATE_INDEX_BUFFER);

	D3D12_INDEX_BUFFER_VIEW BufferView{};
	BufferView.BufferLocation = D3D12BufferPtr->GetGpuVirtualAddress() + Offset;
	BufferView.SizeInBytes = static_cast<UINT>(D3D12BufferPtr->GetSize() - Offset);
	BufferView.Format = Format == ERHIIndexFormat::UInt32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
	GetNative()->IASetIndexBuffer(&BufferView);
}

void D3D12CommandList::SetPrimitiveTopology(const ERHIPrimitiveTopology Topology)
{
	assert(IsRecording());
	GetNative()->IASetPrimitiveTopology(::GetPrimitiveTopology(Topology));
}

void D3D12CommandList::Draw(const uint32_t VertexCount, const uint32_t FirstVertex)
{
	assert(IsRecording());
	GetNative()->DrawInstanced(VertexCount, 1u, FirstVertex, 0u);
}

void D3D12CommandList::DrawInstanced(const uint32_t VertexCount, const uint32_t InstanceCount, const uint32_t FirstVertex, const uint32_t FirstInstance)
{
	assert(IsRecording());
	GetNative()->DrawInstanced(VertexCount, InstanceCount, FirstVertex, FirstInstance);
}

void D3D12CommandList::DrawIndirect(const RHIBuffer* IndirectBuffer, const size_t Offset, const uint32_t DrawCount, const uint32_t Stride)
{
	assert(IsRecording() && IndirectBuffer);
	assert(Stride == sizeof(D3D12_DRAW_ARGUMENTS));

	auto D3D12BufferPtr = static_cast<const D3D12Buffer*>(IndirectBuffer);
	TransitionBuffer(D3D12BufferPtr, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
	GetNative()->ExecuteIndirect(Device.GetDrawCommandSignature(), DrawCount, D3D12BufferPtr->GetNative(), Offset, nullptr, 0u);
}

void D3D12CommandList::DrawIndexed(const uint32_t IndexCount, const uint32_t FirstIndex, const int32_t VertexOffset)
{
	assert(IsRecording());
	GetNative()->DrawIndexedInstanced(IndexCount, 1u, FirstIndex, VertexOffset, 0u);
}

void D3D12CommandList::DrawIndexedInstanced(const uint32_t IndexCount, const uint32_t InstanceCount, const uint32_t FirstIndex, const int32_t VertexOffset, const uint32_t FirstInstance)
{
	assert(IsRecording());
	GetNative()->DrawIndexedInstanced(IndexCount, InstanceCount, FirstIndex, VertexOffset, FirstInstance);
}

void D3D12CommandList::DrawIndexedIndirect(const RHIBuffer* IndirectBuffer, const size_t Offset, const uint32_t DrawCount, const uint32_t Stride)
{
	assert(IsRecording() && IndirectBuffer);
	assert(Stride == sizeof(D3D12_DRAW_INDEXED_ARGUMENTS));

	auto D3D12BufferPtr = static_cast<const D3D12Buffer*>(IndirectBuffer);
	TransitionBuffer(D3D12BufferPtr, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
	GetNative()->ExecuteIndirect(Device.GetDrawIndexedCommandSignature(), DrawCount, D3D12BufferPtr->GetNative(), Offset, nullptr, 0u);
}

void D3D12CommandList::Dispatch(const uint32_t GroupX, const uint32_t GroupY, const uint32_t GroupZ)
{
	assert(IsRecording());
	GetNative()->Dispatch(GroupX, GroupY, GroupZ);
}

void D3D12CommandList::DispatchIndirect(const RHIBuffer* IndirectBuffer, const size_t Offset)
{
	assert(IsRecording() && IndirectBuffer);

	auto D3D12BufferPtr = static_cast<const D3D12Buffer*>(IndirectBuffer);
	TransitionBuffer(D3D12BufferPtr, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
	GetNative()->ExecuteIndirect(Device.GetDispatchCommandSignature(), 1u, D3D12BufferPtr->GetNative(), Offset, nullptr, 0u);
}

void D3D12CommandList::PushConstants(const ERHIShaderStage Stage, const RHIBuffer* ConstantsBuffer, const void* Data, const size_t Size, const size_t Offset)
{
	(void)ConstantsBuffer;
	assert(IsRecording() && Data && Size && (Offset % 4u) == 0u && (Size % 4u) == 0u);

	if (CurrentPipelineState)
	{
		CurrentPipelineState->SetRootConstants(GetNative(), Stage, Data, Size, Offset);
	}
}

void D3D12CommandList::SetGraphicsPipeline(const RHIGraphicsPipeline* GraphicsPipeline)
{
	assert(IsRecording() && GraphicsPipeline);

	auto D3D12Pipeline = static_cast<const D3D12GraphicsPipeline*>(GraphicsPipeline);
	const D3D12GraphicsPipelineState* PipelineState = D3D12Pipeline->GetState();
	assert(PipelineState);

	PipelineState->Bind(GetNative());
	CurrentPipelineState = PipelineState;
	VertexStrides = PipelineState->GetVertexStrides();
}

void D3D12CommandList::BeginRenderPass(const RHIFrameBuffer* FrameBuffer)
{
	assert(IsRecording() && FrameBuffer);

	auto D3D12FrameBufferPtr = static_cast<const D3D12FrameBuffer*>(FrameBuffer);
	const RHIFrameBufferDesc& FrameBufferDesc = D3D12FrameBufferPtr->GetDesc();

	D3D12_CPU_DESCRIPTOR_HANDLE RenderTargets[ERHILimitations::MaxRenderTargets]{};
	UINT NumRenderTargets = 0u;
	for (const RHIFrameBufferDesc::RHIAttachment& Attachment : FrameBufferDesc.ColorAttachments)
	{
		auto ColorTexture = static_cast<const D3D12Texture*>(Attachment.Texture);
		assert(ColorTexture && ColorTexture->HasRTV());
		TransitionTexture(ColorTexture, D3D12_RESOURCE_STATE_RENDER_TARGET);
		RenderTargets[NumRenderTargets++] = ColorTexture->GetRTV();
	}

	D3D12_CPU_DESCRIPTOR_HANDLE DepthStencilView{};
	D3D12_CPU_DESCRIPTOR_HANDLE* DepthStencilViewPtr = nullptr;
	if (FrameBufferDesc.HasDepthStencil())
	{
		auto DepthTexture = static_cast<const D3D12Texture*>(FrameBufferDesc.DepthStencilAttachment.Texture);
		assert(DepthTexture && DepthTexture->HasDSV());
		TransitionTexture(DepthTexture, D3D12_RESOURCE_STATE_DEPTH_WRITE);
		DepthStencilView = DepthTexture->GetDSV();
		DepthStencilViewPtr = &DepthStencilView;
	}

	GetNative()->OMSetRenderTargets(NumRenderTargets, NumRenderTargets > 0u ? RenderTargets : nullptr, FALSE, DepthStencilViewPtr);
}

void D3D12CommandList::EndRenderPass()
{
	assert(IsRecording());
	GetNative()->OMSetRenderTargets(0u, nullptr, FALSE, nullptr);
}

void D3D12CommandList::ClearColorTexture(const RHITexture* Texture, const Math::Color& ClearColor)
{
	assert(IsRecording() && Texture);

	auto D3D12TexturePtr = static_cast<const D3D12Texture*>(Texture);
	assert(D3D12TexturePtr->HasRTV());

	TransitionTexture(D3D12TexturePtr, D3D12_RESOURCE_STATE_RENDER_TARGET);
	const float Color[4] = { ClearColor.x, ClearColor.y, ClearColor.z, ClearColor.w };
	GetNative()->ClearRenderTargetView(D3D12TexturePtr->GetRTV(), Color, 0u, nullptr);
}

void D3D12CommandList::ClearDepthStencilTexture(const RHITexture* Texture, const bool ClearDepth, const bool ClearStencil, const float Depth, const uint8_t Stencil)
{
	assert(IsRecording() && Texture);

	auto D3D12TexturePtr = static_cast<const D3D12Texture*>(Texture);
	assert(D3D12TexturePtr->HasDSV());

	TransitionTexture(D3D12TexturePtr, D3D12_RESOURCE_STATE_DEPTH_WRITE);
	D3D12_CLEAR_FLAGS Flags = static_cast<D3D12_CLEAR_FLAGS>(0u);
	if (ClearDepth)
	{
		Flags |= D3D12_CLEAR_FLAG_DEPTH;
	}
	if (ClearStencil)
	{
		Flags |= D3D12_CLEAR_FLAG_STENCIL;
	}
	GetNative()->ClearDepthStencilView(D3D12TexturePtr->GetDSV(), Flags, Depth, Stencil, 0u, nullptr);
}

void D3D12CommandList::WriteBuffer(const RHIBuffer* Buffer, const RHIBuffer* StagingBuffer, const size_t Size, const size_t SrcOffset, const size_t DstOffset)
{
	assert(IsRecording() && Buffer && StagingBuffer && Size);
	assert(SrcOffset + Size <= StagingBuffer->GetSize() && DstOffset + Size <= Buffer->GetSize());

	auto D3D12Target = static_cast<const D3D12Buffer*>(Buffer);
	auto D3D12Source = static_cast<const D3D12Buffer*>(StagingBuffer);

	const D3D12_RESOURCE_STATES PreviousState = D3D12Target->GetState();
	TransitionBuffer(D3D12Target, D3D12_RESOURCE_STATE_COPY_DEST);
	GetNative()->CopyBufferRegion(
		D3D12Target->GetNative(),
		DstOffset,
		D3D12Source->GetNative(),
		SrcOffset,
		Size);

	if (PreviousState != D3D12_RESOURCE_STATE_COPY_DEST)
	{
		TransitionBuffer(D3D12Target, PreviousState);
	}
}

void D3D12CommandList::WriteTexture(const RHITexture* Texture, const RHIBuffer* StagingBuffer, const size_t Size, const uint32_t ArrayLayer, const uint32_t MipLevel, const size_t SrcOffset)
{
	assert(IsRecording() && Texture && StagingBuffer);
	(void)Size;
	CopyTextureSubresources(Texture, StagingBuffer, SrcOffset, static_cast<int32_t>(ArrayLayer), static_cast<int32_t>(MipLevel));
}

void D3D12CommandList::WriteTexture(const RHITexture* Texture, const RHIBuffer* StagingBuffer, const size_t Size, const size_t SrcOffset)
{
	assert(IsRecording() && Texture && StagingBuffer);
	(void)Size;
	CopyTextureSubresources(Texture, StagingBuffer, SrcOffset, -1, -1);
}

void D3D12CommandList::CopyTextureSubresources(const RHITexture* Texture, const RHIBuffer* StagingBuffer, const size_t SrcOffset, const int32_t ArrayLayer, const int32_t MipLevel)
{
	struct UploadRegion
	{
		uint32_t ArrayLayer = 0u;
		uint32_t MipLevel = 0u;
		uint32_t Width = 0u;
		uint32_t Height = 0u;
		uint32_t Depth = 0u;
		uint32_t NumRows = 0u;
		uint32_t TightRowPitch = 0u;
		uint32_t RowPitch = 0u;
		size_t TempOffset = 0u;
		size_t TempSize = 0u;
	};

	std::vector<UploadRegion> Regions;
	const uint32_t ArrayLayerStart = ArrayLayer < 0 ? 0u : static_cast<uint32_t>(ArrayLayer);
	const uint32_t ArrayLayerEnd = ArrayLayer < 0 ? Texture->GetNumArrayLayer() : static_cast<uint32_t>(ArrayLayer) + 1u;
	const uint32_t MipLevelStart = MipLevel < 0 ? 0u : static_cast<uint32_t>(MipLevel);
	const uint32_t MipLevelEnd = MipLevel < 0 ? Texture->GetNumMipLevel() : static_cast<uint32_t>(MipLevel) + 1u;

	for (uint32_t Layer = ArrayLayerStart; Layer < ArrayLayerEnd; ++Layer)
	{
		for (uint32_t Mip = MipLevelStart; Mip < MipLevelEnd; ++Mip)
		{
			UploadRegion Region;
			Region.ArrayLayer = Layer;
			Region.MipLevel = Mip;
			Region.Width = GetMipWidth(Texture->GetWidth(), Mip);
			Region.Height = Texture->GetDimension() == ERHITextureDimension::T_1D || Texture->GetDimension() == ERHITextureDimension::T_1D_Array
				? 1u
				: GetMipHeight(Texture->GetHeight(), Mip);
			Region.Depth = Texture->GetDimension() == ERHITextureDimension::T_3D ? GetMipDepth(Texture->GetDepth(), Mip) : 1u;

			const RHIFormatAttributes Attributes = RHI::GetFormatAttributes(Region.Width, Region.Height, Texture->GetFormat());
			Region.NumRows = static_cast<uint32_t>(Attributes.NumRows);
			Region.TightRowPitch = static_cast<uint32_t>(Attributes.RowPitch);
			Region.RowPitch = Align(Region.TightRowPitch, static_cast<uint32_t>(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
			Region.TempSize = static_cast<size_t>(Region.RowPitch) * Region.NumRows * Region.Depth;
			Regions.push_back(Region);
		}
	}

	size_t TempSize = 0u;
	for (UploadRegion& Region : Regions)
	{
		Region.TempOffset = Align(TempSize, static_cast<size_t>(D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT));
		TempSize = Region.TempOffset + Region.TempSize;
	}

	RHIBufferPtr TempBuffer;
	if (TempSize > 0u)
	{
		RHIBufferDesc TempDesc;
		TempDesc.SetSize(TempSize)
			.SetAccessFlags(ERHIDeviceAccessFlags::GpuReadCpuWrite)
			.SetName(string::format("TextureUpload-{}", Texture->GetDebugName().Get()));
		TempBuffer = Device.CreateBuffer(TempDesc);

		uint8_t* TempData = static_cast<uint8_t*>(TempBuffer->Map(ERHIMapMode::WriteOnly, TempSize, 0u));
		uint8_t* SourceData = static_cast<uint8_t*>(const_cast<RHIBuffer*>(StagingBuffer)->Map(ERHIMapMode::ReadOnly, StagingBuffer->GetSize() - SrcOffset, SrcOffset));

		size_t SourceOffset = 0u;
		for (const UploadRegion& Region : Regions)
		{
			for (uint32_t Slice = 0u; Slice < Region.Depth; ++Slice)
			{
				for (uint32_t Row = 0u; Row < Region.NumRows; ++Row)
				{
					const uint8_t* SourceRow = SourceData + SourceOffset + static_cast<size_t>(Row) * Region.TightRowPitch;
					uint8_t* DestinationRow = TempData + Region.TempOffset + (static_cast<size_t>(Slice) * Region.NumRows + Row) * Region.RowPitch;
					VERIFY(memcpy_s(DestinationRow, Region.TightRowPitch, SourceRow, Region.TightRowPitch) == 0);
				}
				SourceOffset += static_cast<size_t>(Region.TightRowPitch) * Region.NumRows;
			}
		}

		const_cast<RHIBuffer*>(StagingBuffer)->Unmap();
		TempBuffer->Unmap();
		UploadBuffers.push_back(TempBuffer);
	}

	auto D3D12TexturePtr = static_cast<const D3D12Texture*>(Texture);

	TransitionTexture(D3D12TexturePtr, D3D12_RESOURCE_STATE_COPY_DEST);

	for (const UploadRegion& Region : Regions)
	{
		D3D12_TEXTURE_COPY_LOCATION SourceLocation{};
		SourceLocation.pResource = static_cast<D3D12Buffer*>(TempBuffer.get())->GetNative();
		SourceLocation.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
		SourceLocation.PlacedFootprint.Offset = Region.TempOffset;
		SourceLocation.PlacedFootprint.Footprint.Format = ::GetFormat(Texture->GetFormat());
		SourceLocation.PlacedFootprint.Footprint.Width = Region.Width;
		SourceLocation.PlacedFootprint.Footprint.Height = Region.Height;
		SourceLocation.PlacedFootprint.Footprint.Depth = Region.Depth;
		SourceLocation.PlacedFootprint.Footprint.RowPitch = Region.RowPitch;

		D3D12_TEXTURE_COPY_LOCATION DestinationLocation{};
		DestinationLocation.pResource = const_cast<D3D12Texture*>(D3D12TexturePtr)->GetNative();
		DestinationLocation.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
		DestinationLocation.SubresourceIndex = Region.MipLevel + Region.ArrayLayer * Texture->GetNumMipLevel();

		GetNative()->CopyTextureRegion(&DestinationLocation, 0u, 0u, 0u, &SourceLocation, nullptr);
	}

	TransitionTexture(D3D12TexturePtr, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
}

void D3D12CommandList::SetViewport(const RHIViewport& Viewport)
{
	assert(IsRecording());

	D3D12_VIEWPORT D3DViewport
	{
		.TopLeftX = Viewport.LeftTop.x,
		.TopLeftY = Viewport.LeftTop.y,
		.Width = Viewport.GetWidth(),
		.Height = Viewport.GetHeight(),
		.MinDepth = Viewport.DepthRange.x,
		.MaxDepth = Viewport.DepthRange.y
	};
	GetNative()->RSSetViewports(1u, &D3DViewport);
}

void D3D12CommandList::SetViewports(const RHIViewport* Viewports, const uint32_t NumViewports)
{
	assert(IsRecording() && Viewports);

	std::vector<D3D12_VIEWPORT> D3DViewports(NumViewports);
	for (uint32_t Index = 0u; Index < NumViewports; ++Index)
	{
		const RHIViewport& Viewport = Viewports[Index];
		D3DViewports[Index] = D3D12_VIEWPORT
		{
			.TopLeftX = Viewport.LeftTop.x,
			.TopLeftY = Viewport.LeftTop.y,
			.Width = Viewport.GetWidth(),
			.Height = Viewport.GetHeight(),
			.MinDepth = Viewport.DepthRange.x,
			.MaxDepth = Viewport.DepthRange.y
		};
	}
	GetNative()->RSSetViewports(NumViewports, D3DViewports.data());
}

void D3D12CommandList::SetScissorRect(const RHIScissorRect& ScissorRect)
{
	assert(IsRecording());

	D3D12_RECT D3DRect
	{
		.left = ScissorRect.LeftTop.x,
		.top = ScissorRect.LeftTop.y,
		.right = ScissorRect.LeftTop.x + static_cast<LONG>(ScissorRect.Extent.x),
		.bottom = ScissorRect.LeftTop.y + static_cast<LONG>(ScissorRect.Extent.y)
	};
	GetNative()->RSSetScissorRects(1u, &D3DRect);
}

void D3D12CommandList::SetScissorRects(const RHIScissorRect* ScissorRects, const uint32_t NumScissorRects)
{
	assert(IsRecording() && ScissorRects);

	std::vector<D3D12_RECT> D3DRects(NumScissorRects);
	for (uint32_t Index = 0u; Index < NumScissorRects; ++Index)
	{
		const RHIScissorRect& ScissorRect = ScissorRects[Index];
		D3DRects[Index] = D3D12_RECT
		{
			.left = ScissorRect.LeftTop.x,
			.top = ScissorRect.LeftTop.y,
			.right = ScissorRect.LeftTop.x + static_cast<LONG>(ScissorRect.Extent.x),
			.bottom = ScissorRect.LeftTop.y + static_cast<LONG>(ScissorRect.Extent.y)
		};
	}
	GetNative()->RSSetScissorRects(NumScissorRects, D3DRects.data());
}

void D3D12CommandList::TransitionBuffer(const D3D12Buffer* Buffer, const D3D12_RESOURCE_STATES State)
{
	if (!Buffer || Buffer->GetState() == State)
	{
		return;
	}

	const D3D12_RESOURCE_BARRIER Barrier = MakeTransitionBarrier(Buffer->GetNative(), Buffer->GetState(), State);
	GetNative()->ResourceBarrier(1u, &Barrier);
	const_cast<D3D12Buffer*>(Buffer)->SetState(State);
}

void D3D12CommandList::TransitionTexture(const D3D12Texture* Texture, const D3D12_RESOURCE_STATES State)
{
	if (!Texture || Texture->GetState() == State)
	{
		return;
	}

	const D3D12_RESOURCE_BARRIER Barrier = MakeTransitionBarrier(Texture->GetNative(), Texture->GetState(), State);
	GetNative()->ResourceBarrier(1u, &Barrier);
	const_cast<D3D12Texture*>(Texture)->SetState(State);
}

void D3D12CommandList::TransitionTextureToState(const RHITexture* Texture, const D3D12_RESOURCE_STATES State)
{
	TransitionTexture(static_cast<const D3D12Texture*>(Texture), State);
}

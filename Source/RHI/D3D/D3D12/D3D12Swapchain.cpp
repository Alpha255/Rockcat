#include "RHI/D3D/D3D12/D3D12Swapchain.h"
#include "RHI/D3D/D3D12/D3D12CommandList.h"
#include "RHI/D3D/D3D12/D3D12CommandQueue.h"
#include "RHI/D3D/D3D12/D3D12Device.h"
#include "RHI/D3D/D3D12/D3D12Texture.h"
#include "Core/SpdLogging.h"

D3D12Swapchain::D3D12Swapchain(const D3D12Device& InDevice, const DxgiFactory& Factory, const RHISwapchainDesc& Desc)
	: Device(InDevice)
	, RHISwapchain(Desc)
	, ColorFormat(Desc.HDR ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM)
	, BufferCount(3u)
{
	assert(WindowHandle);

	AllowTearing = false;
	UINT Flags = 0u;
	DxgiFactory5 Factory5;
	if (SUCCEEDED(Factory->QueryInterface(Factory5.Reference())))
	{
		BOOL TearingSupport = FALSE;
		if (SUCCEEDED(Factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &TearingSupport, sizeof(TearingSupport))))
		{
			AllowTearing = TearingSupport == TRUE;
		}
	}
	if (AllowTearing)
	{
		Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
	}
	SwapChainFlags = Flags;

	DxgiFactory2 Factory2;
	VERIFY_D3D12(Factory->QueryInterface(Factory2.Reference()));

	DXGI_SWAP_CHAIN_DESC1 SwapChainDesc{};
	SwapChainDesc.Width = Width;
	SwapChainDesc.Height = Height;
	SwapChainDesc.Format = ColorFormat;
	SwapChainDesc.Stereo = FALSE;
	SwapChainDesc.SampleDesc.Count = 1u;
	SwapChainDesc.SampleDesc.Quality = 0u;
	SwapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	SwapChainDesc.BufferCount = BufferCount;
	SwapChainDesc.Scaling = DXGI_SCALING_STRETCH;
	SwapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	SwapChainDesc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
	SwapChainDesc.Flags = Flags;

	DXGI_SWAP_CHAIN_FULLSCREEN_DESC FullscreenDesc{};
	FullscreenDesc.RefreshRate.Numerator = 0u;
	FullscreenDesc.RefreshRate.Denominator = 1u;
	FullscreenDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE;
	FullscreenDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
	FullscreenDesc.Windowed = Fullscreen ? FALSE : TRUE;

	DxgiSwapChain1 SwapChain1;
	VERIFY_D3D12(Factory2->CreateSwapChainForHwnd(
		Device.GetCommandQueue(ERHIDeviceQueue::Graphics)->GetNative(),
		reinterpret_cast<HWND>(const_cast<void*>(WindowHandle)),
		&SwapChainDesc,
		&FullscreenDesc,
		nullptr,
		SwapChain1.Reference()));
	VERIFY_D3D12(SwapChain1->QueryInterface(IID_PPV_ARGS(Reference())));

	SetNumBackBuffer(BufferCount);
	CreateBackBufferTextures();
	BackBufferIndex = GetNative()->GetCurrentBackBufferIndex();
}

D3D12Swapchain::~D3D12Swapchain()
{
	if (GetNative())
	{
		Device.WaitIdle();
	}
	BackBuffers.clear();
}

void D3D12Swapchain::CreateBackBufferTextures()
{
	BackBuffers.resize(BufferCount);
	for (uint32_t Index = 0u; Index < BufferCount; ++Index)
	{
		ID3D12Resource* BackBufferResource = nullptr;
		VERIFY_D3D12(GetNative()->GetBuffer(Index, IID_PPV_ARGS(&BackBufferResource)));

		RHITextureDesc TextureDesc;
		TextureDesc.SetWidth(Width)
			.SetHeight(Height)
			.SetDepth(1u)
			.SetNumArrayLayer(1u)
			.SetNumMipLevel(1u)
			.SetFormat(RHI::DXGIFormatToRHIFormat(static_cast<uint32_t>(ColorFormat)))
			.SetDimension(ERHITextureDimension::T_2D)
			.SetSampleCount(ERHISampleCount::Sample_1_Bit)
			.SetUsages(ERHIBufferUsageFlags::RenderTarget)
			.SetName(string::format("SwapchainImage-{}", Index));

		BackBuffers[Index] = std::make_shared<D3D12Texture>(Device, TextureDesc, BackBufferResource, D3D12_RESOURCE_STATE_PRESENT);
	}
}

void D3D12Swapchain::Resize(const uint32_t InWidth, const uint32_t InHeight)
{
	if (InWidth == 0u || InHeight == 0u || (Width == InWidth && Height == InHeight))
	{
		return;
	}

	Device.WaitIdle();
	BackBuffers.clear();

	VERIFY_D3D12(GetNative()->ResizeBuffers(BufferCount, InWidth, InHeight, ColorFormat, SwapChainFlags));

	Width = InWidth;
	Height = InHeight;

	CreateBackBufferTextures();
	BackBufferIndex = GetNative()->GetCurrentBackBufferIndex();
}

void D3D12Swapchain::AdvanceFrame()
{
	assert(GetNative());
	BackBufferIndex = GetNative()->GetCurrentBackBufferIndex();
}

void D3D12Swapchain::TransitionToPresent(RHICommandBuffer* CommandBuffer)
{
	if (!CommandBuffer)
	{
		return;
	}

	auto D3D12Command = static_cast<D3D12CommandList*>(CommandBuffer);
	D3D12Command->TransitionTextureToState(GetBackBuffer(), D3D12_RESOURCE_STATE_PRESENT);
}

void D3D12Swapchain::Present()
{
	UINT SyncInterval = VSync ? 1u : 0u;
	UINT PresentFlags = (!VSync && AllowTearing) ? DXGI_PRESENT_ALLOW_TEARING : 0u;
	const HRESULT Result = GetNative()->Present(SyncInterval, PresentFlags);
	if (FAILED(Result))
	{
		LOG_ERROR(LogD3D12, "D3D12 swapchain present failed: {}", D3DResult::ToString(Result));
		assert(false);
	}
}

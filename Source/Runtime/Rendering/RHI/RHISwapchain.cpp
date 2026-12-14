#include "Rendering/RHI/RHISwapchain.h"
#include "Rendering/RHI/RHIDevice.h"
#include "Application/Window.h"
#include "Rendering/GraphicsSettings.h"

RHIViewportClient::RHIViewportClient(RHIDevice& InDevice, const Window& InWindow, const GraphicsSettings& InRenderSettings)
	: m_Window(InWindow)
	, m_IsStereo(InRenderSettings.StereoRendering)
{
	/// Width/Height are already device pixels once the process is per monitor DPI aware, so the
	/// swap chain matches the client area 1:1. The density only affects the UI (see Window).
	RHISwapchainDesc Desc;
	Desc.SetWidth(InWindow.GetWidth())
		.SetHeight(InWindow.GetHeight())
		.SetFullscreen(InWindow.IsFullscreen())
		.SetVSync(InRenderSettings.VSync)
		.SetHDR(InRenderSettings.HDR)
		.SetWindowHandle(InWindow.GetHandle());

	m_Swapchain = InDevice.CreateSwapchain(Desc);
	assert(m_Swapchain);
}

Math::UInt2 RHIViewportClient::GetViewSize() const
{
	return Math::UInt2(m_Window.GetWidth(), m_Window.GetHeight());
}

RHITexture* RHIViewportClient::GetViewSurface() const
{
	return m_FinalOutputMode == EFinalOutputMode::Default ? m_Swapchain->GetBackBuffer() : m_OffscreenViewSurface.get();
}

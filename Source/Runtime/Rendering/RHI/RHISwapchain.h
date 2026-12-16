#pragma once

#include "Rendering/RHI/RHIRenderStates.h"

class RHISwapchain
{
public:
	RHISwapchain(const RHISwapchainDesc& Desc)
		: VSync(Desc.VSync)
		, Fullscreen(Desc.Fullscreen)
		, Width(Desc.Width)
		, Height(Desc.Height)
		, NumBackBuffer(1u)
		, BackBufferIndex(0u)
		, WindowHandle(Desc.WindowHandle)
	{
	}

	virtual ~RHISwapchain() = default;

	inline uint32_t GetWidth() const { return Width; }
	inline uint32_t GetHeight() const { return Height; }
	inline uint32_t GetNumBackBuffer() const { return NumBackBuffer; }
	inline bool IsVSync() const { return VSync; }
	inline bool IsFullscreen() const { return Fullscreen; }

	inline RHITexture* GetBackBuffer() const
	{
		assert(BackBuffers.size() == NumBackBuffer);
		return BackBuffers[BackBufferIndex].get();
	}

	virtual void Resize(uint32_t Width, uint32_t Height) = 0;
	virtual void Present() = 0;

	/// Acquires the next back buffer. Must be the first thing a frame does.
	virtual void AdvanceFrame() {}

	/// Records whatever the backend needs right before Present() (e.g. moving the back buffer into
	/// the layout presentation expects). No-op for backends that don't need it.
	virtual void TransitionToPresent(class RHICommandBuffer*) {}
protected:
	void SetNumBackBuffer(uint32_t Num) { NumBackBuffer = Num; }

	bool VSync;
	bool Fullscreen;
	uint32_t Width;
	uint32_t Height;
	uint32_t NumBackBuffer;
	uint32_t BackBufferIndex;
	const void* WindowHandle;
	std::vector<RHITexturePtr> BackBuffers;
};

class RHIViewportClient
{
public:
	enum class EFinalOutputMode : uint8_t
	{
		Default,
		Offscreen
	};

	RHIViewportClient(class RHIDevice& InDevice, const class Window& InWindow, const struct GraphicsSettings& InRenderSettings);

	Math::UInt2 GetViewSize() const;

	RHITexture* GetViewSurface() const;

	RHISwapchain* GetSwapchain() const { return Swapchain.get(); }

	bool IsStereoRendering() const { return IsStereo; }
private:
	const class Window& WindowRef;
	RHISwapchainPtr Swapchain;
	EFinalOutputMode FinalOutputMode = EFinalOutputMode::Default;
	bool IsStereo = false;
	RHITexturePtr OffscreenViewSurface = nullptr;
};

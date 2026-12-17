#pragma once

#include <cstdint>
#include <filesystem>

class RHICommandBuffer;
class RHITexture;

/// Backend-neutral scene preview used by the editor's Scene view. The concrete implementation owns
/// the render target and the 3D resources; the editor only knows how to display its texture and how
/// to forward camera/model requests.
class RHISceneViewport
{
public:
	virtual ~RHISceneViewport() = default;

	virtual void SetViewportSize(uint32_t Width, uint32_t Height) = 0;
	virtual void RequestModel(const std::filesystem::path& Path) = 0;
	virtual void Render(RHICommandBuffer* CommandBuffer) = 0;

	virtual void Orbit(float DeltaX, float DeltaY) = 0;
	virtual void Zoom(float Delta) = 0;
	virtual void GetViewOrientation(float& OutYaw, float& OutPitch) const = 0;

	virtual bool HasRenderTarget() const = 0;
	virtual uint64_t GetImGuiTextureId() const = 0;
	virtual const RHITexture* GetColorTexture() const = 0;
};

#pragma once

#include "RHI/Vulkan/VulkanLoader.h"
#include "Rendering/RHI/RHIBuffer.h"
#include "Rendering/RHI/RHITexture.h"

#include <cstdint>
#include <unordered_map>

struct ImDrawData;
struct ImTextureData;

/***************************************************************************************************
	Self contained Dear ImGui renderer for the Vulkan backend.

	It deliberately builds its own shader modules, descriptor set layout, pipeline layout, render
	pass and pipeline instead of going through the generic RHI path: that path derives its
	descriptor set layout from Shader::GetVariables(), which is populated by the reflection step of
	a shader compilation service that is currently disabled (see ShaderLibrary.cpp). Wiring the UI
	through it would mean reviving the whole compilation + reflection chain first.

	Usage:

		ImGuiRenderer.Init(GetRenderDevice(), SwapchainColorFormat);
		...
		ImGui::NewFrame();
		ImGui::Render();
		ImGuiRenderer.RenderDrawData(CommandBuffer, Swapchain->GetBackBuffer());
		Swapchain->TransitionToPresent(CommandBuffer);
***************************************************************************************************/
class VulkanImGuiRenderer
{
public:
	~VulkanImGuiRenderer();

	/// ColorFormat is the VkFormat of the swap chain images the UI is drawn into.
	bool Init(const class RHIDevice& InDevice, vk::Format InColorFormat);

	void Shutdown();

	/// Recording assumes BackBuffer holds whatever ClearColorTexture() wrote, hence the layout note
	/// above. IO.DisplaySize is expected in logical units with IO.DisplayFramebufferScale carrying
	/// the device pixel ratio, so the vertices stay authored the way ImGui lays them out while the
	/// viewport and the scissor rects are pushed out to full device resolution.
	void RenderDrawData(class RHICommandBuffer* CommandBuffer, const class RHITexture* BackBuffer);

	/// Registers (or updates) an RHI texture that ImGui draw commands can reference by the given
	/// ImTextureID. The renderer samples it with the same descriptor layout as the font atlas.
	void SetExternalTexture(uint64_t TextureId, const class RHITexture* Texture);

	/// Drops every cached image view and frame buffer. Those reference images owned by the swap
	/// chain, and Vulkan requires a view to be gone before the image it points at, so this has to
	/// run before anything rebuilds the chain.
	void InvalidateBackBufferCache();

	inline bool IsInitialized() const { return Pipeline != nullptr; }

private:
	bool CreateShaderModules();
	void CreateLayouts();
	void CreateRenderPass();
	bool CreateFontResources(const class RHIDevice& InDevice);
	void DestroyFontResources();
	void UpdateFontTextures(const ImDrawData* DrawData);
	void UpdateFontTexture(ImTextureData* Texture);
	void DestroyFontTexture(ImTextureData* Texture);
	bool CreatePipeline();

	/// One image view + frame buffer per back buffer, together with the extent they were built for
	/// so that a rebuilt swap chain is picked up instead of drawn into.
	struct BackBufferTarget
	{
		vk::ImageView View;
		vk::Framebuffer FrameBuffer;
		uint32_t Width = 0u;
		uint32_t Height = 0u;
	};

	/// Keyed on the RHITexture rather than the VkImage handle: VulkanSwapchain::Create() allocates
	/// fresh VulkanTexture objects on resize, so a recycled VkImage handle can never be mistaken
	/// for a live one.
	const BackBufferTarget& GetOrCreateBackBufferTarget(const class RHITexture* Texture);
	void DestroyBackBufferTarget(BackBufferTarget& Target);

	struct ExternalTexture
	{
		const RHITexture* Texture = nullptr;
		vk::ImageView View;
		vk::DescriptorSet DescriptorSet;
		vk::Format Format = vk::Format::eUndefined;
	};

	/// A GPU texture created in response to an ImGui ImTextureData request. ImGui's dynamic font
	/// atlas replaces textures as it grows or when the font size changes, so these are owned here
	/// and keyed by the ImTextureData pointer that draw commands reference.
	struct FontTexture
	{
		RHITexturePtr Texture;
		vk::ImageView View;
		vk::DescriptorSet DescriptorSet;
	};

	void ResizeBuffer(RHIBufferPtr& Buffer, size_t& CurrentBytes, size_t RequiredBytes, ERHIBufferUsageFlags Usages, const char* DebugName);

	const vk::Device& GetNativeDevice() const;

	const class VulkanDevice* Device = nullptr;

	vk::Format ColorFormat = vk::Format::eUndefined;

	vk::ShaderModule VertexShaderModule;
	vk::ShaderModule FragmentShaderModule;

	vk::DescriptorSetLayout DescriptorSetLayout;
	vk::PipelineLayout PipelineLayout;
	vk::RenderPass RenderPassHandle;
	vk::Pipeline Pipeline;

	RHISamplerPtr FontSampler;
	RHISamplerPtr ExternalSampler;

	vk::DescriptorPool FontDescriptorPool;
	std::unordered_map<ImTextureData*, FontTexture> FontTextures;

	vk::DescriptorPool ExternalDescriptorPool;
	std::unordered_map<uint64_t, ExternalTexture> ExternalTextures;

	/// Host visible + host coherent: the draw data is memcpy'd in every frame and read once by the
	/// GPU, so there is nothing to gain from an extra staging copy.
	RHIBufferPtr VertexBuffer;
	RHIBufferPtr IndexBuffer;
	size_t VertexBufferBytes = 0ull;
	size_t IndexBufferBytes = 0ull;

	std::unordered_map<const RHITexture*, BackBufferTarget> BackBufferTargets;
};

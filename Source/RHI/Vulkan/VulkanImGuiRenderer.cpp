#include "RHI/Vulkan/VulkanImGuiRenderer.h"

#include "RHI/Vulkan/VulkanBuffer.h"
#include "RHI/Vulkan/VulkanCommandBuffer.h"
#include "RHI/Vulkan/VulkanDevice.h"
#include "RHI/Vulkan/VulkanTexture.h"
#include "Misc/Paths.h"
#include "Rendering/RHI/RHIFormat.h"

#include <imgui/imgui.h>

#include <fstream>

namespace
{
	/// Extra vertices/indices to grow the buffers by, so a slowly growing UI does not rebuild them
	/// on every frame.
	static constexpr size_t kBufferGrowSlack = 5000u;

	std::vector<uint32_t> LoadSpirv(const std::filesystem::path& Path)
	{
		std::ifstream File(Path, std::ios::ate | std::ios::binary);
		if (!File.is_open())
		{
			LOG_ERROR(LogVulkan, "ImGui: Failed to open shader binary \"{}\"", Path.string());
			return {};
		}

		const auto FileSize = static_cast<size_t>(File.tellg());
		if (FileSize == 0u || (FileSize % sizeof(uint32_t)) != 0u)
		{
			LOG_ERROR(LogVulkan, "ImGui: \"{}\" is not a valid SPIR-V binary ({} bytes)", Path.string(), FileSize);
			return {};
		}

		std::vector<uint32_t> Spirv(FileSize / sizeof(uint32_t));
		File.seekg(0, std::ios::beg);
		File.read(reinterpret_cast<char*>(Spirv.data()), static_cast<std::streamsize>(FileSize));

		return Spirv;
	}
}

VulkanImGuiRenderer::~VulkanImGuiRenderer()
{
	Shutdown();
}

const vk::Device& VulkanImGuiRenderer::GetNativeDevice() const
{
	return Device->GetNative();
}

bool VulkanImGuiRenderer::Init(const RHIDevice& InDevice, vk::Format InColorFormat)
{
	assert(InColorFormat != vk::Format::eUndefined);

	this->Device = &static_cast<const VulkanDevice&>(InDevice);
	this->ColorFormat = InColorFormat;

	if (!CreateShaderModules())
	{
		Shutdown();
		return false;
	}

	CreateLayouts();
	CreateRenderPass();

	if (!CreateFontResources(InDevice) || !CreatePipeline())
	{
		Shutdown();
		return false;
	}

	ImGuiIO& IO = ImGui::GetIO();
	IO.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
	IO.BackendRendererName = "RockCat VulkanImGuiRenderer";

	return true;
}

void VulkanImGuiRenderer::Shutdown()
{
	const vk::Device& NativeDevice = Device ? Device->GetNative() : vk::Device();

	if (NativeDevice)
	{
		for (auto& [Texture, Target] : BackBufferTargets)
		{
			NativeDevice.destroy(Target.FrameBuffer, VK_ALLOCATION_CALLBACKS);
			NativeDevice.destroy(Target.View, VK_ALLOCATION_CALLBACKS);
		}

		for (auto& Entry : ExternalTextures)
		{
			ExternalTexture& External = Entry.second;
			if (External.View)
			{
				NativeDevice.destroy(External.View, VK_ALLOCATION_CALLBACKS);
			}
		}
		ExternalTextures.clear();

		if (ExternalDescriptorPool)
		{
			NativeDevice.destroy(ExternalDescriptorPool, VK_ALLOCATION_CALLBACKS);
			ExternalDescriptorPool = nullptr;
		}

		DestroyFontResources();

		if (Pipeline)
		{
			NativeDevice.destroy(Pipeline, VK_ALLOCATION_CALLBACKS);
		}
		if (RenderPassHandle)
		{
			NativeDevice.destroy(RenderPassHandle, VK_ALLOCATION_CALLBACKS);
		}
		if (PipelineLayout)
		{
			NativeDevice.destroy(PipelineLayout, VK_ALLOCATION_CALLBACKS);
		}
		if (DescriptorSetLayout)
		{
			NativeDevice.destroy(DescriptorSetLayout, VK_ALLOCATION_CALLBACKS);
		}
		if (FragmentShaderModule)
		{
			NativeDevice.destroy(FragmentShaderModule, VK_ALLOCATION_CALLBACKS);
		}
		if (VertexShaderModule)
		{
			NativeDevice.destroy(VertexShaderModule, VK_ALLOCATION_CALLBACKS);
		}
	}

	BackBufferTargets.clear();

	Pipeline = nullptr;
	RenderPassHandle = nullptr;
	PipelineLayout = nullptr;
	DescriptorSetLayout = nullptr;
	FragmentShaderModule = nullptr;
	VertexShaderModule = nullptr;

	ExternalSampler.reset();
	VertexBuffer.reset();
	IndexBuffer.reset();

	VertexBufferBytes = 0ull;
	IndexBufferBytes = 0ull;
	ColorFormat = vk::Format::eUndefined;
	Device = nullptr;
}

bool VulkanImGuiRenderer::CreateShaderModules()
{
	/// Built from Assets/Shaders/ImGui.{vert,frag} with:
	///   dxc -T vs_6_0 -E main -spirv -D_SPIRV_ -I <repo>/Assets Assets/Shaders/ImGui.vert -Fo ImGui.vert.spv
	/// The compilation service in ShaderLibrary.cpp is disabled, so for now the binaries are
	/// produced offline and loaded from Paths::ShaderBinaryPath().
	const std::vector<uint32_t> VertexSpirv = LoadSpirv(Paths::ShaderBinaryPath() / "ImGui.vert.spv");
	const std::vector<uint32_t> FragmentSpirv = LoadSpirv(Paths::ShaderBinaryPath() / "ImGui.frag.spv");

	if (VertexSpirv.empty() || FragmentSpirv.empty())
	{
		return false;
	}

	vk::ShaderModuleCreateInfo VertexCreateInfo;
	VertexCreateInfo.setCodeSize(VertexSpirv.size() * sizeof(uint32_t))
		.setPCode(VertexSpirv.data());
	VERIFY_VK(GetNativeDevice().createShaderModule(&VertexCreateInfo, VK_ALLOCATION_CALLBACKS, &VertexShaderModule));

	vk::ShaderModuleCreateInfo FragmentCreateInfo;
	FragmentCreateInfo.setCodeSize(FragmentSpirv.size() * sizeof(uint32_t))
		.setPCode(FragmentSpirv.data());
	VERIFY_VK(GetNativeDevice().createShaderModule(&FragmentCreateInfo, VK_ALLOCATION_CALLBACKS, &FragmentShaderModule));

	return true;
}

void VulkanImGuiRenderer::CreateLayouts()
{
	/// ImGui.frag declares FontImage (register t0) and LinearSampler (register s0) as two separate
	/// resources, which SPIR-V turns into two separate bindings in set 0.
	const vk::DescriptorSetLayoutBinding Bindings[]
	{
		vk::DescriptorSetLayoutBinding(0u, vk::DescriptorType::eSampledImage, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(1u, vk::DescriptorType::eSampler, 1u, vk::ShaderStageFlagBits::eFragment)
	};

	vk::DescriptorSetLayoutCreateInfo SetLayoutCreateInfo;
	SetLayoutCreateInfo.setBindingCount(static_cast<uint32_t>(std::size(Bindings)))
		.setPBindings(Bindings);
	VERIFY_VK(GetNativeDevice().createDescriptorSetLayout(&SetLayoutCreateInfo, VK_ALLOCATION_CALLBACKS, &DescriptorSetLayout));

	/// ImGui.vert reads a single float2 InverseDisplaySize out of the push constants.
	const vk::PushConstantRange PushConstantRange(vk::ShaderStageFlagBits::eVertex, 0u, sizeof(float) * 2u);

	vk::PipelineLayoutCreateInfo LayoutCreateInfo;
	LayoutCreateInfo.setSetLayoutCount(1u)
		.setPSetLayouts(&DescriptorSetLayout)
		.setPushConstantRangeCount(1u)
		.setPPushConstantRanges(&PushConstantRange);
	VERIFY_VK(GetNativeDevice().createPipelineLayout(&LayoutCreateInfo, VK_ALLOCATION_CALLBACKS, &PipelineLayout));
}

void VulkanImGuiRenderer::CreateRenderPass()
{
	/// The UI is drawn over the colour that ClearColorTexture() already wrote, so the attachment is
	/// loaded rather than cleared, and both layouts are COLOR_ATTACHMENT_OPTIMAL to match what
	/// ClearColorTexture() leaves behind and TransitionToPresent() expects.
	vk::AttachmentDescription ColorAttachment;
	ColorAttachment.setFormat(ColorFormat)
		.setSamples(vk::SampleCountFlagBits::e1)
		.setLoadOp(vk::AttachmentLoadOp::eLoad)
		.setStoreOp(vk::AttachmentStoreOp::eStore)
		.setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
		.setStencilStoreOp(vk::AttachmentStoreOp::eDontCare)
		.setInitialLayout(vk::ImageLayout::eColorAttachmentOptimal)
		.setFinalLayout(vk::ImageLayout::eColorAttachmentOptimal);

	const vk::AttachmentReference ColorReference(0u, vk::ImageLayout::eColorAttachmentOptimal);

	vk::SubpassDescription Subpass;
	Subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
		.setColorAttachmentCount(1u)
		.setPColorAttachments(&ColorReference);

	/// Wait for the clear (a transfer) recorded earlier in the same command buffer to land before
	/// the pass starts writing colours.
	vk::SubpassDependency Dependency;
	Dependency.setSrcSubpass(VK_SUBPASS_EXTERNAL)
		.setDstSubpass(0u)
		.setSrcStageMask(vk::PipelineStageFlagBits::eTransfer | vk::PipelineStageFlagBits::eColorAttachmentOutput)
		.setSrcAccessMask(vk::AccessFlagBits::eTransferWrite | vk::AccessFlagBits::eColorAttachmentWrite)
		.setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput)
		.setDstAccessMask(vk::AccessFlagBits::eColorAttachmentRead | vk::AccessFlagBits::eColorAttachmentWrite);

	vk::RenderPassCreateInfo RenderPassCreateInfo;
	RenderPassCreateInfo.setAttachmentCount(1u)
		.setPAttachments(&ColorAttachment)
		.setSubpassCount(1u)
		.setPSubpasses(&Subpass)
		.setDependencyCount(1u)
		.setPDependencies(&Dependency);

	VERIFY_VK(GetNativeDevice().createRenderPass(&RenderPassCreateInfo, VK_ALLOCATION_CALLBACKS, &RenderPassHandle));
}

bool VulkanImGuiRenderer::CreateFontResources(const RHIDevice& InDevice)
{
	/// CompareOp has to be Always: VulkanSampler derives compareEnable from it, and comparison is
	/// only meaningful for depth textures.
	if (!FontSampler)
	{
		RHISamplerDesc SamplerDesc;
		SamplerDesc.SetMinMagFilter(ERHIFilter::Linear)
			.SetMipmapMode(ERHIFilter::Linear)
			.SetAddressModeU(ERHISamplerAddressMode::ClampToEdge)
			.SetAddressModeV(ERHISamplerAddressMode::ClampToEdge)
			.SetAddressModeW(ERHISamplerAddressMode::ClampToEdge)
			.SetCompareOp(ERHICompareFunc::Always)
			.SetName("ImGuiFontSampler");

		FontSampler = InDevice.CreateSampler(SamplerDesc);
		if (!FontSampler)
		{
			LOG_ERROR(LogVulkan, "ImGui: Failed to create the font atlas sampler.");
			return false;
		}
	}

	if (!FontDescriptorPool)
	{
		/// ImGui's dynamic font atlas creates a new ImTextureData whenever it grows or the font
		/// size changes. Each live atlas owns one sampled-image + sampler descriptor set here.
		static constexpr uint32_t MaxFontTextures = 64u;
		const vk::DescriptorPoolSize PoolSizes[]
		{
			vk::DescriptorPoolSize(vk::DescriptorType::eSampledImage, MaxFontTextures),
			vk::DescriptorPoolSize(vk::DescriptorType::eSampler, MaxFontTextures)
		};

		vk::DescriptorPoolCreateInfo PoolCreateInfo;
		PoolCreateInfo.setMaxSets(MaxFontTextures)
			.setPoolSizeCount(static_cast<uint32_t>(std::size(PoolSizes)))
			.setPPoolSizes(PoolSizes);
		VERIFY_VK(GetNativeDevice().createDescriptorPool(&PoolCreateInfo, VK_ALLOCATION_CALLBACKS, &FontDescriptorPool));
	}

	return true;
}

void VulkanImGuiRenderer::DestroyFontResources()
{
	if (!Device)
	{
		return;
	}

	Device->WaitIdle();
	const vk::Device& NativeDevice = GetNativeDevice();
	for (auto& [Data, Entry] : FontTextures)
	{
		if (Entry.View)
		{
			NativeDevice.destroy(Entry.View, VK_ALLOCATION_CALLBACKS);
			Entry.View = nullptr;
		}
		if (Entry.DescriptorSet && FontDescriptorPool)
		{
			NativeDevice.freeDescriptorSets(FontDescriptorPool, 1u, &Entry.DescriptorSet);
			Entry.DescriptorSet = nullptr;
		}
	}
	FontTextures.clear();

	if (FontDescriptorPool)
	{
		NativeDevice.destroy(FontDescriptorPool, VK_ALLOCATION_CALLBACKS);
		FontDescriptorPool = nullptr;
	}
	FontSampler.reset();
}

void VulkanImGuiRenderer::DestroyFontTexture(ImTextureData* Texture)
{
	const auto It = FontTextures.find(Texture);
	if (It == FontTextures.end())
	{
		return;
	}

	if (Device)
	{
		Device->WaitIdle();
		const vk::Device& NativeDevice = GetNativeDevice();
		FontTexture& Entry = It->second;
		if (Entry.View)
		{
			NativeDevice.destroy(Entry.View, VK_ALLOCATION_CALLBACKS);
		}
		if (Entry.DescriptorSet && FontDescriptorPool)
		{
			NativeDevice.freeDescriptorSets(FontDescriptorPool, 1u, &Entry.DescriptorSet);
		}
	}
	FontTextures.erase(It);
}

void VulkanImGuiRenderer::UpdateFontTexture(ImTextureData* Texture)
{
	if (!Texture || Texture->Status == ImTextureStatus_OK)
	{
		return;
	}

	if (Texture->Status == ImTextureStatus_WantDestroy)
	{
		DestroyFontTexture(Texture);
		Texture->SetTexID(ImTextureID_Invalid);
		Texture->SetStatus(ImTextureStatus_Destroyed);
		return;
	}

	if (Texture->Status != ImTextureStatus_WantCreate && Texture->Status != ImTextureStatus_WantUpdates)
	{
		return;
	}

	if (Texture->Format != ImTextureFormat_RGBA32 || Texture->Width <= 0 || Texture->Height <= 0 || !Texture->Pixels)
	{
		LOG_ERROR(LogVulkan, "ImGui: unsupported font texture update ({}x{}, format {}).",
			Texture->Width, Texture->Height, static_cast<int>(Texture->Format));
		return;
	}

	const vk::Device& NativeDevice = GetNativeDevice();
	auto It = FontTextures.find(Texture);
	if (It != FontTextures.end())
	{
		/// The renderer currently uploads the whole atlas again for an update. Wait for the last
		/// frame before replacing the image and descriptor so no submitted command list is using
		/// the previous texture.
		Device->WaitIdle();
		if (It->second.View)
		{
			NativeDevice.destroy(It->second.View, VK_ALLOCATION_CALLBACKS);
			It->second.View = nullptr;
		}
		It->second.Texture.reset();
	}
	else
	{
		It = FontTextures.emplace(Texture, FontTexture{}).first;
		vk::DescriptorSetAllocateInfo AllocateInfo;
		AllocateInfo.setDescriptorPool(FontDescriptorPool)
			.setDescriptorSetCount(1u)
			.setPSetLayouts(&DescriptorSetLayout);
		VERIFY_VK(NativeDevice.allocateDescriptorSets(&AllocateInfo, &It->second.DescriptorSet));
	}

	/// The pixels are owned by ImGui. RHIUploadManager streams them into device local memory and
	/// leaves the texture in ERHIResourceState::ShaderResource.
	RHITextureDesc TextureDesc;
	TextureDesc.SetWidth(static_cast<uint32_t>(Texture->Width))
		.SetHeight(static_cast<uint32_t>(Texture->Height))
		.SetDepth(1u)
		.SetNumArrayLayer(1u)
		.SetNumMipLevel(1u)
		.SetFormat(ERHIFormat::RGBA8_UNorm)
		.SetDimension(ERHITextureDimension::T_2D)
		.SetSampleCount(ERHISampleCount::Sample_1_Bit)
		.SetUsages(ERHIBufferUsageFlags::ShaderResource)
		.SetPermanentState(ERHIResourceState::ShaderResource)
		.SetBulkData(static_cast<size_t>(Texture->GetSizeInBytes()), Texture->Pixels)
		.SetName("ImGuiDynamicFontAtlas");

	It->second.Texture = Device->CreateTexture(TextureDesc);
	if (!It->second.Texture)
	{
		LOG_ERROR(LogVulkan, "ImGui: Failed to create the dynamic font atlas texture.");
		return;
	}

	vk::ImageViewCreateInfo ViewCreateInfo;
	ViewCreateInfo.setImage(static_cast<const VulkanTexture*>(It->second.Texture.get())->GetNative())
		.setViewType(vk::ImageViewType::e2D)
		.setFormat(vk::Format::eR8G8B8A8Unorm)
		.setComponents(vk::ComponentMapping())
		.setSubresourceRange(vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0u, 1u, 0u, 1u));
	VERIFY_VK(NativeDevice.createImageView(&ViewCreateInfo, VK_ALLOCATION_CALLBACKS, &It->second.View));

	const vk::DescriptorImageInfo ImageInfo(
		static_cast<const VulkanSampler*>(FontSampler.get())->GetNative(),
		It->second.View,
		vk::ImageLayout::eShaderReadOnlyOptimal);
	const vk::WriteDescriptorSet Writes[]
	{
		vk::WriteDescriptorSet(It->second.DescriptorSet, 0u, 0u, 1u, vk::DescriptorType::eSampledImage, &ImageInfo, nullptr, nullptr),
		vk::WriteDescriptorSet(It->second.DescriptorSet, 1u, 0u, 1u, vk::DescriptorType::eSampler, &ImageInfo, nullptr, nullptr)
	};
	NativeDevice.updateDescriptorSets(static_cast<uint32_t>(std::size(Writes)), Writes, 0u, nullptr);

	Texture->SetTexID(static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(&It->second)));
	Texture->SetStatus(ImTextureStatus_OK);
}

void VulkanImGuiRenderer::UpdateFontTextures(const ImDrawData* DrawData)
{
	if (!DrawData || !DrawData->Textures)
	{
		return;
	}

	for (ImTextureData* Texture : *DrawData->Textures)
	{
		if (Texture && Texture->Status != ImTextureStatus_OK)
		{
			UpdateFontTexture(Texture);
		}
	}
}

bool VulkanImGuiRenderer::CreatePipeline()
{
	/// Matches ImDrawVert: pos (float2), uv (float2), col (RGBA8 unorm).
	const vk::VertexInputBindingDescription VertexBinding(0u, sizeof(ImDrawVert), vk::VertexInputRate::eVertex);
	const vk::VertexInputAttributeDescription VertexAttributes[]
	{
		vk::VertexInputAttributeDescription(0u, 0u, vk::Format::eR32G32Sfloat, offsetof(ImDrawVert, pos)),
		vk::VertexInputAttributeDescription(1u, 0u, vk::Format::eR32G32Sfloat, offsetof(ImDrawVert, uv)),
		vk::VertexInputAttributeDescription(2u, 0u, vk::Format::eR8G8B8A8Unorm, offsetof(ImDrawVert, col))
	};

	vk::PipelineVertexInputStateCreateInfo VertexInputState;
	VertexInputState.setVertexBindingDescriptionCount(1u)
		.setPVertexBindingDescriptions(&VertexBinding)
		.setVertexAttributeDescriptionCount(static_cast<uint32_t>(std::size(VertexAttributes)))
		.setPVertexAttributeDescriptions(VertexAttributes);

	vk::PipelineInputAssemblyStateCreateInfo InputAssemblyState;
	InputAssemblyState.setTopology(vk::PrimitiveTopology::eTriangleList)
		.setPrimitiveRestartEnable(false);

	vk::PipelineTessellationStateCreateInfo TessellationState;

	vk::PipelineViewportStateCreateInfo ViewportState;
	ViewportState.setViewportCount(1u)
		.setScissorCount(1u);

	vk::PipelineRasterizationStateCreateInfo RasterizationState;
	RasterizationState.setPolygonMode(vk::PolygonMode::eFill)
		.setCullMode(vk::CullModeFlagBits::eNone)
		.setFrontFace(vk::FrontFace::eCounterClockwise)
		.setLineWidth(1.0f);

	vk::PipelineMultisampleStateCreateInfo MultisampleState;
	MultisampleState.setRasterizationSamples(vk::SampleCountFlagBits::e1);

	vk::PipelineDepthStencilStateCreateInfo DepthStencilState;
	DepthStencilState.setDepthTestEnable(false)
		.setDepthWriteEnable(false)
		.setStencilTestEnable(false);

	/// Standard ImGui blending: the atlas is a coverage map, so colour is a normal over blend while
	/// the destination alpha is replaced by the source coverage.
	vk::PipelineColorBlendAttachmentState BlendAttachment;
	BlendAttachment.setBlendEnable(true)
		.setSrcColorBlendFactor(vk::BlendFactor::eSrcAlpha)
		.setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
		.setColorBlendOp(vk::BlendOp::eAdd)
		.setSrcAlphaBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
		.setDstAlphaBlendFactor(vk::BlendFactor::eZero)
		.setAlphaBlendOp(vk::BlendOp::eAdd)
		.setColorWriteMask(
			vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
			vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

	vk::PipelineColorBlendStateCreateInfo BlendState;
	BlendState.setAttachmentCount(1u)
		.setPAttachments(&BlendAttachment);

	/// The viewport and the scissor rect change per frame (window resize) and per draw command.
	const vk::DynamicState DynamicStates[]
	{
		vk::DynamicState::eViewport,
		vk::DynamicState::eScissor
	};

	vk::PipelineDynamicStateCreateInfo DynamicState;
	DynamicState.setDynamicStateCount(static_cast<uint32_t>(std::size(DynamicStates)))
		.setPDynamicStates(DynamicStates);

	const vk::PipelineShaderStageCreateInfo ShaderStages[]
	{
		vk::PipelineShaderStageCreateInfo(vk::PipelineShaderStageCreateFlags(), vk::ShaderStageFlagBits::eVertex, VertexShaderModule, "main"),
		vk::PipelineShaderStageCreateInfo(vk::PipelineShaderStageCreateFlags(), vk::ShaderStageFlagBits::eFragment, FragmentShaderModule, "main")
	};

	vk::GraphicsPipelineCreateInfo PipelineCreateInfo;
	PipelineCreateInfo.setStages(ShaderStages)
		.setPVertexInputState(&VertexInputState)
		.setPInputAssemblyState(&InputAssemblyState)
		.setPTessellationState(&TessellationState)
		.setPViewportState(&ViewportState)
		.setPRasterizationState(&RasterizationState)
		.setPMultisampleState(&MultisampleState)
		.setPDepthStencilState(&DepthStencilState)
		.setPColorBlendState(&BlendState)
		.setPDynamicState(&DynamicState)
		.setLayout(PipelineLayout)
		.setRenderPass(RenderPassHandle);

	VERIFY_VK(GetNativeDevice().createGraphicsPipelines(nullptr, 1u, &PipelineCreateInfo, VK_ALLOCATION_CALLBACKS, &Pipeline));

	return true;
}

const VulkanImGuiRenderer::BackBufferTarget& VulkanImGuiRenderer::GetOrCreateBackBufferTarget(const RHITexture* Texture)
{
	const uint32_t Width = Texture->GetWidth();
	const uint32_t Height = Texture->GetHeight();

	auto It = BackBufferTargets.find(Texture);
	if (It != BackBufferTargets.end())
	{
		if (It->second.Width == Width && It->second.Height == Height)
		{
			return It->second;
		}

		/// The back buffer changed extent underneath us, so the cached image is a different one and
		/// the view has to follow it. The Swapchain this texture came from was already rebuilt and
		/// the old image may well be gone.
		auto Cached = It->second;
		DestroyBackBufferTarget(Cached);
		BackBufferTargets.erase(It);
	}

	vk::ImageViewCreateInfo ViewCreateInfo;
	ViewCreateInfo.setImage(static_cast<const VulkanTexture*>(Texture)->GetNative())
		.setViewType(vk::ImageViewType::e2D)
		.setFormat(ColorFormat)
		.setComponents(vk::ComponentMapping())
		.setSubresourceRange(vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0u, 1u, 0u, 1u));

	vk::ImageView View;
	VERIFY_VK(GetNativeDevice().createImageView(&ViewCreateInfo, VK_ALLOCATION_CALLBACKS, &View));

	vk::FramebufferCreateInfo FrameBufferCreateInfo;
	FrameBufferCreateInfo.setRenderPass(RenderPassHandle)
		.setAttachmentCount(1u)
		.setPAttachments(&View)
		.setWidth(Width)
		.setHeight(Height)
		.setLayers(1u);

	vk::Framebuffer FrameBuffer;
	VERIFY_VK(GetNativeDevice().createFramebuffer(&FrameBufferCreateInfo, VK_ALLOCATION_CALLBACKS, &FrameBuffer));

	return BackBufferTargets.emplace(Texture, BackBufferTarget{ View, FrameBuffer, Width, Height }).first->second;
}

void VulkanImGuiRenderer::DestroyBackBufferTarget(BackBufferTarget& Target)
{
	const vk::Device& NativeDevice = GetNativeDevice();

	if (NativeDevice)
	{
		NativeDevice.destroy(Target.FrameBuffer, VK_ALLOCATION_CALLBACKS);
		NativeDevice.destroy(Target.View, VK_ALLOCATION_CALLBACKS);
	}

	Target = BackBufferTarget();
}

void VulkanImGuiRenderer::InvalidateBackBufferCache()
{
	if (!Device)
	{
		return;
	}

	for (auto& [Texture, Target] : BackBufferTargets)
	{
		DestroyBackBufferTarget(Target);
	}

	BackBufferTargets.clear();
}

void VulkanImGuiRenderer::SetExternalTexture(uint64_t TextureId, const RHITexture* Texture)
{
	if (!IsInitialized() || !Texture)
	{
		return;
	}

	auto It = ExternalTextures.find(TextureId);
	if (It != ExternalTextures.end() && It->second.Texture == Texture)
	{
		return;
	}

	const vk::Device& NativeDevice = GetNativeDevice();
	const vk::Format Format = static_cast<vk::Format>(RHI::GetVulkanFormat(Texture->GetFormat()));
	if (Format == vk::Format::eUndefined)
	{
		return;
	}

	if (!ExternalDescriptorPool)
	{
		/// Every thumbnail owns an external descriptor set, so leave room for a large asset folder.
		static constexpr uint32_t MaxExternalTextures = 1024u;
		const vk::DescriptorPoolSize PoolSizes[]
		{
			vk::DescriptorPoolSize(vk::DescriptorType::eSampledImage, MaxExternalTextures),
			vk::DescriptorPoolSize(vk::DescriptorType::eSampler, MaxExternalTextures)
		};

		vk::DescriptorPoolCreateInfo PoolCreateInfo;
		PoolCreateInfo.setMaxSets(MaxExternalTextures)
			.setPoolSizeCount(static_cast<uint32_t>(std::size(PoolSizes)))
			.setPPoolSizes(PoolSizes);
		VERIFY_VK(NativeDevice.createDescriptorPool(&PoolCreateInfo, VK_ALLOCATION_CALLBACKS, &ExternalDescriptorPool));
	}

	if (!ExternalSampler)
	{
		RHISamplerDesc SamplerDesc;
		SamplerDesc.SetMinMagFilter(ERHIFilter::Linear)
			.SetMipmapMode(ERHIFilter::Linear)
			.SetAddressModeU(ERHISamplerAddressMode::ClampToEdge)
			.SetAddressModeV(ERHISamplerAddressMode::ClampToEdge)
			.SetAddressModeW(ERHISamplerAddressMode::ClampToEdge)
			.SetCompareOp(ERHICompareFunc::Always)
			.SetName("ImGuiExternalSampler");
		ExternalSampler = Device->CreateSampler(SamplerDesc);
		if (!ExternalSampler)
		{
			return;
		}
	}

	if (It == ExternalTextures.end())
	{
		It = ExternalTextures.emplace(TextureId, ExternalTexture{}).first;

		vk::DescriptorSetAllocateInfo AllocateInfo;
		AllocateInfo.setDescriptorPool(ExternalDescriptorPool)
			.setDescriptorSetCount(1u)
			.setPSetLayouts(&DescriptorSetLayout);
		VERIFY_VK(NativeDevice.allocateDescriptorSets(&AllocateInfo, &It->second.DescriptorSet));
	}
	else if (It->second.View)
	{
		/// The caller keeps the previous RHI texture alive until after this update where needed, so
		/// replacing the view here cannot invalidate an image that is still referenced elsewhere.
		NativeDevice.destroy(It->second.View, VK_ALLOCATION_CALLBACKS);
		It->second.View = nullptr;
	}

	const VulkanTexture* NativeTexture = static_cast<const VulkanTexture*>(Texture);
	vk::ImageViewCreateInfo ViewCreateInfo;
	ViewCreateInfo.setImage(NativeTexture->GetNative())
		.setViewType(vk::ImageViewType::e2D)
		.setFormat(Format)
		.setComponents(vk::ComponentMapping())
		.setSubresourceRange(vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0u, 1u, 0u, 1u));
	VERIFY_VK(NativeDevice.createImageView(&ViewCreateInfo, VK_ALLOCATION_CALLBACKS, &It->second.View));

	It->second.Texture = Texture;
	It->second.Format = Format;

	const vk::Sampler Sampler = static_cast<const VulkanSampler*>(ExternalSampler.get())->GetNative();
	const vk::DescriptorImageInfo ImageInfo(Sampler, It->second.View, vk::ImageLayout::eShaderReadOnlyOptimal);
	const vk::WriteDescriptorSet Writes[]
	{
		vk::WriteDescriptorSet(It->second.DescriptorSet, 0u, 0u, 1u, vk::DescriptorType::eSampledImage, &ImageInfo, nullptr, nullptr),
		vk::WriteDescriptorSet(It->second.DescriptorSet, 1u, 0u, 1u, vk::DescriptorType::eSampler, &ImageInfo, nullptr, nullptr)
	};
	NativeDevice.updateDescriptorSets(static_cast<uint32_t>(std::size(Writes)), Writes, 0u, nullptr);
}

void VulkanImGuiRenderer::ResizeBuffer(
	RHIBufferPtr& Buffer, size_t& CurrentBytes, size_t RequiredBytes, ERHIBufferUsageFlags Usages, const char* DebugName)
{
	if (RequiredBytes == 0u)
	{
		return;
	}

	if (Buffer && CurrentBytes >= RequiredBytes)
	{
		return;
	}

	CurrentBytes = RequiredBytes + kBufferGrowSlack;

	RHIBufferDesc Desc;
	Desc.SetSize(CurrentBytes)
		.SetUsages(Usages)
		.SetAccessFlags(ERHIDeviceAccessFlags::GpuReadCpuWrite)
		.SetName(DebugName);

	Buffer = Device->CreateBuffer(Desc);
}

void VulkanImGuiRenderer::RenderDrawData(RHICommandBuffer* CommandBuffer, const RHITexture* BackBuffer)
{
	const ImDrawData* DrawData = ImGui::GetDrawData();

	if (!IsInitialized() || !CommandBuffer || !BackBuffer || !DrawData)
	{
		return;
	}

	/// Handle all ImTextureData create/update/destroy requests before binding descriptors for this
	/// frame. ImGui's dynamic font atlas calls this when glyphs are loaded or the font size changes.
	UpdateFontTextures(DrawData);

	if (!DrawData->Valid || DrawData->CmdListsCount == 0 || DrawData->TotalVtxCount == 0)
	{
		return;
	}

	auto VulkanCommand = static_cast<VulkanCommandBuffer*>(CommandBuffer);
	assert(VulkanCommand->IsRecording());

	const size_t VertexBytes = static_cast<size_t>(DrawData->TotalVtxCount) * sizeof(ImDrawVert);
	const size_t IndexBytes = static_cast<size_t>(DrawData->TotalIdxCount) * sizeof(ImDrawIdx);

	ResizeBuffer(VertexBuffer, VertexBufferBytes, VertexBytes, ERHIBufferUsageFlags::VertexBuffer, "ImGuiVertexBuffer");
	ResizeBuffer(IndexBuffer, IndexBufferBytes, IndexBytes, ERHIBufferUsageFlags::IndexBuffer, "ImGuiIndexBuffer");

	if (!VertexBuffer || !IndexBuffer)
	{
		return;
	}

	/// Map each buffer once and stream every command list into it back to back. The memory is host
	/// coherent, so no flush is needed (and FlushMappedRange() asserts on coherent memory).
	auto VertexData = static_cast<uint8_t*>(VertexBuffer->Map(ERHIMapMode::WriteOnly));
	auto IndexData = static_cast<uint8_t*>(IndexBuffer->Map(ERHIMapMode::WriteOnly));
	assert(VertexData && IndexData);

	size_t VertexWriteOffset = 0ull;
	size_t IndexWriteOffset = 0ull;
	for (int CmdListIndex = 0; CmdListIndex < DrawData->CmdListsCount; ++CmdListIndex)
	{
		const ImDrawList* DrawList = DrawData->CmdLists[CmdListIndex];

		const size_t ListVertexBytes = static_cast<size_t>(DrawList->VtxBuffer.Size) * sizeof(ImDrawVert);
		const size_t ListIndexBytes = static_cast<size_t>(DrawList->IdxBuffer.Size) * sizeof(ImDrawIdx);

		memcpy(VertexData + VertexWriteOffset, DrawList->VtxBuffer.Data, ListVertexBytes);
		memcpy(IndexData + IndexWriteOffset, DrawList->IdxBuffer.Data, ListIndexBytes);

		VertexWriteOffset += ListVertexBytes;
		IndexWriteOffset += ListIndexBytes;
	}

	VertexBuffer->Unmap();
	IndexBuffer->Unmap();

	const BackBufferTarget& Target = GetOrCreateBackBufferTarget(BackBuffer);

	const uint32_t Width = BackBuffer->GetWidth();
	const uint32_t Height = BackBuffer->GetHeight();

	auto& Command = VulkanCommand->GetNative();

	vk::RenderPassBeginInfo BeginInfo;
	BeginInfo.setRenderPass(RenderPassHandle)
		.setFramebuffer(Target.FrameBuffer)
		.setRenderArea(vk::Rect2D(vk::Offset2D(0, 0), vk::Extent2D(Width, Height)));

	Command.beginRenderPass(&BeginInfo, vk::SubpassContents::eInline);

	Command.bindPipeline(vk::PipelineBindPoint::eGraphics, Pipeline);
	vk::DescriptorSet BoundDescriptorSet = VK_NULL_HANDLE;

	const vk::Buffer NativeVertexBuffer = static_cast<const VulkanBuffer*>(VertexBuffer.get())->GetNative();
	const vk::DeviceSize VertexBufferOffset = 0ull;
	Command.bindVertexBuffers(0u, 1u, &NativeVertexBuffer, &VertexBufferOffset);
	Command.bindIndexBuffer(
		static_cast<const VulkanBuffer*>(IndexBuffer.get())->GetNative(), 0ull,
		sizeof(ImDrawIdx) == sizeof(uint16_t) ? vk::IndexType::eUint16 : vk::IndexType::eUint32);

	/// The framebuffer carries device pixels, so this is the physical rectangle: the vertices below
	/// reach NDC through the projection and are stretched out to this by the viewport transform.
	const vk::Viewport Viewport(0.0f, 0.0f, static_cast<float>(Width), static_cast<float>(Height), 0.0f, 1.0f);
	Command.setViewport(0u, 1u, &Viewport);

	/// ImGui hands those vertices over in logical units, so the projection has to work in that same
	/// space, whatever the back buffer is sized in. (ImGui.vert assumes a DisplayPos of (0, 0),
	/// which is the case for us since multi viewports are turned off.)
	const float InverseDisplaySize[2u] =
	{
		1.0f / DrawData->DisplaySize.x,
		1.0f / DrawData->DisplaySize.y
	};
	Command.pushConstants(PipelineLayout, vk::ShaderStageFlagBits::eVertex, 0u, sizeof(InverseDisplaySize), InverseDisplaySize);

	/// ClipRect comes to us in that same logical space while the scissor below wants device pixels.
	/// A scale of zero can only mean nobody set it, and is treated as 1:1 like ImGui itself does.
	const ImVec2 ClipScale
	{
		DrawData->FramebufferScale.x > 0.0f ? DrawData->FramebufferScale.x : 1.0f,
		DrawData->FramebufferScale.y > 0.0f ? DrawData->FramebufferScale.y : 1.0f
	};

	uint32_t BaseVertex = 0u;
	uint32_t BaseIndex = 0u;
	for (int CmdListIndex = 0; CmdListIndex < DrawData->CmdListsCount; ++CmdListIndex)
	{
		const ImDrawList* DrawList = DrawData->CmdLists[CmdListIndex];

		for (int CmdIndex = 0; CmdIndex < DrawList->CmdBuffer.Size; ++CmdIndex)
		{
			const ImDrawCmd& DrawCmd = DrawList->CmdBuffer[CmdIndex];
			vk::DescriptorSet UsedDescriptorSet = VK_NULL_HANDLE;
			if (DrawCmd.TexRef._TexData)
			{
				/// An ImGui-owned dynamic atlas texture. The ImTextureData pointer remains stable
				/// for the lifetime of this command list; the GPU resources behind it can have
				/// been recreated by UpdateFontTexture earlier in this frame.
				const auto FontIt = FontTextures.find(DrawCmd.TexRef._TexData);
				if (FontIt != FontTextures.end())
				{
					UsedDescriptorSet = FontIt->second.DescriptorSet;
				}
			}
			else
			{
				/// External RHI texture registered through SetExternalTexture().
				const uint64_t TextureId = static_cast<uint64_t>(DrawCmd.TexRef._TexID);
				if (TextureId != 0u)
				{
					auto ExternalIt = ExternalTextures.find(TextureId);
					if (ExternalIt != ExternalTextures.end())
					{
						UsedDescriptorSet = ExternalIt->second.DescriptorSet;
					}
				}
			}

			if (!UsedDescriptorSet)
			{
				continue;
			}

			if (UsedDescriptorSet != BoundDescriptorSet)
			{
				Command.bindDescriptorSets(
					vk::PipelineBindPoint::eGraphics,
					PipelineLayout,
					0u,
					1u,
					&UsedDescriptorSet,
					0u,
					nullptr);
				BoundDescriptorSet = UsedDescriptorSet;
			}

			if (DrawCmd.UserCallback)
			{
				DrawCmd.UserCallback(DrawList, &DrawCmd);
				continue;
			}

			/// ClipRect is in the same space as the vertices, hence stretched to device pixels here.
			/// Clamping afterwards keeps a partially offscreen window from handing the driver a
			/// negative extent.
			const float MinX = std::max(DrawCmd.ClipRect.x * ClipScale.x, 0.0f);
			const float MinY = std::max(DrawCmd.ClipRect.y * ClipScale.y, 0.0f);
			const float MaxX = std::min(DrawCmd.ClipRect.z * ClipScale.x, static_cast<float>(Width));
			const float MaxY = std::min(DrawCmd.ClipRect.w * ClipScale.y, static_cast<float>(Height));

			if (MaxX <= MinX || MaxY <= MinY)
			{
				continue;
			}

			const vk::Rect2D Scissor(
				vk::Offset2D(static_cast<int32_t>(MinX), static_cast<int32_t>(MinY)),
				vk::Extent2D(static_cast<uint32_t>(MaxX - MinX), static_cast<uint32_t>(MaxY - MinY)));

			Command.setScissor(0u, 1u, &Scissor);
			Command.drawIndexed(
				DrawCmd.ElemCount, 1u,
				DrawCmd.IdxOffset + BaseIndex,
				static_cast<int32_t>(DrawCmd.VtxOffset + BaseVertex), 0u);
		}

		BaseVertex += static_cast<uint32_t>(DrawList->VtxBuffer.Size);
		BaseIndex += static_cast<uint32_t>(DrawList->IdxBuffer.Size);
	}

	Command.endRenderPass();
}

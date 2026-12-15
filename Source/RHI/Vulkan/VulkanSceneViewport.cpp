#include "RHI/Vulkan/VulkanSceneViewport.h"

#include "RHI/Vulkan/VulkanBuffer.h"
#include "RHI/Vulkan/VulkanCommandBuffer.h"
#include "RHI/Vulkan/VulkanDevice.h"
#include "RHI/Vulkan/VulkanTexture.h"
#include "Core/Math/Matrix.h"
#include "Core/Math/Vector3.h"
#include "Core/SpdLogging.h"
#include "Misc/Paths.h"
#include "Asset/AssetDatabase.h"
#include "Scene/Scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <fstream>
#include <limits>

namespace
{
	constexpr float Pi = 3.14159265358979323846f;
	constexpr float CameraFovRadians = 45.0f * Pi / 180.0f;

	std::string PathToUtf8(const std::filesystem::path& Path)
	{
#if defined(__cpp_char8_t)
		const std::u8string Utf8 = Path.u8string();
		return std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
#else
		return Path.u8string();
#endif
	}

	std::vector<uint32_t> LoadSpirv(const std::filesystem::path& Path)
	{
		std::ifstream File(Path, std::ios::ate | std::ios::binary);
		if (!File.is_open())
		{
			LOG_ERROR(LogVulkan, "SceneViewport: failed to open shader binary \"{}\"", PathToUtf8(Path));
			return {};
		}

		const auto FileSize = static_cast<size_t>(File.tellg());
		if (FileSize == 0u || (FileSize % sizeof(uint32_t)) != 0u)
		{
			LOG_ERROR(LogVulkan, "SceneViewport: \"{}\" is not a valid SPIR-V binary ({} bytes)", PathToUtf8(Path), FileSize);
			return {};
		}

		std::vector<uint32_t> Spirv(FileSize / sizeof(uint32_t));
		File.seekg(0, std::ios::beg);
		File.read(reinterpret_cast<char*>(Spirv.data()), static_cast<std::streamsize>(FileSize));
		return Spirv;
	}

	float Clamp(float Value, float Min, float Max)
	{
		return std::max(Min, std::min(Max, Value));
	}
}

VulkanSceneViewport::VulkanSceneViewport(VulkanDevice& Device)
	: m_Device(Device)
{
	if (!CreateShaderModules() ||
		!CreateRenderPass() ||
		!CreateDescriptorSetLayout() ||
		!CreatePipelineLayout() ||
		!CreatePipelines() ||
		!CreateDefaultResources() ||
		!CreateGridVertexBuffer())
	{
		LOG_ERROR(LogVulkan, "SceneViewport: initialization failed; the Scene panel will stay empty.");
		return;
	}

	m_Initialized = true;
}

VulkanSceneViewport::~VulkanSceneViewport()
{
	m_Device.WaitIdle();

	DestroyModel();

	for (RenderTarget& Target : m_RetiredTargets)
	{
		DestroyRenderTarget(Target);
	}
	m_RetiredTargets.clear();

	RenderTarget Current;
	Current.ColorTexture = std::move(m_ColorTexture);
	Current.DepthTexture = std::move(m_DepthTexture);
	Current.ColorView = m_ColorView;
	Current.DepthView = m_DepthView;
	Current.FrameBuffer = m_FrameBuffer;
	m_ColorView = nullptr;
	m_DepthView = nullptr;
	m_FrameBuffer = nullptr;
	DestroyRenderTarget(Current);

	const vk::Device NativeDevice = m_Device.GetNative();

	if (m_DefaultMaterialPool)
	{
		NativeDevice.destroy(m_DefaultMaterialPool, VK_ALLOCATION_CALLBACKS);
		m_DefaultMaterialPool = nullptr;
	}
	m_DefaultMaterialSet = nullptr;

	if (m_WhiteTextureView)
	{
		NativeDevice.destroy(m_WhiteTextureView, VK_ALLOCATION_CALLBACKS);
		m_WhiteTextureView = nullptr;
	}
	m_WhiteTexture.reset();
	m_Sampler.reset();
	m_GridVertexBuffer.reset();

	if (m_ModelPipeline)
	{
		NativeDevice.destroy(m_ModelPipeline, VK_ALLOCATION_CALLBACKS);
		m_ModelPipeline = nullptr;
	}
	if (m_GridPipeline)
	{
		NativeDevice.destroy(m_GridPipeline, VK_ALLOCATION_CALLBACKS);
		m_GridPipeline = nullptr;
	}
	if (m_PipelineLayout)
	{
		NativeDevice.destroy(m_PipelineLayout, VK_ALLOCATION_CALLBACKS);
		m_PipelineLayout = nullptr;
	}
	if (m_MaterialSetLayout)
	{
		NativeDevice.destroy(m_MaterialSetLayout, VK_ALLOCATION_CALLBACKS);
		m_MaterialSetLayout = nullptr;
	}
	if (m_RenderPass)
	{
		NativeDevice.destroy(m_RenderPass, VK_ALLOCATION_CALLBACKS);
		m_RenderPass = nullptr;
	}

	for (vk::ShaderModule* Module : {&m_ModelVertexShader, &m_ModelFragmentShader, &m_GridVertexShader, &m_GridFragmentShader})
	{
		if (*Module)
		{
			NativeDevice.destroy(*Module, VK_ALLOCATION_CALLBACKS);
			*Module = nullptr;
		}
	}
}

void VulkanSceneViewport::SetViewportSize(uint32_t Width, uint32_t Height)
{
	m_RequestedWidth = std::max(1u, Width);
	m_RequestedHeight = std::max(1u, Height);
}

void VulkanSceneViewport::RequestModel(const std::filesystem::path& Path)
{
	if (!m_HasPendingModel || m_PendingModelPath != Path)
	{
		m_PendingModelPath = Path;
		m_HasPendingModel = true;
		m_ModelLoadRequest = AssetLoadRequest();
		m_ModelLoadPath.clear();
		m_ModelLoadStarted = false;
	}
}

void VulkanSceneViewport::Orbit(float DeltaX, float DeltaY)
{
	m_Yaw += DeltaX * 0.25f;
	m_Pitch = Clamp(m_Pitch - DeltaY * 0.25f, -85.0f, 85.0f);
}

void VulkanSceneViewport::Zoom(float Delta)
{
	m_Distance = Clamp(
		m_Distance * std::exp(-Delta * 0.15f),
		m_Radius * 0.25f,
		m_Radius * 50.0f);
}

bool VulkanSceneViewport::HasRenderTarget() const
{
	return m_ColorTexture && m_FrameBuffer;
}

const RHITexture* VulkanSceneViewport::GetColorTexture() const
{
	return m_ColorTexture.get();
}

bool VulkanSceneViewport::CreateShaderModule(const std::filesystem::path& Path, vk::ShaderModule& OutModule)
{
	const std::vector<uint32_t> Spirv = LoadSpirv(Path);
	if (Spirv.empty())
	{
		return false;
	}

	vk::ShaderModuleCreateInfo CreateInfo;
	CreateInfo.setCodeSize(Spirv.size() * sizeof(uint32_t))
		.setPCode(Spirv.data());

	VERIFY_VK(m_Device.GetNative().createShaderModule(&CreateInfo, VK_ALLOCATION_CALLBACKS, &OutModule));
	return true;
}

bool VulkanSceneViewport::CreateShaderModules()
{
	const std::filesystem::path ShaderPath = Paths::ShaderBinaryPath();
	return CreateShaderModule(ShaderPath / "SceneModel.vert.spv", m_ModelVertexShader) &&
		CreateShaderModule(ShaderPath / "SceneModel.frag.spv", m_ModelFragmentShader) &&
		CreateShaderModule(ShaderPath / "SceneGrid.vert.spv", m_GridVertexShader) &&
		CreateShaderModule(ShaderPath / "SceneGrid.frag.spv", m_GridFragmentShader);
}

bool VulkanSceneViewport::CreateRenderPass()
{
	vk::AttachmentDescription ColorAttachment;
	ColorAttachment.setFormat(m_ColorFormat)
		.setSamples(vk::SampleCountFlagBits::e1)
		.setLoadOp(vk::AttachmentLoadOp::eClear)
		.setStoreOp(vk::AttachmentStoreOp::eStore)
		.setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
		.setStencilStoreOp(vk::AttachmentStoreOp::eDontCare)
		.setInitialLayout(vk::ImageLayout::eUndefined)
		.setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

	vk::AttachmentDescription DepthAttachment;
	DepthAttachment.setFormat(m_DepthFormat)
		.setSamples(vk::SampleCountFlagBits::e1)
		.setLoadOp(vk::AttachmentLoadOp::eClear)
		.setStoreOp(vk::AttachmentStoreOp::eDontCare)
		.setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
		.setStencilStoreOp(vk::AttachmentStoreOp::eDontCare)
		.setInitialLayout(vk::ImageLayout::eUndefined)
		.setFinalLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal);

	const vk::AttachmentReference ColorReference(0u, vk::ImageLayout::eColorAttachmentOptimal);
	const vk::AttachmentReference DepthReference(1u, vk::ImageLayout::eDepthStencilAttachmentOptimal);

	vk::SubpassDescription Subpass;
	Subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
		.setColorAttachmentCount(1u)
		.setPColorAttachments(&ColorReference)
		.setPDepthStencilAttachment(&DepthReference);

	vk::SubpassDependency Dependency;
	Dependency.setSrcSubpass(VK_SUBPASS_EXTERNAL)
		.setDstSubpass(0u)
		.setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput |
			vk::PipelineStageFlagBits::eEarlyFragmentTests |
			vk::PipelineStageFlagBits::eLateFragmentTests)
		.setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput |
			vk::PipelineStageFlagBits::eEarlyFragmentTests |
			vk::PipelineStageFlagBits::eLateFragmentTests)
		.setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite |
			vk::AccessFlagBits::eDepthStencilAttachmentWrite)
		.setDstAccessMask(vk::AccessFlagBits::eColorAttachmentWrite |
			vk::AccessFlagBits::eDepthStencilAttachmentRead |
			vk::AccessFlagBits::eDepthStencilAttachmentWrite);

	const vk::AttachmentDescription Attachments[]{ColorAttachment, DepthAttachment};

	vk::RenderPassCreateInfo CreateInfo;
	CreateInfo.setAttachmentCount(static_cast<uint32_t>(std::size(Attachments)))
		.setPAttachments(Attachments)
		.setSubpassCount(1u)
		.setPSubpasses(&Subpass)
		.setDependencyCount(1u)
		.setPDependencies(&Dependency);

	VERIFY_VK(m_Device.GetNative().createRenderPass(&CreateInfo, VK_ALLOCATION_CALLBACKS, &m_RenderPass));
	return true;
}

bool VulkanSceneViewport::CreateDescriptorSetLayout()
{
	const vk::DescriptorSetLayoutBinding Bindings[]
	{
		vk::DescriptorSetLayoutBinding(0u, vk::DescriptorType::eSampledImage, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(1u, vk::DescriptorType::eSampler, 1u, vk::ShaderStageFlagBits::eFragment)
	};

	vk::DescriptorSetLayoutCreateInfo CreateInfo;
	CreateInfo.setBindingCount(static_cast<uint32_t>(std::size(Bindings)))
		.setPBindings(Bindings);

	VERIFY_VK(m_Device.GetNative().createDescriptorSetLayout(&CreateInfo, VK_ALLOCATION_CALLBACKS, &m_MaterialSetLayout));
	return true;
}

bool VulkanSceneViewport::CreatePipelineLayout()
{
	vk::PushConstantRange PushConstantRange;
	PushConstantRange.setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment)
		.setOffset(0u)
		.setSize(sizeof(PushConstants));

	vk::PipelineLayoutCreateInfo CreateInfo;
	CreateInfo.setSetLayoutCount(1u)
		.setPSetLayouts(&m_MaterialSetLayout)
		.setPushConstantRangeCount(1u)
		.setPPushConstantRanges(&PushConstantRange);

	VERIFY_VK(m_Device.GetNative().createPipelineLayout(&CreateInfo, VK_ALLOCATION_CALLBACKS, &m_PipelineLayout));
	return true;
}

bool VulkanSceneViewport::CreatePipeline(vk::Pipeline& OutPipeline, vk::ShaderModule VertexShader, vk::ShaderModule FragmentShader, bool IsGrid)
{
	vk::VertexInputBindingDescription VertexBinding;
	std::vector<vk::VertexInputAttributeDescription> VertexAttributes;

	if (IsGrid)
	{
		VertexBinding.setBinding(0u)
			.setStride(sizeof(float) * 2u)
			.setInputRate(vk::VertexInputRate::eVertex);
		VertexAttributes.emplace_back(0u, 0u, vk::Format::eR32G32Sfloat, 0u);
	}
	else
	{
		VertexBinding.setBinding(0u)
			.setStride(sizeof(ModelVertex))
			.setInputRate(vk::VertexInputRate::eVertex);
		VertexAttributes.emplace_back(0u, 0u, vk::Format::eR32G32B32Sfloat, static_cast<uint32_t>(offsetof(ModelVertex, Position)));
		VertexAttributes.emplace_back(1u, 0u, vk::Format::eR32G32B32Sfloat, static_cast<uint32_t>(offsetof(ModelVertex, Normal)));
		VertexAttributes.emplace_back(2u, 0u, vk::Format::eR32G32Sfloat, static_cast<uint32_t>(offsetof(ModelVertex, UV)));
		VertexAttributes.emplace_back(3u, 0u, vk::Format::eR32G32B32A32Sfloat, static_cast<uint32_t>(offsetof(ModelVertex, Color)));
	}

	vk::PipelineVertexInputStateCreateInfo VertexInputState;
	VertexInputState.setVertexBindingDescriptionCount(1u)
		.setPVertexBindingDescriptions(&VertexBinding)
		.setVertexAttributeDescriptionCount(static_cast<uint32_t>(VertexAttributes.size()))
		.setPVertexAttributeDescriptions(VertexAttributes.data());

	vk::PipelineInputAssemblyStateCreateInfo InputAssemblyState;
	InputAssemblyState.setTopology(vk::PrimitiveTopology::eTriangleList)
		.setPrimitiveRestartEnable(false);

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
	DepthStencilState.setDepthTestEnable(true)
		.setDepthWriteEnable(!IsGrid)
		.setDepthCompareOp(vk::CompareOp::eLessOrEqual)
		.setDepthBoundsTestEnable(false)
		.setStencilTestEnable(false);

	vk::PipelineColorBlendAttachmentState BlendAttachment;
	BlendAttachment.setBlendEnable(IsGrid)
		.setSrcColorBlendFactor(IsGrid ? vk::BlendFactor::eSrcAlpha : vk::BlendFactor::eOne)
		.setDstColorBlendFactor(IsGrid ? vk::BlendFactor::eOneMinusSrcAlpha : vk::BlendFactor::eZero)
		.setColorBlendOp(vk::BlendOp::eAdd)
		.setSrcAlphaBlendFactor(vk::BlendFactor::eOne)
		.setDstAlphaBlendFactor(IsGrid ? vk::BlendFactor::eOneMinusSrcAlpha : vk::BlendFactor::eZero)
		.setAlphaBlendOp(vk::BlendOp::eAdd)
		.setColorWriteMask(vk::ColorComponentFlagBits::eR |
			vk::ColorComponentFlagBits::eG |
			vk::ColorComponentFlagBits::eB |
			vk::ColorComponentFlagBits::eA);

	vk::PipelineColorBlendStateCreateInfo BlendState;
	BlendState.setAttachmentCount(1u)
		.setPAttachments(&BlendAttachment);

	const vk::DynamicState DynamicStates[]{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
	vk::PipelineDynamicStateCreateInfo DynamicState;
	DynamicState.setDynamicStateCount(static_cast<uint32_t>(std::size(DynamicStates)))
		.setPDynamicStates(DynamicStates);

	vk::PipelineShaderStageCreateInfo ShaderStages[2];
	ShaderStages[0].setStage(vk::ShaderStageFlagBits::eVertex)
		.setModule(VertexShader)
		.setPName("main");
	ShaderStages[1].setStage(vk::ShaderStageFlagBits::eFragment)
		.setModule(FragmentShader)
		.setPName("main");

	vk::GraphicsPipelineCreateInfo CreateInfo;
	CreateInfo.setStageCount(static_cast<uint32_t>(std::size(ShaderStages)))
		.setPStages(ShaderStages)
		.setPVertexInputState(&VertexInputState)
		.setPInputAssemblyState(&InputAssemblyState)
		.setPViewportState(&ViewportState)
		.setPRasterizationState(&RasterizationState)
		.setPMultisampleState(&MultisampleState)
		.setPDepthStencilState(&DepthStencilState)
		.setPColorBlendState(&BlendState)
		.setPDynamicState(&DynamicState)
		.setLayout(m_PipelineLayout)
		.setRenderPass(m_RenderPass)
		.setSubpass(0u);

	VERIFY_VK(m_Device.GetNative().createGraphicsPipelines(nullptr, 1u, &CreateInfo, VK_ALLOCATION_CALLBACKS, &OutPipeline));
	return true;
}

bool VulkanSceneViewport::CreatePipelines()
{
	return CreatePipeline(m_ModelPipeline, m_ModelVertexShader, m_ModelFragmentShader, false) &&
		CreatePipeline(m_GridPipeline, m_GridVertexShader, m_GridFragmentShader, true);
}

void VulkanSceneViewport::WriteMaterialDescriptor(vk::DescriptorSet Set, vk::ImageView View) const
{
	const vk::Sampler Sampler = static_cast<const VulkanSampler*>(m_Sampler.get())->GetNative();
	const vk::DescriptorImageInfo ImageInfo(Sampler, View, vk::ImageLayout::eShaderReadOnlyOptimal);
	const vk::WriteDescriptorSet Writes[]
	{
		vk::WriteDescriptorSet(Set, 0u, 0u, 1u, vk::DescriptorType::eSampledImage, &ImageInfo, nullptr, nullptr),
		vk::WriteDescriptorSet(Set, 1u, 0u, 1u, vk::DescriptorType::eSampler, &ImageInfo, nullptr, nullptr)
	};

	m_Device.GetNative().updateDescriptorSets(static_cast<uint32_t>(std::size(Writes)), Writes, 0u, nullptr);
}

bool VulkanSceneViewport::CreateDefaultMaterialDescriptor()
{
	if (m_DefaultMaterialPool)
	{
		m_Device.GetNative().destroy(m_DefaultMaterialPool, VK_ALLOCATION_CALLBACKS);
		m_DefaultMaterialPool = nullptr;
	}
	m_DefaultMaterialSet = nullptr;

	const vk::DescriptorPoolSize PoolSizes[]
	{
		vk::DescriptorPoolSize(vk::DescriptorType::eSampledImage, 1u),
		vk::DescriptorPoolSize(vk::DescriptorType::eSampler, 1u)
	};

	vk::DescriptorPoolCreateInfo PoolCreateInfo;
	PoolCreateInfo.setMaxSets(1u)
		.setPoolSizeCount(static_cast<uint32_t>(std::size(PoolSizes)))
		.setPPoolSizes(PoolSizes);
	VERIFY_VK(m_Device.GetNative().createDescriptorPool(&PoolCreateInfo, VK_ALLOCATION_CALLBACKS, &m_DefaultMaterialPool));

	vk::DescriptorSetAllocateInfo AllocateInfo;
	AllocateInfo.setDescriptorPool(m_DefaultMaterialPool)
		.setDescriptorSetCount(1u)
		.setPSetLayouts(&m_MaterialSetLayout);
	VERIFY_VK(m_Device.GetNative().allocateDescriptorSets(&AllocateInfo, &m_DefaultMaterialSet));

	WriteMaterialDescriptor(m_DefaultMaterialSet, m_WhiteTextureView);
	return true;
}

bool VulkanSceneViewport::CreateDefaultResources()
{
	RHISamplerDesc SamplerDesc;
	SamplerDesc.SetMinMagFilter(ERHIFilter::Linear)
		.SetMipmapMode(ERHIFilter::Linear)
		.SetAddressModeU(ERHISamplerAddressMode::Repeat)
		.SetAddressModeV(ERHISamplerAddressMode::Repeat)
		.SetAddressModeW(ERHISamplerAddressMode::Repeat)
		.SetCompareOp(ERHICompareFunc::Always)
		.SetName("SceneViewportSampler");
	m_Sampler = m_Device.CreateSampler(SamplerDesc);
	if (!m_Sampler)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to create the material sampler.");
		return false;
	}

	const uint8_t WhitePixel[4u]{255u, 255u, 255u, 255u};
	RHITextureDesc WhiteDesc;
	WhiteDesc.SetWidth(1u)
		.SetHeight(1u)
		.SetDepth(1u)
		.SetNumArrayLayer(1u)
		.SetNumMipLevel(1u)
		.SetFormat(ERHIFormat::RGBA8_UNorm)
		.SetDimension(ERHITextureDimension::T_2D)
		.SetSampleCount(ERHISampleCount::Sample_1_Bit)
		.SetUsages(ERHIBufferUsageFlags::ShaderResource)
		.SetPermanentState(ERHIResourceState::ShaderResource)
		.SetBulkData(sizeof(WhitePixel), WhitePixel)
		.SetName("SceneViewportWhiteTexture");
	m_WhiteTexture = m_Device.CreateTexture(WhiteDesc);
	if (!m_WhiteTexture)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to create the default material texture.");
		return false;
	}

	m_WhiteTextureView = CreateTextureView(*m_WhiteTexture, vk::Format::eR8G8B8A8Unorm, vk::ImageAspectFlagBits::eColor);
	if (!m_WhiteTextureView)
	{
		return false;
	}

	return CreateDefaultMaterialDescriptor();
}

bool VulkanSceneViewport::CreateGridVertexBuffer()
{
	const float Vertices[]{
		-1.0f, -1.0f,
		 1.0f, -1.0f,
		-1.0f,  1.0f,
		-1.0f,  1.0f,
		 1.0f, -1.0f,
		 1.0f,  1.0f
	};

	RHIBufferDesc BufferDesc;
	BufferDesc.SetSize(sizeof(Vertices))
		.SetUsages(ERHIBufferUsageFlags::VertexBuffer)
		.SetAccessFlags(ERHIDeviceAccessFlags::GpuRead)
		.SetInitialData(Vertices)
		.SetName("SceneViewportGridQuad");
	m_GridVertexBuffer = m_Device.CreateBuffer(BufferDesc);
	if (!m_GridVertexBuffer)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to create the grid vertex buffer.");
		return false;
	}

	m_Device.WaitIdle();
	return true;
}

vk::ImageView VulkanSceneViewport::CreateTextureView(const RHITexture& Texture, vk::Format Format, vk::ImageAspectFlags Aspect) const
{
	const VulkanTexture& NativeTexture = static_cast<const VulkanTexture&>(Texture);

	vk::ImageViewCreateInfo CreateInfo;
	CreateInfo.setImage(NativeTexture.GetNative())
		.setViewType(vk::ImageViewType::e2D)
		.setFormat(Format)
		.setComponents(vk::ComponentMapping())
		.setSubresourceRange(vk::ImageSubresourceRange(Aspect, 0u, 1u, 0u, 1u));

	vk::ImageView View;
	VERIFY_VK(m_Device.GetNative().createImageView(&CreateInfo, VK_ALLOCATION_CALLBACKS, &View));
	return View;
}

bool VulkanSceneViewport::CreateModelDescriptorPool(uint32_t MaterialCount)
{
	if (m_ModelMaterialPool)
	{
		m_Device.GetNative().destroy(m_ModelMaterialPool, VK_ALLOCATION_CALLBACKS);
		m_ModelMaterialPool = nullptr;
	}
	m_MaterialSets.clear();

	if (MaterialCount == 0u)
	{
		return true;
	}

	const vk::DescriptorPoolSize PoolSizes[]
	{
		vk::DescriptorPoolSize(vk::DescriptorType::eSampledImage, MaterialCount),
		vk::DescriptorPoolSize(vk::DescriptorType::eSampler, MaterialCount)
	};

	vk::DescriptorPoolCreateInfo PoolCreateInfo;
	PoolCreateInfo.setMaxSets(MaterialCount)
		.setPoolSizeCount(static_cast<uint32_t>(std::size(PoolSizes)))
		.setPPoolSizes(PoolSizes);
	VERIFY_VK(m_Device.GetNative().createDescriptorPool(&PoolCreateInfo, VK_ALLOCATION_CALLBACKS, &m_ModelMaterialPool));

	std::vector<vk::DescriptorSetLayout> Layouts(MaterialCount, m_MaterialSetLayout);
	vk::DescriptorSetAllocateInfo AllocateInfo;
	AllocateInfo.setDescriptorPool(m_ModelMaterialPool)
		.setDescriptorSetCount(MaterialCount)
		.setPSetLayouts(Layouts.data());

	m_MaterialSets.resize(MaterialCount);
	VERIFY_VK(m_Device.GetNative().allocateDescriptorSets(&AllocateInfo, m_MaterialSets.data()));
	return true;
}

bool VulkanSceneViewport::LoadModel(const std::filesystem::path& Path)
{
	ModelData Data;
	std::string Error;
	bool Loaded = false;
	try
	{
		Loaded = ModelLoader::Load(Path, Data, Error);
	}
	catch (const std::exception& Exception)
	{
		Error = Exception.what();
		Loaded = false;
	}

	if (!Loaded)
	{
		LOG_ERROR(LogDefault, "SceneViewport: failed to load model \"{}\": {}", PathToUtf8(Path), Error);
		return false;
	}
	return LoadModelData(Data);
}

bool VulkanSceneViewport::LoadModelData(const ModelData& Data)
{
	m_Device.WaitIdle();
	DestroyModel();

	UpdateCameraFromBounds(Data);

	RHIBufferDesc VertexDesc;
	VertexDesc.SetSize(Data.Vertices.size() * sizeof(ModelVertex))
		.SetUsages(ERHIBufferUsageFlags::VertexBuffer)
		.SetAccessFlags(ERHIDeviceAccessFlags::GpuRead)
		.SetInitialData(Data.Vertices.data())
		.SetName("SceneViewportModelVertices");
	m_VertexBuffer = m_Device.CreateBuffer(VertexDesc);

	RHIBufferDesc IndexDesc;
	IndexDesc.SetSize(Data.Indices.size() * sizeof(uint32_t))
		.SetUsages(ERHIBufferUsageFlags::IndexBuffer)
		.SetAccessFlags(ERHIDeviceAccessFlags::GpuRead)
		.SetInitialData(Data.Indices.data())
		.SetName("SceneViewportModelIndices");
	m_IndexBuffer = m_Device.CreateBuffer(IndexDesc);

	if (!m_VertexBuffer || !m_IndexBuffer)
	{
		LOG_ERROR(LogDefault, "SceneViewport: failed to create model geometry buffers.");
		DestroyModel();
		return false;
	}

	m_ModelTextures.reserve(Data.Textures.size());
	m_ModelTextureViews.reserve(Data.Textures.size());
	for (const ModelTexture& Texture : Data.Textures)
	{
		RHITextureDesc TextureDesc;
		TextureDesc.SetWidth(Texture.Width)
			.SetHeight(Texture.Height)
			.SetDepth(1u)
			.SetNumArrayLayer(1u)
			.SetNumMipLevel(1u)
			.SetFormat(ERHIFormat::RGBA8_UNorm)
			.SetDimension(ERHITextureDimension::T_2D)
			.SetSampleCount(ERHISampleCount::Sample_1_Bit)
			.SetUsages(ERHIBufferUsageFlags::ShaderResource)
			.SetPermanentState(ERHIResourceState::ShaderResource)
			.SetBulkData(Texture.Pixels.size(), Texture.Pixels.data())
			.SetName("SceneViewportModelTexture");

		RHITexturePtr CreatedTexture = m_Device.CreateTexture(TextureDesc);
		if (!CreatedTexture)
		{
			LOG_WARNING(LogDefault, "SceneViewport: failed to upload model texture \"{}\".", Texture.Name.c_str());
			continue;
		}

		m_ModelTextures.push_back(std::move(CreatedTexture));
		m_ModelTextureViews.push_back(CreateTextureView(
			*m_ModelTextures.back(),
			vk::Format::eR8G8B8A8Unorm,
			vk::ImageAspectFlagBits::eColor));
	}

	if (!CreateModelDescriptorPool(static_cast<uint32_t>(Data.Materials.size())))
	{
		DestroyModel();
		return false;
	}

	for (uint32_t MaterialIndex = 0u; MaterialIndex < static_cast<uint32_t>(Data.Materials.size()); ++MaterialIndex)
	{
		const ModelMaterial& Material = Data.Materials[MaterialIndex];
		vk::ImageView View = m_WhiteTextureView;
		if (Material.TextureIndex >= 0 &&
			static_cast<size_t>(Material.TextureIndex) < m_ModelTextureViews.size())
		{
			View = m_ModelTextureViews[static_cast<size_t>(Material.TextureIndex)];
		}
		WriteMaterialDescriptor(m_MaterialSets[MaterialIndex], View);
	}

	m_Draws = Data.Draws;
	m_Materials = Data.Materials;
	m_Nodes = Data.Nodes;
	m_Animations = Data.Animations;
	m_PreviewOffset[0] = Data.PreviewOffset[0];
	m_PreviewOffset[1] = Data.PreviewOffset[1];
	m_PreviewOffset[2] = Data.PreviewOffset[2];
	m_AnimationTime = 0.0f;
	m_AnimationDuration = m_Animations.empty() ? 0.0f : m_Animations.front().Duration;
	m_LastAnimationTime = std::chrono::steady_clock::now();
	m_HasModel = true;

	m_Device.WaitIdle();
	return true;
}

void VulkanSceneViewport::DestroyModel()
{
	m_Device.WaitIdle();

	const vk::Device NativeDevice = m_Device.GetNative();
	if (m_ModelMaterialPool)
	{
		NativeDevice.destroy(m_ModelMaterialPool, VK_ALLOCATION_CALLBACKS);
		m_ModelMaterialPool = nullptr;
	}
	m_MaterialSets.clear();
	m_Materials.clear();
	m_Draws.clear();
	m_Nodes.clear();
	m_Animations.clear();
	m_NodeWorldMatrices.clear();
	m_PreviewOffset[0] = m_PreviewOffset[1] = m_PreviewOffset[2] = 0.0f;
	m_AnimationTime = 0.0f;
	m_AnimationDuration = 0.0f;

	for (vk::ImageView& View : m_ModelTextureViews)
	{
		if (View)
		{
			NativeDevice.destroy(View, VK_ALLOCATION_CALLBACKS);
			View = nullptr;
		}
	}
	m_ModelTextureViews.clear();
	m_ModelTextures.clear();

	m_VertexBuffer.reset();
	m_IndexBuffer.reset();
	m_HasModel = false;
}

void VulkanSceneViewport::UpdateCameraFromBounds(const ModelData& Data)
{
	const float SizeX = Data.Max[0] - Data.Min[0];
	const float SizeY = Data.Max[1] - Data.Min[1];
	const float SizeZ = Data.Max[2] - Data.Min[2];
	m_Radius = std::max(0.001f, 0.5f * std::sqrt(SizeX * SizeX + SizeY * SizeY + SizeZ * SizeZ));
	m_TargetX = (Data.Min[0] + Data.Max[0]) * 0.5f;
	m_TargetY = (Data.Min[1] + Data.Max[1]) * 0.5f;
	m_TargetZ = (Data.Min[2] + Data.Max[2]) * 0.5f;

	m_Yaw = 45.0f;
	m_Pitch = 25.0f;
	m_Distance = m_Radius / std::sin(CameraFovRadians * 0.5f) * 1.15f;
	m_NearPlane = std::max(m_Radius * 0.01f, 0.001f);
	m_FarPlane = std::max(m_Radius * 100.0f, 10.0f);
	m_GridSpacing = m_Radius / 10.0f;
	m_GridFade = m_Radius * 30.0f;
	m_GridExtent = m_GridFade * 1.5f;
}

bool VulkanSceneViewport::CreateRenderTarget(uint32_t Width, uint32_t Height)
{
	RHITextureDesc ColorDesc;
	ColorDesc.SetWidth(Width)
		.SetHeight(Height)
		.SetDepth(1u)
		.SetNumArrayLayer(1u)
		.SetNumMipLevel(1u)
		.SetFormat(ERHIFormat::RGBA8_UNorm)
		.SetDimension(ERHITextureDimension::T_2D)
		.SetSampleCount(ERHISampleCount::Sample_1_Bit)
		.SetUsages(ERHIBufferUsageFlags::RenderTarget | ERHIBufferUsageFlags::ShaderResource)
		.SetPermanentState(ERHIResourceState::ShaderResource)
		.SetName("SceneViewportColor");
	m_ColorTexture = m_Device.CreateTexture(ColorDesc);

	RHITextureDesc DepthDesc;
	DepthDesc.SetWidth(Width)
		.SetHeight(Height)
		.SetDepth(1u)
		.SetNumArrayLayer(1u)
		.SetNumMipLevel(1u)
		.SetFormat(ERHIFormat::D32_Float)
		.SetDimension(ERHITextureDimension::T_2D)
		.SetSampleCount(ERHISampleCount::Sample_1_Bit)
		.SetUsages(ERHIBufferUsageFlags::DepthStencil)
		.SetPermanentState(ERHIResourceState::DepthWrite)
		.SetName("SceneViewportDepth");
	m_DepthTexture = m_Device.CreateTexture(DepthDesc);

	if (!m_ColorTexture || !m_DepthTexture)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to allocate the {}x{} render target.", Width, Height);
		m_ColorTexture.reset();
		m_DepthTexture.reset();
		return false;
	}

	m_ColorView = CreateTextureView(*m_ColorTexture, m_ColorFormat, vk::ImageAspectFlagBits::eColor);
	m_DepthView = CreateTextureView(*m_DepthTexture, m_DepthFormat, vk::ImageAspectFlagBits::eDepth);

	vk::ImageView Attachments[]{m_ColorView, m_DepthView};
	vk::FramebufferCreateInfo FrameBufferInfo;
	FrameBufferInfo.setRenderPass(m_RenderPass)
		.setAttachmentCount(static_cast<uint32_t>(std::size(Attachments)))
		.setPAttachments(Attachments)
		.setWidth(Width)
		.setHeight(Height)
		.setLayers(1u);
	VERIFY_VK(m_Device.GetNative().createFramebuffer(&FrameBufferInfo, VK_ALLOCATION_CALLBACKS, &m_FrameBuffer));

	m_TargetWidth = Width;
	m_TargetHeight = Height;
	return true;
}

void VulkanSceneViewport::DestroyRenderTarget(RenderTarget& Target)
{
	const vk::Device NativeDevice = m_Device.GetNative();
	if (Target.FrameBuffer)
	{
		NativeDevice.destroy(Target.FrameBuffer, VK_ALLOCATION_CALLBACKS);
		Target.FrameBuffer = nullptr;
	}
	if (Target.ColorView)
	{
		NativeDevice.destroy(Target.ColorView, VK_ALLOCATION_CALLBACKS);
		Target.ColorView = nullptr;
	}
	if (Target.DepthView)
	{
		NativeDevice.destroy(Target.DepthView, VK_ALLOCATION_CALLBACKS);
		Target.DepthView = nullptr;
	}

	Target.ColorTexture.reset();
	Target.DepthTexture.reset();
	Target.Width = 0u;
	Target.Height = 0u;
}

void VulkanSceneViewport::RetireCurrentTarget()
{
	RenderTarget Target;
	Target.ColorTexture = std::move(m_ColorTexture);
	Target.DepthTexture = std::move(m_DepthTexture);
	Target.ColorView = m_ColorView;
	Target.DepthView = m_DepthView;
	Target.FrameBuffer = m_FrameBuffer;
	Target.Width = m_TargetWidth;
	Target.Height = m_TargetHeight;

	m_ColorView = nullptr;
	m_DepthView = nullptr;
	m_FrameBuffer = nullptr;
	m_TargetWidth = 0u;
	m_TargetHeight = 0u;

	if (Target.ColorTexture || Target.FrameBuffer)
	{
		m_RetiredTargets.push_back(std::move(Target));
	}
}

void VulkanSceneViewport::RecordScene(vk::CommandBuffer Command, uint32_t Width, uint32_t Height)
{
	const float Yaw = m_Yaw * Pi / 180.0f;
	const float Pitch = m_Pitch * Pi / 180.0f;
	const float CosPitch = std::cos(Pitch);
	const float EyeX = m_TargetX + m_Distance * CosPitch * std::sin(Yaw);
	const float EyeY = m_TargetY + m_Distance * std::sin(Pitch);
	const float EyeZ = m_TargetZ + m_Distance * CosPitch * std::cos(Yaw);

	if (!m_Animations.empty() && m_AnimationDuration > 0.0f)
	{
		const auto Now = std::chrono::steady_clock::now();
		const float Elapsed = std::chrono::duration<float>(Now - m_LastAnimationTime).count();
		m_LastAnimationTime = Now;
		m_AnimationTime += std::clamp(Elapsed, 0.0f, 0.1f);
		if (m_AnimationTime >= m_AnimationDuration)
		{
			m_AnimationTime = std::fmod(m_AnimationTime, m_AnimationDuration);
		}
	}

	const int32_t AnimationIndex = m_Animations.empty() ? -1 : 0;
	ModelLoader::EvaluatePose(m_Nodes, m_Animations, AnimationIndex, m_AnimationTime, m_NodeWorldMatrices);
	if (!m_NodeWorldMatrices.empty())
	{
		const Math::Matrix OffsetMatrix = Math::Matrix::Translation(
			m_PreviewOffset[0],
			m_PreviewOffset[1],
			m_PreviewOffset[2]);
		for (Math::Matrix& Matrix : m_NodeWorldMatrices)
		{
			Matrix = Matrix * OffsetMatrix;
		}
	}

	const Math::Matrix View = Math::Matrix::LookAtRH(
		Math::Vector3(EyeX, EyeY, EyeZ),
		Math::Vector3(m_TargetX, m_TargetY, m_TargetZ),
		Math::Vector3(0.0f, 1.0f, 0.0f));
	const Math::Matrix Projection = Math::Matrix::PerspectiveFovRH(
		CameraFovRadians,
		static_cast<float>(Width) / static_cast<float>(Height),
		m_NearPlane,
		m_FarPlane);
	const Math::Matrix ViewProjection = View * Projection;

	PushConstants Constants{};
	Constants.Col0[0] = ViewProjection._11;
	Constants.Col0[1] = ViewProjection._21;
	Constants.Col0[2] = ViewProjection._31;
	Constants.Col0[3] = ViewProjection._41;
	Constants.Col1[0] = ViewProjection._12;
	Constants.Col1[1] = ViewProjection._22;
	Constants.Col1[2] = ViewProjection._32;
	Constants.Col1[3] = ViewProjection._42;
	Constants.Col2[0] = ViewProjection._13;
	Constants.Col2[1] = ViewProjection._23;
	Constants.Col2[2] = ViewProjection._33;
	Constants.Col2[3] = ViewProjection._43;
	Constants.Col3[0] = ViewProjection._14;
	Constants.Col3[1] = ViewProjection._24;
	Constants.Col3[2] = ViewProjection._34;
	Constants.Col3[3] = ViewProjection._44;

	vk::ClearValue ClearValues[2];
	ClearValues[0].color = vk::ClearColorValue(std::array<float, 4u>{0.12f, 0.12f, 0.14f, 1.0f});
	ClearValues[1].depthStencil = vk::ClearDepthStencilValue(1.0f, 0u);

	vk::RenderPassBeginInfo BeginInfo;
	BeginInfo.setRenderPass(m_RenderPass)
		.setFramebuffer(m_FrameBuffer)
		.setRenderArea(vk::Rect2D(vk::Offset2D(0, 0), vk::Extent2D(Width, Height)))
		.setClearValueCount(static_cast<uint32_t>(std::size(ClearValues)))
		.setPClearValues(ClearValues);

	Command.beginRenderPass(&BeginInfo, vk::SubpassContents::eInline);

	const vk::Viewport Viewport(0.0f, 0.0f, static_cast<float>(Width), static_cast<float>(Height), 0.0f, 1.0f);
	const vk::Rect2D Scissor(vk::Offset2D(0, 0), vk::Extent2D(Width, Height));
	Command.setViewport(0u, 1u, &Viewport);
	Command.setScissor(0u, 1u, &Scissor);

	const vk::DeviceSize BufferOffset = 0ull;

	if (m_HasModel && m_VertexBuffer && m_IndexBuffer && !m_Draws.empty() &&
		!m_Materials.empty() && !m_MaterialSets.empty())
	{
		Command.bindPipeline(vk::PipelineBindPoint::eGraphics, m_ModelPipeline);

		const vk::Buffer VertexBuffer = static_cast<const VulkanBuffer*>(m_VertexBuffer.get())->GetNative();
		const vk::Buffer IndexBuffer = static_cast<const VulkanBuffer*>(m_IndexBuffer.get())->GetNative();
		Command.bindVertexBuffers(0u, 1u, &VertexBuffer, &BufferOffset);
		Command.bindIndexBuffer(IndexBuffer, 0ull, vk::IndexType::eUint32);

		for (const ModelDraw& Draw : m_Draws)
		{
			if (Draw.NodeIndex < 0 || static_cast<size_t>(Draw.NodeIndex) >= m_NodeWorldMatrices.size())
			{
				continue;
			}
			const uint32_t MaterialIndex = std::min<uint32_t>(
				Draw.MaterialIndex,
				static_cast<uint32_t>(m_Materials.size()) - 1u);
			const Math::Matrix& ModelMatrix = m_NodeWorldMatrices[static_cast<size_t>(Draw.NodeIndex)];
			Constants.Model0[0] = ModelMatrix._11;
			Constants.Model0[1] = ModelMatrix._21;
			Constants.Model0[2] = ModelMatrix._31;
			Constants.Model0[3] = ModelMatrix._41;
			Constants.Model1[0] = ModelMatrix._12;
			Constants.Model1[1] = ModelMatrix._22;
			Constants.Model1[2] = ModelMatrix._32;
			Constants.Model1[3] = ModelMatrix._42;
			Constants.Model2[0] = ModelMatrix._13;
			Constants.Model2[1] = ModelMatrix._23;
			Constants.Model2[2] = ModelMatrix._33;
			Constants.Model2[3] = ModelMatrix._43;
			Constants.Model3[0] = ModelMatrix._14;
			Constants.Model3[1] = ModelMatrix._24;
			Constants.Model3[2] = ModelMatrix._34;
			Constants.Model3[3] = ModelMatrix._44;

			Command.pushConstants(
				m_PipelineLayout,
				vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
				0u,
				sizeof(Constants),
				&Constants);

			const vk::DescriptorSet MaterialSet = m_MaterialSets[MaterialIndex];
			Command.bindDescriptorSets(
				vk::PipelineBindPoint::eGraphics,
				m_PipelineLayout,
				0u,
				1u,
				&MaterialSet,
				0u,
				nullptr);

			Command.drawIndexed(
				Draw.IndexCount,
				1u,
				Draw.FirstIndex,
				0,
				0u);
		}
	}

	Command.bindPipeline(vk::PipelineBindPoint::eGraphics, m_GridPipeline);
	Constants.Model0[0] = m_GridSpacing;
	Constants.Model0[1] = m_GridFade;
	Constants.Model0[2] = m_GridExtent;
	Constants.Model0[3] = 0.0f;
	Constants.Model1[0] = EyeX;
	Constants.Model1[1] = EyeY;
	Constants.Model1[2] = EyeZ;
	Constants.Model1[3] = 0.0f;
	Constants.Model2[0] = Constants.Model2[1] = Constants.Model2[2] = Constants.Model2[3] = 0.0f;
	Constants.Model3[0] = Constants.Model3[1] = Constants.Model3[2] = Constants.Model3[3] = 0.0f;

	Command.pushConstants(
		m_PipelineLayout,
		vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
		0u,
		sizeof(Constants),
		&Constants);

	Command.bindDescriptorSets(
		vk::PipelineBindPoint::eGraphics,
		m_PipelineLayout,
		0u,
		1u,
		&m_DefaultMaterialSet,
		0u,
		nullptr);

	const vk::Buffer GridVertexBuffer = static_cast<const VulkanBuffer*>(m_GridVertexBuffer.get())->GetNative();
	Command.bindVertexBuffers(0u, 1u, &GridVertexBuffer, &BufferOffset);
	Command.draw(6u, 1u, 0u, 0u);

	Command.endRenderPass();

	const vk::Image ColorImage = static_cast<const VulkanTexture*>(m_ColorTexture.get())->GetNative();
	vk::ImageMemoryBarrier Barrier;
	Barrier.setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite)
		.setDstAccessMask(vk::AccessFlagBits::eShaderRead)
		.setOldLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
		.setNewLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
		.setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
		.setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
		.setImage(ColorImage)
		.setSubresourceRange(vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eColor, 0u, 1u, 0u, 1u));

	Command.pipelineBarrier(
		vk::PipelineStageFlagBits::eColorAttachmentOutput,
		vk::PipelineStageFlagBits::eFragmentShader,
		vk::DependencyFlags(),
		0u,
		nullptr,
		0u,
		nullptr,
		1u,
		&Barrier);
}

void VulkanSceneViewport::Render(RHICommandBuffer* CommandBuffer)
{
	if (!m_Initialized || !CommandBuffer)
	{
		return;
	}

	if (!m_RetiredTargets.empty())
	{
		m_Device.WaitIdle();
		for (RenderTarget& Target : m_RetiredTargets)
		{
			DestroyRenderTarget(Target);
		}
		m_RetiredTargets.clear();
	}

	if (m_HasPendingModel)
	{
		if (!m_ModelLoadStarted || m_ModelLoadPath != m_PendingModelPath)
		{
			m_ModelLoadPath = m_PendingModelPath;
			m_ModelLoadStarted = true;
			m_ModelLoadRequest = AssetLoadRequest();
			m_ModelLoadRequest.Path = PathToUtf8(m_PendingModelPath);
			m_ModelLoadRequest.Async = true;
			AssetDatabase::Get().RequestLoad(m_ModelLoadRequest);
		}

		const bool AssetFailed = !m_ModelLoadRequest.Target ||
			m_ModelLoadRequest.Target->IsLoadFailed() ||
			m_ModelLoadRequest.Target->IsCanceled();

		if (AssetFailed)
		{
			LOG_WARNING(LogDefault, "SceneViewport: asset import failed for \"{}\", falling back to the direct loader.", PathToUtf8(m_PendingModelPath));
			LoadModel(m_PendingModelPath);
			m_HasPendingModel = false;
			m_ModelLoadStarted = false;
			m_ModelLoadRequest = AssetLoadRequest();
		}
		else if (m_ModelLoadRequest.Target->IsReady())
		{
			const auto* LoadedScene = dynamic_cast<const AssimpScene*>(m_ModelLoadRequest.Target.get());
			if (LoadedScene && LoadedScene->PreviewModel)
			{
				LoadModelData(*LoadedScene->PreviewModel);
			}
			else
			{
				LOG_WARNING(LogDefault, "SceneViewport: imported asset has no preview data for \"{}\", falling back to the direct loader.", PathToUtf8(m_PendingModelPath));
				LoadModel(m_PendingModelPath);
			}

			m_HasPendingModel = false;
			m_ModelLoadStarted = false;
			m_ModelLoadRequest = AssetLoadRequest();
		}
	}

	if (m_RequestedWidth == 0u || m_RequestedHeight == 0u)
	{
		return;
	}

	if (!m_ColorTexture || m_TargetWidth != m_RequestedWidth || m_TargetHeight != m_RequestedHeight)
	{
		RetireCurrentTarget();
		if (!CreateRenderTarget(m_RequestedWidth, m_RequestedHeight))
		{
			return;
		}
	}

	auto VulkanCommand = static_cast<VulkanCommandBuffer*>(CommandBuffer);
	RecordScene(VulkanCommand->GetNative(), m_TargetWidth, m_TargetHeight);
}

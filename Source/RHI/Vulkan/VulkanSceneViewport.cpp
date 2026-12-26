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
#include "Asset/Mesh.h"
#include "Asset/TextureAsset.h"
#include "Rendering/Material.h"
#include "RHI/Vulkan/VulkanTypes.h"
#include "Scene/Scene.h"
#include "Scene/Components/StaticMeshComponent.h"
#include "Scene/Components/TransformComponent.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <exception>
#include <fstream>
#include <limits>
#include <unordered_map>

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

	void CopyChannelValue(const ModelAnimationChannel& Channel, size_t KeyIndex, float OutValue[4])
	{
		const size_t Components = Channel.Path == EModelAnimationPath::Rotation ? 4u : 3u;
		for (size_t Component = 0u; Component < Components; ++Component)
		{
			OutValue[Component] = Channel.Values[KeyIndex * Components + Component];
		}
	}

	void EvaluateChannel(const ModelAnimationChannel& Channel, float TimeSeconds, float OutValue[4])
	{
		const size_t KeyCount = Channel.Times.size();
		if (KeyCount == 0u || Channel.Values.empty())
		{
			return;
		}

		if (TimeSeconds <= Channel.Times.front())
		{
			CopyChannelValue(Channel, 0u, OutValue);
			return;
		}
		if (TimeSeconds >= Channel.Times.back())
		{
			CopyChannelValue(Channel, KeyCount - 1u, OutValue);
			return;
		}

		const auto NextIt = std::upper_bound(Channel.Times.begin(), Channel.Times.end(), TimeSeconds);
		const size_t NextIndex = static_cast<size_t>(std::distance(Channel.Times.begin(), NextIt));
		const size_t PrevIndex = NextIndex - 1u;

		if (Channel.Interpolation == EModelAnimationInterpolation::Step)
		{
			CopyChannelValue(Channel, PrevIndex, OutValue);
			return;
		}

		const float StartTime = Channel.Times[PrevIndex];
		const float EndTime = Channel.Times[NextIndex];
		const float Alpha = EndTime > StartTime ? (TimeSeconds - StartTime) / (EndTime - StartTime) : 0.0f;

		if (Channel.Path == EModelAnimationPath::Rotation)
		{
			const float* PrevValue = &Channel.Values[PrevIndex * 4u];
			const float* NextValue = &Channel.Values[NextIndex * 4u];
			const DirectX::XMVECTOR PrevQuat = DirectX::XMVectorSet(PrevValue[0], PrevValue[1], PrevValue[2], PrevValue[3]);
			const DirectX::XMVECTOR NextQuat = DirectX::XMVectorSet(NextValue[0], NextValue[1], NextValue[2], NextValue[3]);
			DirectX::XMVECTOR Result = DirectX::XMQuaternionSlerp(PrevQuat, NextQuat, Alpha);
			Result = DirectX::XMQuaternionNormalize(Result);
			DirectX::XMFLOAT4 Stored;
			DirectX::XMStoreFloat4(&Stored, Result);
			OutValue[0] = Stored.x;
			OutValue[1] = Stored.y;
			OutValue[2] = Stored.z;
			OutValue[3] = Stored.w;
		}
		else
		{
			const float* PrevValue = &Channel.Values[PrevIndex * 3u];
			const float* NextValue = &Channel.Values[NextIndex * 3u];
			for (size_t Component = 0u; Component < 3u; ++Component)
			{
				OutValue[Component] = PrevValue[Component] + (NextValue[Component] - PrevValue[Component]) * Alpha;
			}
		}
	}

	void EvaluateModelPose(
		const std::vector<ModelNode>& Nodes,
		const std::vector<ModelAnimation>& Animations,
		int32_t AnimationIndex,
		float TimeSeconds,
		std::vector<Math::Matrix>& OutNodeWorldMatrices)
	{
		const size_t NodeCount = Nodes.size();
		OutNodeWorldMatrices.resize(NodeCount);

		if (NodeCount == 0u)
		{
			return;
		}

		std::vector<DirectX::XMFLOAT3> Translations(NodeCount);
		std::vector<DirectX::XMFLOAT4> Rotations(NodeCount);
		std::vector<DirectX::XMFLOAT3> Scales(NodeCount);

		for (size_t Index = 0u; Index < NodeCount; ++Index)
		{
			const ModelNode& Node = Nodes[Index];
			Translations[Index] = DirectX::XMFLOAT3(Node.Translation[0], Node.Translation[1], Node.Translation[2]);
			Rotations[Index] = DirectX::XMFLOAT4(Node.Rotation[0], Node.Rotation[1], Node.Rotation[2], Node.Rotation[3]);
			Scales[Index] = DirectX::XMFLOAT3(Node.Scale[0], Node.Scale[1], Node.Scale[2]);
		}

		if (AnimationIndex >= 0 && static_cast<size_t>(AnimationIndex) < Animations.size())
		{
			const ModelAnimation& Animation = Animations[static_cast<size_t>(AnimationIndex)];
			for (const ModelAnimationChannel& Channel : Animation.Channels)
			{
				if (Channel.NodeIndex < 0 || static_cast<size_t>(Channel.NodeIndex) >= NodeCount)
				{
					continue;
				}

				float Value[4]{};
				EvaluateChannel(Channel, TimeSeconds, Value);
				const size_t Index = static_cast<size_t>(Channel.NodeIndex);
				switch (Channel.Path)
				{
				case EModelAnimationPath::Translation:
					Translations[Index] = DirectX::XMFLOAT3(Value[0], Value[1], Value[2]);
					break;
				case EModelAnimationPath::Rotation:
					Rotations[Index] = DirectX::XMFLOAT4(Value[0], Value[1], Value[2], Value[3]);
					break;
				case EModelAnimationPath::Scale:
					Scales[Index] = DirectX::XMFLOAT3(Value[0], Value[1], Value[2]);
					break;
				}
			}
		}

		std::vector<DirectX::XMMATRIX> WorldMatrices(NodeCount);

		for (size_t Index = 0u; Index < NodeCount; ++Index)
		{
			const DirectX::XMVECTOR Scale = DirectX::XMLoadFloat3(&Scales[Index]);
			const DirectX::XMVECTOR Rotation = DirectX::XMQuaternionNormalize(DirectX::XMLoadFloat4(&Rotations[Index]));
			const DirectX::XMVECTOR Translation = DirectX::XMLoadFloat3(&Translations[Index]);

			const DirectX::XMMATRIX Local = DirectX::XMMatrixMultiply(
				DirectX::XMMatrixMultiply(
					DirectX::XMMatrixScalingFromVector(Scale),
					DirectX::XMMatrixRotationQuaternion(Rotation)),
				DirectX::XMMatrixTranslationFromVector(Translation));

			const int32_t ParentIndex = Nodes[Index].Parent;
			const DirectX::XMMATRIX ParentWorld = (ParentIndex >= 0 && static_cast<size_t>(ParentIndex) < Index)
				? WorldMatrices[static_cast<size_t>(ParentIndex)]
				: DirectX::XMMatrixIdentity();

			WorldMatrices[Index] = DirectX::XMMatrixMultiply(Local, ParentWorld);
			MATRIX_STORE(&OutNodeWorldMatrices[Index], WorldMatrices[Index]);
		}
	}

	void TransformPoint(const Math::Matrix& Matrix, const float In[3], float Out[3])
	{
		Out[0] = In[0] * Matrix._11 + In[1] * Matrix._21 + In[2] * Matrix._31 + Matrix._41;
		Out[1] = In[0] * Matrix._12 + In[1] * Matrix._22 + In[2] * Matrix._32 + Matrix._42;
		Out[2] = In[0] * Matrix._13 + In[1] * Matrix._23 + In[2] * Matrix._33 + Matrix._43;
	}
}

VulkanSceneViewport::VulkanSceneViewport(VulkanDevice& Device)
	: Device(Device)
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

	Initialized = true;
}

VulkanSceneViewport::~VulkanSceneViewport()
{
	Device.WaitIdle();

	DestroyModel();

	for (RenderTarget& Target : RetiredTargets)
	{
		DestroyRenderTarget(Target);
	}
	RetiredTargets.clear();

	RenderTarget Current;
	Current.ColorTexture = std::move(ColorTexture);
	Current.DepthTexture = std::move(DepthTexture);
	Current.ColorView = ColorView;
	Current.DepthView = DepthView;
	Current.FrameBuffer = FrameBuffer;
	ColorView = nullptr;
	DepthView = nullptr;
	FrameBuffer = nullptr;
	DestroyRenderTarget(Current);

	const vk::Device NativeDevice = Device.GetNative();

	if (DefaultMaterialPool)
	{
		NativeDevice.destroy(DefaultMaterialPool, VK_ALLOCATION_CALLBACKS);
		DefaultMaterialPool = nullptr;
	}
	DefaultMaterialSet = nullptr;

	if (DefaultTextureView)
	{
		NativeDevice.destroy(DefaultTextureView, VK_ALLOCATION_CALLBACKS);
		DefaultTextureView = nullptr;
	}
	DefaultTexture.reset();
	DefaultMaterialBuffer.reset();
	Sampler.reset();
	GridVertexBuffer.reset();

	if (ModelPipeline)
	{
		NativeDevice.destroy(ModelPipeline, VK_ALLOCATION_CALLBACKS);
		ModelPipeline = nullptr;
	}
	if (GridPipeline)
	{
		NativeDevice.destroy(GridPipeline, VK_ALLOCATION_CALLBACKS);
		GridPipeline = nullptr;
	}
	if (SkyPipeline)
	{
		NativeDevice.destroy(SkyPipeline, VK_ALLOCATION_CALLBACKS);
		SkyPipeline = nullptr;
	}
	if (PipelineLayout)
	{
		NativeDevice.destroy(PipelineLayout, VK_ALLOCATION_CALLBACKS);
		PipelineLayout = nullptr;
	}
	if (MaterialSetLayout)
	{
		NativeDevice.destroy(MaterialSetLayout, VK_ALLOCATION_CALLBACKS);
		MaterialSetLayout = nullptr;
	}
	if (RenderPassHandle)
	{
		NativeDevice.destroy(RenderPassHandle, VK_ALLOCATION_CALLBACKS);
		RenderPassHandle = nullptr;
	}

	for (vk::ShaderModule* Module : {&ModelVertexShader, &ModelFragmentShader, &GridVertexShader, &GridFragmentShader, &SkyVertexShader, &SkyFragmentShader})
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
	RequestedWidth = std::max(1u, Width);
	RequestedHeight = std::max(1u, Height);
}

void VulkanSceneViewport::RequestModel(const std::filesystem::path& Path)
{
	if (!HasPendingModel || PendingModelPath != Path)
	{
		PendingModelPath = Path;
		HasPendingModel = true;
		ModelLoadRequest = AssetLoadRequest();
		ModelLoadPath.clear();
		ModelLoadStarted = false;
	}
}

void VulkanSceneViewport::Orbit(float DeltaX, float DeltaY)
{
	Yaw += DeltaX * 0.25f;
	Pitch = Clamp(Pitch - DeltaY * 0.25f, -85.0f, 85.0f);
}

void VulkanSceneViewport::GetViewOrientation(float& OutYaw, float& OutPitch) const
{
	OutYaw = Yaw;
	OutPitch = Pitch;
}

void VulkanSceneViewport::Zoom(float Delta)
{
	Distance = Clamp(
		Distance * std::exp(-Delta * 0.15f),
		Radius * 0.25f,
		Radius * 50.0f);
}

bool VulkanSceneViewport::HasRenderTarget() const
{
	return ColorTexture && FrameBuffer;
}

const RHITexture* VulkanSceneViewport::GetColorTexture() const
{
	return ColorTexture.get();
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

	VERIFY_VK(Device.GetNative().createShaderModule(&CreateInfo, VK_ALLOCATION_CALLBACKS, &OutModule));
	return true;
}

bool VulkanSceneViewport::CreateShaderModules()
{
	const std::filesystem::path ShaderPath = Paths::ShaderBinaryPath();
	return CreateShaderModule(ShaderPath / "SceneModel.vert.spv", ModelVertexShader) &&
		CreateShaderModule(ShaderPath / "SceneModel.frag.spv", ModelFragmentShader) &&
		CreateShaderModule(ShaderPath / "SceneGrid.vert.spv", GridVertexShader) &&
		CreateShaderModule(ShaderPath / "SceneGrid.frag.spv", GridFragmentShader) &&
		CreateShaderModule(ShaderPath / "SceneSky.vert.spv", SkyVertexShader) &&
		CreateShaderModule(ShaderPath / "SceneSky.frag.spv", SkyFragmentShader);
}

bool VulkanSceneViewport::CreateRenderPass()
{
	vk::AttachmentDescription ColorAttachment;
	ColorAttachment.setFormat(ColorFormat)
		.setSamples(vk::SampleCountFlagBits::e1)
		.setLoadOp(vk::AttachmentLoadOp::eClear)
		.setStoreOp(vk::AttachmentStoreOp::eStore)
		.setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
		.setStencilStoreOp(vk::AttachmentStoreOp::eDontCare)
		.setInitialLayout(vk::ImageLayout::eUndefined)
		.setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

	vk::AttachmentDescription DepthAttachment;
	DepthAttachment.setFormat(DepthFormat)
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

	VERIFY_VK(Device.GetNative().createRenderPass(&CreateInfo, VK_ALLOCATION_CALLBACKS, &RenderPassHandle));
	return true;
}

bool VulkanSceneViewport::CreateDescriptorSetLayout()
{
	const vk::DescriptorSetLayoutBinding Bindings[]
	{
		vk::DescriptorSetLayoutBinding(0u, vk::DescriptorType::eSampledImage, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(1u, vk::DescriptorType::eSampler, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(2u, vk::DescriptorType::eSampledImage, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(3u, vk::DescriptorType::eSampledImage, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(4u, vk::DescriptorType::eSampledImage, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(5u, vk::DescriptorType::eSampledImage, 1u, vk::ShaderStageFlagBits::eFragment),
		vk::DescriptorSetLayoutBinding(6u, vk::DescriptorType::eUniformBuffer, 1u, vk::ShaderStageFlagBits::eFragment)
	};

	vk::DescriptorSetLayoutCreateInfo CreateInfo;
	CreateInfo.setBindingCount(static_cast<uint32_t>(std::size(Bindings)))
		.setPBindings(Bindings);

	VERIFY_VK(Device.GetNative().createDescriptorSetLayout(&CreateInfo, VK_ALLOCATION_CALLBACKS, &MaterialSetLayout));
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
		.setPSetLayouts(&MaterialSetLayout)
		.setPushConstantRangeCount(1u)
		.setPPushConstantRanges(&PushConstantRange);

	VERIFY_VK(Device.GetNative().createPipelineLayout(&CreateInfo, VK_ALLOCATION_CALLBACKS, &PipelineLayout));
	return true;
}

bool VulkanSceneViewport::CreatePipeline(
	vk::Pipeline& OutPipeline,
	vk::ShaderModule VertexShader,
	vk::ShaderModule FragmentShader,
	bool IsGrid,
	bool IsSky)
{
	vk::VertexInputBindingDescription VertexBinding;
	std::vector<vk::VertexInputAttributeDescription> VertexAttributes;

	if (IsSky)
	{
	}
	else if (IsGrid)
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
		VertexAttributes.emplace_back(3u, 0u, vk::Format::eR32G32B32A32Sfloat, static_cast<uint32_t>(offsetof(ModelVertex, VertexColor)));
	}

	vk::PipelineVertexInputStateCreateInfo VertexInputState;
	VertexInputState.setVertexBindingDescriptionCount(IsSky ? 0u : 1u)
		.setPVertexBindingDescriptions(IsSky ? nullptr : &VertexBinding)
		.setVertexAttributeDescriptionCount(static_cast<uint32_t>(VertexAttributes.size()))
		.setPVertexAttributeDescriptions(VertexAttributes.empty() ? nullptr : VertexAttributes.data());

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
	DepthStencilState.setDepthTestEnable(!IsSky)
		.setDepthWriteEnable(!IsGrid && !IsSky)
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
		.setLayout(PipelineLayout)
		.setRenderPass(RenderPassHandle)
		.setSubpass(0u);

	VERIFY_VK(Device.GetNative().createGraphicsPipelines(nullptr, 1u, &CreateInfo, VK_ALLOCATION_CALLBACKS, &OutPipeline));
	return true;
}

bool VulkanSceneViewport::CreatePipelines()
{
	return CreatePipeline(ModelPipeline, ModelVertexShader, ModelFragmentShader, false, false) &&
		CreatePipeline(GridPipeline, GridVertexShader, GridFragmentShader, true, false) &&
		CreatePipeline(SkyPipeline, SkyVertexShader, SkyFragmentShader, false, true);
}

void VulkanSceneViewport::WriteMaterialDescriptor(
	vk::DescriptorSet Set,
	const std::array<vk::ImageView, ModelMaterialTextureSlotCount>& Views,
	vk::Buffer ConstantsBuffer) const
{
	const vk::Sampler NativeSampler = static_cast<const VulkanSampler*>(this->Sampler.get())->GetNative();
	vk::DescriptorImageInfo ImageInfos[ModelMaterialTextureSlotCount];
	vk::WriteDescriptorSet Writes[ModelMaterialTextureSlotCount + 2u];
	uint32_t WriteCount = 0u;
	const uint32_t ImageBindings[ModelMaterialTextureSlotCount] = {0u, 2u, 3u, 4u, 5u};
	for (uint32_t Slot = 0u; Slot < ModelMaterialTextureSlotCount; ++Slot)
	{
		ImageInfos[Slot] = vk::DescriptorImageInfo(NativeSampler, Views[Slot], vk::ImageLayout::eShaderReadOnlyOptimal);
		Writes[WriteCount++] = vk::WriteDescriptorSet(
			Set,
			ImageBindings[Slot],
			0u,
			1u,
			vk::DescriptorType::eSampledImage,
			&ImageInfos[Slot],
			nullptr,
			nullptr);
	}

	const vk::DescriptorImageInfo SamplerInfo(NativeSampler, vk::ImageView{}, vk::ImageLayout::eUndefined);
	Writes[WriteCount++] = vk::WriteDescriptorSet(
		Set,
		1u,
		0u,
		1u,
		vk::DescriptorType::eSampler,
		&SamplerInfo,
		nullptr,
		nullptr);

	const vk::DescriptorBufferInfo BufferInfo(ConstantsBuffer, 0ull, sizeof(ModelMaterialConstants));
	Writes[WriteCount++] = vk::WriteDescriptorSet(
		Set,
		6u,
		0u,
		1u,
		vk::DescriptorType::eUniformBuffer,
		nullptr,
		&BufferInfo,
		nullptr);

	Device.GetNative().updateDescriptorSets(WriteCount, Writes, 0u, nullptr);
}

bool VulkanSceneViewport::CreateMaterialConstantBuffer(const ModelMaterialConstants& Constants, RHIBufferPtr& OutBuffer)
{
	RHIBufferDesc BufferDesc;
	BufferDesc.SetSize(sizeof(ModelMaterialConstants))
		.SetUsages(ERHIBufferUsageFlags::UniformBuffer)
		.SetAccessFlags(ERHIDeviceAccessFlags::GpuRead)
		.SetInitialData(&Constants)
		.SetName("SceneViewportMaterialConstants");
	OutBuffer = Device.CreateBuffer(BufferDesc);
	if (!OutBuffer)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to create a material constant buffer.");
		return false;
	}
	return true;
}

bool VulkanSceneViewport::CreateDefaultMaterialDescriptor()
{
	if (DefaultMaterialPool)
	{
		Device.GetNative().destroy(DefaultMaterialPool, VK_ALLOCATION_CALLBACKS);
		DefaultMaterialPool = nullptr;
	}
	DefaultMaterialSet = nullptr;

	const vk::DescriptorPoolSize PoolSizes[]
	{
		vk::DescriptorPoolSize(vk::DescriptorType::eSampledImage, ModelMaterialTextureSlotCount),
		vk::DescriptorPoolSize(vk::DescriptorType::eSampler, 1u),
		vk::DescriptorPoolSize(vk::DescriptorType::eUniformBuffer, 1u)
	};

	vk::DescriptorPoolCreateInfo PoolCreateInfo;
	PoolCreateInfo.setMaxSets(1u)
		.setPoolSizeCount(static_cast<uint32_t>(std::size(PoolSizes)))
		.setPPoolSizes(PoolSizes);
	VERIFY_VK(Device.GetNative().createDescriptorPool(&PoolCreateInfo, VK_ALLOCATION_CALLBACKS, &DefaultMaterialPool));

	vk::DescriptorSetAllocateInfo AllocateInfo;
	AllocateInfo.setDescriptorPool(DefaultMaterialPool)
		.setDescriptorSetCount(1u)
		.setPSetLayouts(&MaterialSetLayout);
	VERIFY_VK(Device.GetNative().allocateDescriptorSets(&AllocateInfo, &DefaultMaterialSet));

	if (!DefaultMaterialBuffer)
	{
		return false;
	}
	std::array<vk::ImageView, ModelMaterialTextureSlotCount> DefaultViews;
	DefaultViews.fill(DefaultTextureView);
	const vk::Buffer NativeConstantsBuffer = static_cast<const VulkanBuffer*>(DefaultMaterialBuffer.get())->GetNative();
	WriteMaterialDescriptor(DefaultMaterialSet, DefaultViews, NativeConstantsBuffer);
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
	Sampler = Device.CreateSampler(SamplerDesc);
	if (!Sampler)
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
		.SetName("SceneViewportDefaultTexture");
	DefaultTexture = Device.CreateTexture(WhiteDesc);
	if (!DefaultTexture)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to create the default material texture.");
		return false;
	}

	DefaultTextureView = CreateTextureView(*DefaultTexture, vk::Format::eR8G8B8A8Unorm, vk::ImageAspectFlagBits::eColor);
	if (!DefaultTextureView)
	{
		return false;
	}

	const ModelMaterialConstants DefaultConstants;
	if (!CreateMaterialConstantBuffer(DefaultConstants, DefaultMaterialBuffer))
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
	GridVertexBuffer = Device.CreateBuffer(BufferDesc);
	if (!GridVertexBuffer)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to create the grid vertex buffer.");
		return false;
	}

	Device.WaitIdle();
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
	VERIFY_VK(Device.GetNative().createImageView(&CreateInfo, VK_ALLOCATION_CALLBACKS, &View));
	return View;
}

bool VulkanSceneViewport::CreateModelDescriptorPool(uint32_t MaterialCount)
{
	if (ModelMaterialPool)
	{
		Device.GetNative().destroy(ModelMaterialPool, VK_ALLOCATION_CALLBACKS);
		ModelMaterialPool = nullptr;
	}
	MaterialSets.clear();

	if (MaterialCount == 0u)
	{
		return true;
	}

	const vk::DescriptorPoolSize PoolSizes[]
	{
		vk::DescriptorPoolSize(vk::DescriptorType::eSampledImage, MaterialCount * ModelMaterialTextureSlotCount),
		vk::DescriptorPoolSize(vk::DescriptorType::eSampler, MaterialCount),
		vk::DescriptorPoolSize(vk::DescriptorType::eUniformBuffer, MaterialCount)
	};

	vk::DescriptorPoolCreateInfo PoolCreateInfo;
	PoolCreateInfo.setMaxSets(MaterialCount)
		.setPoolSizeCount(static_cast<uint32_t>(std::size(PoolSizes)))
		.setPPoolSizes(PoolSizes);
	VERIFY_VK(Device.GetNative().createDescriptorPool(&PoolCreateInfo, VK_ALLOCATION_CALLBACKS, &ModelMaterialPool));

	std::vector<vk::DescriptorSetLayout> Layouts(MaterialCount, MaterialSetLayout);
	vk::DescriptorSetAllocateInfo AllocateInfo;
	AllocateInfo.setDescriptorPool(ModelMaterialPool)
		.setDescriptorSetCount(MaterialCount)
		.setPSetLayouts(Layouts.data());

	MaterialSets.resize(MaterialCount);
	VERIFY_VK(Device.GetNative().allocateDescriptorSets(&AllocateInfo, MaterialSets.data()));
	return true;
}

bool VulkanSceneViewport::LoadScene(AssimpScene& Scene)
{
	Device.WaitIdle();
	DestroyModel();

	struct DrawBounds
	{
		float Min[3];
		float Max[3];
	};

	std::vector<ModelVertex> Vertices;
	std::vector<uint32_t> Indices;
	std::vector<DrawBounds> DrawBoundsData;
	std::unordered_map<EntityID, int32_t> NodeIndices;
	std::unordered_map<const MaterialProperty*, uint32_t> MaterialIndices;

	auto FindNodeIndex = [&](Entity* Entity) -> int32_t
	{
		while (Entity)
		{
			const auto It = NodeIndices.find(Entity->GetID());
			if (It != NodeIndices.end())
			{
				return It->second;
			}
			if (!Entity->HasParent())
			{
				break;
			}
			Entity = Scene.GetEntity(Entity->GetParent());
		}
		return -1;
	};

	for (uint32_t EntityIndex = 0u; EntityIndex < Scene.GetNumEntity(); ++EntityIndex)
	{
		Entity* Entity = Scene.GetEntity(EntityID(EntityIndex));
		if (!Entity || !Entity->IsAlive())
		{
			continue;
		}

		const auto TransformComp = Entity->GetComponent<TransformComponent>();
		if (!TransformComp)
		{
			continue;
		}

		ModelNode Node;
		Node.Parent = Entity->HasParent() ? FindNodeIndex(Scene.GetEntity(Entity->GetParent())) : -1;

		const Math::Vector3 Translation = TransformComp->GetTranslation();
		const Math::Vector3 Scale = TransformComp->GetScalling();
		const Math::Quaternion Rotation = TransformComp->GetRotation();
		Node.Translation[0] = Translation.x;
		Node.Translation[1] = Translation.y;
		Node.Translation[2] = Translation.z;
		Node.Rotation[0] = Rotation.x;
		Node.Rotation[1] = Rotation.y;
		Node.Rotation[2] = Rotation.z;
		Node.Rotation[3] = Rotation.w;
		Node.Scale[0] = Scale.x;
		Node.Scale[1] = Scale.y;
		Node.Scale[2] = Scale.z;

		NodeIndices.emplace(Entity->GetID(), static_cast<int32_t>(Nodes.size()));
		Nodes.push_back(Node);
	}

	for (const SceneAnimationClip& Clip : Scene.Animations)
	{
		ModelAnimation Animation;
		Animation.AnimationName = Clip.Name;
		Animation.Duration = Clip.Duration;
		for (const SceneAnimationChannel& Channel : Clip.Channels)
		{
			const auto NodeIt = NodeIndices.find(Channel.Target);
			if (NodeIt == NodeIndices.end())
			{
				continue;
			}

			ModelAnimationChannel NewChannel;
			NewChannel.NodeIndex = NodeIt->second;
			NewChannel.Path = static_cast<EModelAnimationPath>(Channel.Path);
			NewChannel.Interpolation = static_cast<EModelAnimationInterpolation>(Channel.Interpolation);
			NewChannel.Times = Channel.Times;
			NewChannel.Values = Channel.Values;
			Animation.Channels.push_back(std::move(NewChannel));
		}

		if (!Animation.Channels.empty())
		{
			Animations.push_back(std::move(Animation));
		}
	}

	auto GetMaterialBaseColor = [](const MaterialProperty* Material) -> Math::Color
	{
		return Material ? Material->Factors.BaseColor : Math::Color::White;
	};

	auto GetTextureAsset = [](const MaterialProperty* Material, std::initializer_list<MaterialProperty::ETextureType> Types) -> std::shared_ptr<TextureAsset>
	{
		if (!Material)
		{
			return {};
		}
		for (const MaterialProperty::ETextureType Type : Types)
		{
			if (Material->Textures[Type])
			{
				return Material->Textures[Type];
			}
		}
		return {};
	};

	auto GetMaterialIndex = [&](const MaterialProperty* Material) -> uint32_t
	{
		const auto It = MaterialIndices.find(Material);
		if (It != MaterialIndices.end())
		{
			return It->second;
		}

		const uint32_t Index = static_cast<uint32_t>(Materials.size());
		const Math::Color BaseColor = GetMaterialBaseColor(Material);

		ModelMaterial ViewportMaterial;
		ViewportMaterial.BaseColor[0] = BaseColor.x;
		ViewportMaterial.BaseColor[1] = BaseColor.y;
		ViewportMaterial.BaseColor[2] = BaseColor.z;
		ViewportMaterial.BaseColor[3] = BaseColor.w;
		ViewportMaterial.MaterialName = Material ? Material->Name : std::string();

		MaterialTextureState TextureState;
		TextureState.Assets[static_cast<size_t>(EModelMaterialTextureSlot::BaseColor)] =
			GetTextureAsset(Material, { MaterialProperty::ETextureType::BaseColor, MaterialProperty::ETextureType::Diffuse });
		const bool IsPbrMaterial = Material && Material->ShadingMode == EShadingMode::StandardPBR;
		if (IsPbrMaterial)
		{
			ModelMaterialConstants& Constants = ViewportMaterial.Constants;
			Constants.Params0[0] = Clamp(Material->Factors.Roughness, 0.045f, 1.0f);
			Constants.Params0[1] = Clamp(Material->Factors.Metalness, 0.0f, 1.0f);
			Constants.Params0[2] = 1.0f;
			Constants.Params0[3] = 1.0f;
			Constants.Params1[0] = Material->Factors.EmissiveColor.x;
			Constants.Params1[1] = Material->Factors.EmissiveColor.y;
			Constants.Params1[2] = Material->Factors.EmissiveColor.z;
			Constants.Params1[3] = std::max(0.0f, Material->AlphaCutoff);

			std::array<std::shared_ptr<TextureAsset>, ModelMaterialTextureSlotCount>& Assets = TextureState.Assets;
			Assets[static_cast<size_t>(EModelMaterialTextureSlot::Normal)] =
				GetTextureAsset(Material, { MaterialProperty::ETextureType::Normal });
			Assets[static_cast<size_t>(EModelMaterialTextureSlot::MetalRoughness)] =
				GetTextureAsset(Material, { MaterialProperty::ETextureType::Metalness, MaterialProperty::ETextureType::DiffuseRoughness });
			Assets[static_cast<size_t>(EModelMaterialTextureSlot::Emissive)] =
				GetTextureAsset(Material, { MaterialProperty::ETextureType::EmissionColor, MaterialProperty::ETextureType::Emissive });
			Assets[static_cast<size_t>(EModelMaterialTextureSlot::AmbientOcclusion)] =
				GetTextureAsset(Material, { MaterialProperty::ETextureType::AmbientOcclusion });

			uint32_t Flags = 0u;
			if (Assets[static_cast<size_t>(EModelMaterialTextureSlot::Normal)])
			{
				Flags |= 1u << 0u;
			}
			if (Assets[static_cast<size_t>(EModelMaterialTextureSlot::MetalRoughness)])
			{
				Flags |= 1u << 1u;
			}
			if (Assets[static_cast<size_t>(EModelMaterialTextureSlot::Emissive)])
			{
				Flags |= 1u << 2u;
			}
			if (Assets[static_cast<size_t>(EModelMaterialTextureSlot::AmbientOcclusion)])
			{
				Flags |= 1u << 3u;
			}
			Constants.Flags[0] = Flags;
		}
		else
		{
			/// Non-PBR imported materials keep a neutral diffuse response instead of inheriting the
			/// glTF metallic-factor default (which is 1.0 for omitted metallicFactor).
			ViewportMaterial.Constants.Params0[0] = 0.55f;
			ViewportMaterial.Constants.Params0[1] = 0.0f;
			ViewportMaterial.Constants.Params0[2] = 1.0f;
			ViewportMaterial.Constants.Params0[3] = 1.0f;
			ViewportMaterial.Constants.Params1[0] = 0.0f;
			ViewportMaterial.Constants.Params1[1] = 0.0f;
			ViewportMaterial.Constants.Params1[2] = 0.0f;
			ViewportMaterial.Constants.Params1[3] = 0.0f;
		}
		Materials.push_back(std::move(ViewportMaterial));
		MaterialTextureStates.push_back(std::move(TextureState));

		MaterialIndices.emplace(Material, Index);
		return Index;
	};

	for (uint32_t EntityIndex = 0u; EntityIndex < Scene.GetNumEntity(); ++EntityIndex)
	{
		Entity* Entity = Scene.GetEntity(EntityID(EntityIndex));
		if (!Entity || !Entity->IsAlive())
		{
			continue;
		}

		const auto StaticMeshComp = Entity->GetComponent<StaticMeshComponent>();
		if (!StaticMeshComp || !StaticMeshComp->HasMesh())
		{
			continue;
		}

		const int32_t NodeIndex = FindNodeIndex(Entity);
		if (NodeIndex < 0)
		{
			continue;
		}

		const MeshData* MeshData = StaticMeshComp->GetMesh().GetMeshData();
		if (!MeshData || MeshData->GetNumVertex() == 0u || MeshData->GetNumIndex() == 0u)
		{
			continue;
		}

		const MaterialProperty* Material = StaticMeshComp->HasMaterialProperty()
			? &StaticMeshComp->GetMaterialProperty()
			: nullptr;
		const uint32_t MaterialIndex = GetMaterialIndex(Material);
		const Math::Color BaseColor = GetMaterialBaseColor(Material);

		const uint32_t NumVertex = MeshData->GetNumVertex();
		const uint32_t BaseVertex = static_cast<uint32_t>(Vertices.size());
		const uint32_t FirstIndex = static_cast<uint32_t>(Indices.size());

		const auto* PositionData = reinterpret_cast<const Math::Vector3*>(
			MeshData->VerticesData.GetRawData() + MeshData->GetPositionOffset());
		const auto* NormalData = MeshData->HasNormal()
			? reinterpret_cast<const Math::Vector3*>(
				MeshData->VerticesData.GetRawData() + MeshData->GetNormalOffset())
			: nullptr;
		const auto* UV0Data = MeshData->HasUV0()
			? reinterpret_cast<const Math::Vector3*>(
				MeshData->VerticesData.GetRawData() + MeshData->GetUV0Offset())
			: nullptr;
		const auto* ColorData = MeshData->HasColor()
			? reinterpret_cast<const Math::Color*>(
				MeshData->VerticesData.GetRawData() + MeshData->GetColorOffset())
			: nullptr;

		DrawBounds Bounds;
		Bounds.Min[0] = Bounds.Min[1] = Bounds.Min[2] = std::numeric_limits<float>::max();
		Bounds.Max[0] = Bounds.Max[1] = Bounds.Max[2] = std::numeric_limits<float>::lowest();

		for (uint32_t VertexIndex = 0u; VertexIndex < NumVertex; ++VertexIndex)
		{
			ModelVertex Vertex{};
			const Math::Vector3& Position = PositionData[VertexIndex];
			Vertex.Position[0] = Position.x;
			Vertex.Position[1] = Position.y;
			Vertex.Position[2] = Position.z;

			const Math::Vector3 Normal = NormalData ? NormalData[VertexIndex] : Math::Vector3(0.0f, 1.0f, 0.0f);
			Vertex.Normal[0] = Normal.x;
			Vertex.Normal[1] = Normal.y;
			Vertex.Normal[2] = Normal.z;

			if (UV0Data)
			{
				Vertex.UV[0] = UV0Data[VertexIndex].x;
				Vertex.UV[1] = UV0Data[VertexIndex].y;
			}

			Math::Color Color = BaseColor;
			if (ColorData)
			{
				Color.x *= ColorData[VertexIndex].x;
				Color.y *= ColorData[VertexIndex].y;
				Color.z *= ColorData[VertexIndex].z;
				Color.w *= ColorData[VertexIndex].w;
			}
			Vertex.VertexColor[0] = Color.x;
			Vertex.VertexColor[1] = Color.y;
			Vertex.VertexColor[2] = Color.z;
			Vertex.VertexColor[3] = Color.w;

			for (int32_t Axis = 0; Axis < 3; ++Axis)
			{
				Bounds.Min[Axis] = std::min(Bounds.Min[Axis], Vertex.Position[Axis]);
				Bounds.Max[Axis] = std::max(Bounds.Max[Axis], Vertex.Position[Axis]);
			}

			Vertices.push_back(Vertex);
		}

		auto AppendIndex = [&](uint32_t Index)
		{
			if (Index < NumVertex)
			{
				Indices.push_back(BaseVertex + Index);
			}
		};

		const auto* IndexData = reinterpret_cast<const uint8_t*>(MeshData->IndicesData.GetRawData());
		if (MeshData->GetIndexFormat() == ERHIIndexFormat::UInt16)
		{
			const auto* Indices16 = reinterpret_cast<const uint16_t*>(IndexData);
			for (uint32_t Index = 0u; Index < MeshData->GetNumIndex(); ++Index)
			{
				AppendIndex(Indices16[Index]);
			}
		}
		else
		{
			const auto* Indices32 = reinterpret_cast<const uint32_t*>(IndexData);
			for (uint32_t Index = 0u; Index < MeshData->GetNumIndex(); ++Index)
			{
				AppendIndex(Indices32[Index]);
			}
		}

		const uint32_t IndexCount = static_cast<uint32_t>(Indices.size()) - FirstIndex;
		if (IndexCount == 0u)
		{
			Vertices.resize(BaseVertex);
			continue;
		}

		ModelDraw Draw;
		Draw.FirstIndex = FirstIndex;
		Draw.IndexCount = IndexCount;
		Draw.MaterialIndex = MaterialIndex;
		Draw.NodeIndex = NodeIndex;
		Draws.push_back(Draw);
		DrawBoundsData.push_back(Bounds);
	}

	if (Draws.empty())
	{
		LOG_WARNING(LogDefault, "SceneViewport: scene \"{}\" has no renderable triangle meshes.", PathToUtf8(Scene.GetPath()));
		DestroyModel();
		return false;
	}

	RHIBufferDesc VertexDesc;
	VertexDesc.SetSize(Vertices.size() * sizeof(ModelVertex))
		.SetUsages(ERHIBufferUsageFlags::VertexBuffer)
		.SetAccessFlags(ERHIDeviceAccessFlags::GpuRead)
		.SetInitialData(Vertices.data())
		.SetName("SceneViewportModelVertices");
	VertexBuffer = Device.CreateBuffer(VertexDesc);

	RHIBufferDesc IndexDesc;
	IndexDesc.SetSize(Indices.size() * sizeof(uint32_t))
		.SetUsages(ERHIBufferUsageFlags::IndexBuffer)
		.SetAccessFlags(ERHIDeviceAccessFlags::GpuRead)
		.SetInitialData(Indices.data())
		.SetName("SceneViewportModelIndices");
	IndexBuffer = Device.CreateBuffer(IndexDesc);

	if (!VertexBuffer || !IndexBuffer)
	{
		LOG_ERROR(LogDefault, "SceneViewport: failed to create model geometry buffers.");
		DestroyModel();
		return false;
	}

	if (!CreateModelDescriptorPool(static_cast<uint32_t>(Materials.size())))
	{
		DestroyModel();
		return false;
	}

	MaterialTextureViews.resize(Materials.size());
	for (std::array<vk::ImageView, ModelMaterialTextureSlotCount>& Views : MaterialTextureViews)
	{
		Views.fill(DefaultTextureView);
	}
	MaterialConstantBuffers.clear();
	MaterialConstantBuffers.reserve(Materials.size());
	for (uint32_t MaterialIndex = 0u; MaterialIndex < static_cast<uint32_t>(Materials.size()); ++MaterialIndex)
	{
		RHIBufferPtr ConstantBuffer;
		if (!CreateMaterialConstantBuffer(Materials[MaterialIndex].Constants, ConstantBuffer))
		{
			DestroyModel();
			return false;
		}
		MaterialConstantBuffers.push_back(std::move(ConstantBuffer));
		const vk::Buffer NativeConstantsBuffer =
			static_cast<const VulkanBuffer*>(MaterialConstantBuffers.back().get())->GetNative();
		WriteMaterialDescriptor(MaterialSets[MaterialIndex], MaterialTextureViews[MaterialIndex], NativeConstantsBuffer);
	}

	float Min[3] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
	float Max[3] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
	bool HasBounds = false;
	std::vector<Math::Matrix> LocalWorldMatrices;

	auto AccumulatePose = [&](int32_t AnimationIndex, float TimeSeconds)
	{
		EvaluateModelPose(Nodes, Animations, AnimationIndex, TimeSeconds, LocalWorldMatrices);
		for (size_t DrawIndex = 0u; DrawIndex < Draws.size(); ++DrawIndex)
		{
			const ModelDraw& Draw = Draws[DrawIndex];
			if (Draw.NodeIndex < 0 || static_cast<size_t>(Draw.NodeIndex) >= LocalWorldMatrices.size())
			{
				continue;
			}

			const Math::Matrix& World = LocalWorldMatrices[static_cast<size_t>(Draw.NodeIndex)];
			const DrawBounds& Bounds = DrawBoundsData[DrawIndex];
			for (int32_t Corner = 0; Corner < 8; ++Corner)
			{
				const float Local[3]
				{
					(Corner & 1) ? Bounds.Max[0] : Bounds.Min[0],
					(Corner & 2) ? Bounds.Max[1] : Bounds.Min[1],
					(Corner & 4) ? Bounds.Max[2] : Bounds.Min[2]
				};
				float Transformed[3];
				TransformPoint(World, Local, Transformed);
				for (int32_t Axis = 0; Axis < 3; ++Axis)
				{
					Min[Axis] = std::min(Min[Axis], Transformed[Axis]);
					Max[Axis] = std::max(Max[Axis], Transformed[Axis]);
				}
				HasBounds = true;
			}
		}
	};

	AccumulatePose(-1, 0.0f);
	for (int32_t AnimationIndex = 0; AnimationIndex < static_cast<int32_t>(Animations.size()); ++AnimationIndex)
	{
		const float Duration = Animations[static_cast<size_t>(AnimationIndex)].Duration;
		if (Duration > 0.0f)
		{
			constexpr int32_t SampleCount = 24;
			for (int32_t SampleIndex = 0; SampleIndex <= SampleCount; ++SampleIndex)
			{
				AccumulatePose(AnimationIndex, Duration * static_cast<float>(SampleIndex) / static_cast<float>(SampleCount));
			}
		}
		else
		{
			AccumulatePose(AnimationIndex, 0.0f);
		}
	}

	if (!HasBounds)
	{
		for (int32_t Axis = 0; Axis < 3; ++Axis)
		{
			Min[Axis] = Max[Axis] = 0.0f;
		}
	}

	const float CenterX = (Min[0] + Max[0]) * 0.5f;
	const float CenterZ = (Min[2] + Max[2]) * 0.5f;
	const float GroundY = Min[1];
	PreviewOffset[0] = -CenterX;
	PreviewOffset[1] = -GroundY;
	PreviewOffset[2] = -CenterZ;

	const float ShiftedMin[3] = {Min[0] - CenterX, Min[1] - GroundY, Min[2] - CenterZ};
	const float ShiftedMax[3] = {Max[0] - CenterX, Max[1] - GroundY, Max[2] - CenterZ};
	UpdateCameraFromBounds(ShiftedMin, ShiftedMax);

	AnimationTime = 0.0f;
	AnimationDuration = Animations.empty() ? 0.0f : Animations.front().Duration;
	LastAnimationTime = std::chrono::steady_clock::now();
	HasModel = true;

	LOG_INFO(LogDefault, "SceneViewport: built \"{}\" ({} vertices, {} indices, {} draws, {} materials, {} animations).",
		PathToUtf8(Scene.GetPath()), Vertices.size(), Indices.size(), Draws.size(), Materials.size(), Animations.size());

	UpdateMaterialTextures();
	Device.WaitIdle();
	return true;
}

void VulkanSceneViewport::UpdateMaterialTextures()
{
	bool AnyReady = false;
	for (const MaterialTextureState& State : MaterialTextureStates)
	{
		for (uint32_t Slot = 0u; Slot < ModelMaterialTextureSlotCount; ++Slot)
		{
			if (State.Assets[Slot] && !State.Uploaded[Slot] && !State.Failed[Slot] && State.Assets[Slot]->IsReady())
			{
				AnyReady = true;
				break;
			}
		}
		if (AnyReady)
		{
			break;
		}
	}

	if (AnyReady)
	{
		Device.WaitIdle();
	}

	std::unordered_map<const TextureAsset*, vk::ImageView> UploadedViews;
	for (uint32_t MaterialIndex = 0u; MaterialIndex < static_cast<uint32_t>(MaterialTextureStates.size()); ++MaterialIndex)
	{
		for (uint32_t Slot = 0u; Slot < ModelMaterialTextureSlotCount; ++Slot)
		{
			if (MaterialTextureStates[MaterialIndex].Uploaded[Slot] && MaterialTextureStates[MaterialIndex].Assets[Slot])
			{
				UploadedViews.emplace(MaterialTextureStates[MaterialIndex].Assets[Slot].get(), MaterialTextureViews[MaterialIndex][Slot]);
			}
		}
	}

	for (uint32_t MaterialIndex = 0u; MaterialIndex < static_cast<uint32_t>(MaterialTextureStates.size()); ++MaterialIndex)
	{
		MaterialTextureState& State = MaterialTextureStates[MaterialIndex];
		bool DescriptorChanged = false;
		for (uint32_t Slot = 0u; Slot < ModelMaterialTextureSlotCount; ++Slot)
		{
			const std::shared_ptr<TextureAsset>& Asset = State.Assets[Slot];
			if (!Asset || State.Uploaded[Slot] || State.Failed[Slot])
			{
				continue;
			}

			if (Asset->IsLoadFailed() || Asset->IsCanceled())
			{
				State.Failed[Slot] = true;
				LOG_WARNING(LogDefault, "SceneViewport: failed to load texture \"{}\".", PathToUtf8(Asset->GetPath()));
				continue;
			}

			if (!Asset->IsReady())
			{
				continue;
			}

			vk::ImageView UploadedView = DefaultTextureView;
			const auto Cached = UploadedViews.find(Asset.get());
			if (Cached != UploadedViews.end())
			{
				UploadedView = Cached->second;
			}
			else
			{
				RHITexturePtr UploadedTexture;
				if (!UploadTexture(*Asset, UploadedTexture, UploadedView))
				{
					State.Failed[Slot] = true;
					continue;
				}
				ModelTextures.push_back(std::move(UploadedTexture));
				ModelTextureViews.push_back(UploadedView);
				UploadedViews.emplace(Asset.get(), UploadedView);
				LOG_DEBUG(LogDefault, "SceneViewport: uploaded texture \"{}\" for material {} slot {}.",
					PathToUtf8(Asset->GetPath()), MaterialIndex, Slot);
			}

			MaterialTextureViews[MaterialIndex][Slot] = UploadedView;
			State.Uploaded[Slot] = true;
			DescriptorChanged = true;
		}

		if (DescriptorChanged &&
			MaterialIndex < MaterialSets.size() &&
			MaterialIndex < MaterialConstantBuffers.size())
		{
			const vk::Buffer NativeConstantsBuffer =
				static_cast<const VulkanBuffer*>(MaterialConstantBuffers[MaterialIndex].get())->GetNative();
			WriteMaterialDescriptor(MaterialSets[MaterialIndex], MaterialTextureViews[MaterialIndex], NativeConstantsBuffer);
		}
	}
}

bool VulkanSceneViewport::UploadTexture(const TextureAsset& Asset, RHITexturePtr& OutTexture, vk::ImageView& OutView)
{
	if (Asset.GetFormat() == ERHIFormat::Unknown ||
		Asset.GetDimension() != ERHITextureDimension::T_2D ||
		Asset.GetWidth() == 0u ||
		Asset.GetHeight() == 0u ||
		!Asset.GetBulkData().IsValid())
	{
		LOG_WARNING(LogDefault, "SceneViewport: texture \"{}\" has an unsupported format or empty data.", PathToUtf8(Asset.GetPath()));
		return false;
	}

	RHITextureDesc TextureDesc;
	TextureDesc.SetWidth(Asset.GetWidth())
		.SetHeight(Asset.GetHeight())
		.SetDepth(Asset.GetDepth())
		.SetNumArrayLayer(Asset.GetNumArrayLayers())
		.SetNumMipLevel(Asset.GetNumMips())
		.SetFormat(Asset.GetFormat())
		.SetDimension(Asset.GetDimension())
		.SetSampleCount(ERHISampleCount::Sample_1_Bit)
		.SetUsages(ERHIBufferUsageFlags::ShaderResource)
		.SetPermanentState(ERHIResourceState::ShaderResource)
		.SetBulkData(Asset.GetBulkData().GetSize(), Asset.GetBulkData().GetRawData())
		.SetName("SceneViewportModelTexture");

	OutTexture = Device.CreateTexture(TextureDesc);
	if (!OutTexture)
	{
		LOG_WARNING(LogDefault, "SceneViewport: failed to upload model texture \"{}\".", PathToUtf8(Asset.GetPath()));
		return false;
	}

	OutView = CreateTextureView(*OutTexture, GetFormat(Asset.GetFormat()), vk::ImageAspectFlagBits::eColor);
	if (!OutView)
	{
		OutTexture.reset();
		return false;
	}
	return true;
}

void VulkanSceneViewport::DestroyModel()
{
	Device.WaitIdle();

	const vk::Device NativeDevice = Device.GetNative();
	if (ModelMaterialPool)
	{
		NativeDevice.destroy(ModelMaterialPool, VK_ALLOCATION_CALLBACKS);
		ModelMaterialPool = nullptr;
	}
	MaterialSets.clear();
	Materials.clear();
	MaterialConstantBuffers.clear();
	MaterialTextureStates.clear();
	MaterialTextureViews.clear();
	Draws.clear();
	Nodes.clear();
	Animations.clear();
	NodeWorldMatrices.clear();
	PreviewOffset[0] = PreviewOffset[1] = PreviewOffset[2] = 0.0f;
	AnimationTime = 0.0f;
	AnimationDuration = 0.0f;

	for (vk::ImageView& View : ModelTextureViews)
	{
		if (View)
		{
			NativeDevice.destroy(View, VK_ALLOCATION_CALLBACKS);
			View = nullptr;
		}
	}
	ModelTextureViews.clear();
	ModelTextures.clear();

	VertexBuffer.reset();
	IndexBuffer.reset();
	HasModel = false;
}

void VulkanSceneViewport::UpdateCameraFromBounds(const float Min[3], const float Max[3])
{
	const float SizeX = Max[0] - Min[0];
	const float SizeY = Max[1] - Min[1];
	const float SizeZ = Max[2] - Min[2];
	Radius = std::max(0.001f, 0.5f * std::sqrt(SizeX * SizeX + SizeY * SizeY + SizeZ * SizeZ));
	TargetX = (Min[0] + Max[0]) * 0.5f;
	TargetY = (Min[1] + Max[1]) * 0.5f;
	TargetZ = (Min[2] + Max[2]) * 0.5f;

	Yaw = 45.0f;
	Pitch = 25.0f;
	Distance = Radius / std::sin(CameraFovRadians * 0.5f) * 1.15f;
	NearPlane = std::max(Radius * 0.01f, 0.001f);
	FarPlane = std::max(Radius * 100.0f, 10.0f);
	GridSpacing = Radius / 10.0f;
	GridFade = Radius * 30.0f;
	GridExtent = GridFade * 1.5f;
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
	ColorTexture = Device.CreateTexture(ColorDesc);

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
	DepthTexture = Device.CreateTexture(DepthDesc);

	if (!ColorTexture || !DepthTexture)
	{
		LOG_ERROR(LogVulkan, "SceneViewport: failed to allocate the {}x{} render target.", Width, Height);
		ColorTexture.reset();
		DepthTexture.reset();
		return false;
	}

	ColorView = CreateTextureView(*ColorTexture, ColorFormat, vk::ImageAspectFlagBits::eColor);
	DepthView = CreateTextureView(*DepthTexture, DepthFormat, vk::ImageAspectFlagBits::eDepth);

	vk::ImageView Attachments[]{ColorView, DepthView};
	vk::FramebufferCreateInfo FrameBufferInfo;
	FrameBufferInfo.setRenderPass(RenderPassHandle)
		.setAttachmentCount(static_cast<uint32_t>(std::size(Attachments)))
		.setPAttachments(Attachments)
		.setWidth(Width)
		.setHeight(Height)
		.setLayers(1u);
	VERIFY_VK(Device.GetNative().createFramebuffer(&FrameBufferInfo, VK_ALLOCATION_CALLBACKS, &FrameBuffer));

	TargetWidth = Width;
	TargetHeight = Height;
	return true;
}

void VulkanSceneViewport::DestroyRenderTarget(RenderTarget& Target)
{
	const vk::Device NativeDevice = Device.GetNative();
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
	Target.ColorTexture = std::move(ColorTexture);
	Target.DepthTexture = std::move(DepthTexture);
	Target.ColorView = ColorView;
	Target.DepthView = DepthView;
	Target.FrameBuffer = FrameBuffer;
	Target.Width = TargetWidth;
	Target.Height = TargetHeight;

	ColorView = nullptr;
	DepthView = nullptr;
	FrameBuffer = nullptr;
	TargetWidth = 0u;
	TargetHeight = 0u;

	if (Target.ColorTexture || Target.FrameBuffer)
	{
		RetiredTargets.push_back(std::move(Target));
	}
}

void VulkanSceneViewport::RecordScene(vk::CommandBuffer Command, uint32_t Width, uint32_t Height)
{
	const float YawRadians = this->Yaw * Pi / 180.0f;
	const float PitchRadians = this->Pitch * Pi / 180.0f;
	const float CosPitch = std::cos(PitchRadians);
	const float EyeX = TargetX + Distance * CosPitch * std::sin(YawRadians);
	const float EyeY = TargetY + Distance * std::sin(PitchRadians);
	const float EyeZ = TargetZ + Distance * CosPitch * std::cos(YawRadians);

	if (!Animations.empty() && AnimationDuration > 0.0f)
	{
		const auto Now = std::chrono::steady_clock::now();
		const float Elapsed = std::chrono::duration<float>(Now - LastAnimationTime).count();
		LastAnimationTime = Now;
		AnimationTime += std::clamp(Elapsed, 0.0f, 0.1f);
		if (AnimationTime >= AnimationDuration)
		{
			AnimationTime = std::fmod(AnimationTime, AnimationDuration);
		}
	}

	const int32_t AnimationIndex = Animations.empty() ? -1 : 0;
	EvaluateModelPose(Nodes, Animations, AnimationIndex, AnimationTime, NodeWorldMatrices);
	if (!NodeWorldMatrices.empty())
	{
		const Math::Matrix OffsetMatrix = Math::Matrix::Translation(
			PreviewOffset[0],
			PreviewOffset[1],
			PreviewOffset[2]);
		for (Math::Matrix& Matrix : NodeWorldMatrices)
		{
			Matrix = Matrix * OffsetMatrix;
		}
	}

	const Math::Matrix View = Math::Matrix::LookAtRH(
		Math::Vector3(EyeX, EyeY, EyeZ),
		Math::Vector3(TargetX, TargetY, TargetZ),
		Math::Vector3(0.0f, 1.0f, 0.0f));
	const Math::Matrix Projection = Math::Matrix::PerspectiveFovRH(
		CameraFovRadians,
		static_cast<float>(Width) / static_cast<float>(Height),
		NearPlane,
		FarPlane);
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
	ClearValues[0].color = vk::ClearColorValue(std::array<float, 4u>{0.2392157f, 0.2392157f, 0.2392157f, 1.0f});
	ClearValues[1].depthStencil = vk::ClearDepthStencilValue(1.0f, 0u);

	vk::RenderPassBeginInfo BeginInfo;
	BeginInfo.setRenderPass(RenderPassHandle)
		.setFramebuffer(FrameBuffer)
		.setRenderArea(vk::Rect2D(vk::Offset2D(0, 0), vk::Extent2D(Width, Height)))
		.setClearValueCount(static_cast<uint32_t>(std::size(ClearValues)))
		.setPClearValues(ClearValues);

	Command.beginRenderPass(&BeginInfo, vk::SubpassContents::eInline);

	const vk::Viewport Viewport(0.0f, 0.0f, static_cast<float>(Width), static_cast<float>(Height), 0.0f, 1.0f);
	const vk::Rect2D Scissor(vk::Offset2D(0, 0), vk::Extent2D(Width, Height));
	Command.setViewport(0u, 1u, &Viewport);
	Command.setScissor(0u, 1u, &Scissor);

	const vk::DeviceSize BufferOffset = 0ull;

	if (SkyPipeline)
	{
		const Math::Vector3 CameraPosition(EyeX, EyeY, EyeZ);
		const Math::Vector3 TargetPosition(TargetX, TargetY, TargetZ);
		const Math::Vector3 Forward = Math::Normalize(TargetPosition - CameraPosition);
		const Math::Vector3 Backward = Math::Normalize(CameraPosition - TargetPosition);
		const Math::Vector3 Right = Math::Normalize(Math::Cross(Math::Vector3(0.0f, 1.0f, 0.0f), Backward));
		const Math::Vector3 Up = Math::Cross(Backward, Right);
		const float TanHalfFov = std::tan(CameraFovRadians * 0.5f);
		const float AspectRatio = static_cast<float>(Width) / static_cast<float>(Height);
		PushConstants SkyConstants{};
		SkyConstants.Col0[0] = Right.x * TanHalfFov * AspectRatio;
		SkyConstants.Col0[1] = Right.y * TanHalfFov * AspectRatio;
		SkyConstants.Col0[2] = Right.z * TanHalfFov * AspectRatio;
		SkyConstants.Col1[0] = Up.x * TanHalfFov;
		SkyConstants.Col1[1] = Up.y * TanHalfFov;
		SkyConstants.Col1[2] = Up.z * TanHalfFov;
		SkyConstants.Col2[0] = Forward.x;
		SkyConstants.Col2[1] = Forward.y;
		SkyConstants.Col2[2] = Forward.z;

		Command.bindPipeline(vk::PipelineBindPoint::eGraphics, SkyPipeline);
		Command.pushConstants(
			PipelineLayout,
			vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
			0u,
			sizeof(SkyConstants),
			&SkyConstants);
		const vk::DescriptorSet SkyDescriptorSet = DefaultMaterialSet;
		Command.bindDescriptorSets(
			vk::PipelineBindPoint::eGraphics,
			PipelineLayout,
			0u,
			1u,
			&SkyDescriptorSet,
			0u,
			nullptr);
		Command.draw(3u, 1u, 0u, 0u);
	}

	if (HasModel && this->VertexBuffer && this->IndexBuffer && !Draws.empty() &&
		!Materials.empty() && !MaterialSets.empty())
	{
		Command.bindPipeline(vk::PipelineBindPoint::eGraphics, ModelPipeline);

		const vk::Buffer NativeVertexBuffer = static_cast<const VulkanBuffer*>(this->VertexBuffer.get())->GetNative();
		const vk::Buffer NativeIndexBuffer = static_cast<const VulkanBuffer*>(this->IndexBuffer.get())->GetNative();
		Command.bindVertexBuffers(0u, 1u, &NativeVertexBuffer, &BufferOffset);
		Command.bindIndexBuffer(NativeIndexBuffer, 0ull, vk::IndexType::eUint32);

		for (const ModelDraw& Draw : Draws)
		{
			if (Draw.NodeIndex < 0 || static_cast<size_t>(Draw.NodeIndex) >= NodeWorldMatrices.size())
			{
				continue;
			}
			const uint32_t MaterialIndex = std::min<uint32_t>(
				Draw.MaterialIndex,
				static_cast<uint32_t>(Materials.size()) - 1u);
			const Math::Matrix& ModelMatrix = NodeWorldMatrices[static_cast<size_t>(Draw.NodeIndex)];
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
			/// The model vertex shader assumes affine transforms (row/column W == 1), leaving these
			/// four floats free to carry the camera position for the PBR view vector.
			Constants.Model3[0] = EyeX;
			Constants.Model3[1] = EyeY;
			Constants.Model3[2] = EyeZ;
			Constants.Model3[3] = 0.0f;

			Command.pushConstants(
				PipelineLayout,
				vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
				0u,
				sizeof(Constants),
				&Constants);

			const vk::DescriptorSet MaterialSet = MaterialSets[MaterialIndex];
			Command.bindDescriptorSets(
				vk::PipelineBindPoint::eGraphics,
				PipelineLayout,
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

	Command.bindPipeline(vk::PipelineBindPoint::eGraphics, GridPipeline);
	Constants.Model0[0] = GridSpacing;
	Constants.Model0[1] = GridFade;
	Constants.Model0[2] = GridExtent;
	Constants.Model0[3] = 0.0f;
	Constants.Model1[0] = EyeX;
	Constants.Model1[1] = EyeY;
	Constants.Model1[2] = EyeZ;
	Constants.Model1[3] = 0.0f;
	Constants.Model2[0] = Constants.Model2[1] = Constants.Model2[2] = Constants.Model2[3] = 0.0f;
	Constants.Model3[0] = Constants.Model3[1] = Constants.Model3[2] = Constants.Model3[3] = 0.0f;

	Command.pushConstants(
		PipelineLayout,
		vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
		0u,
		sizeof(Constants),
		&Constants);

	Command.bindDescriptorSets(
		vk::PipelineBindPoint::eGraphics,
		PipelineLayout,
		0u,
		1u,
		&DefaultMaterialSet,
		0u,
		nullptr);

	const vk::Buffer NativeGridVertexBuffer = static_cast<const VulkanBuffer*>(this->GridVertexBuffer.get())->GetNative();
	Command.bindVertexBuffers(0u, 1u, &NativeGridVertexBuffer, &BufferOffset);
	Command.draw(6u, 1u, 0u, 0u);

	Command.endRenderPass();

	const vk::Image ColorImage = static_cast<const VulkanTexture*>(ColorTexture.get())->GetNative();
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
	if (!Initialized || !CommandBuffer)
	{
		return;
	}

	if (!RetiredTargets.empty())
	{
		Device.WaitIdle();
		for (RenderTarget& Target : RetiredTargets)
		{
			DestroyRenderTarget(Target);
		}
		RetiredTargets.clear();
	}

	if (HasPendingModel)
	{
		if (!ModelLoadStarted || ModelLoadPath != PendingModelPath)
		{
			ModelLoadPath = PendingModelPath;
			ModelLoadStarted = true;
			ModelLoadRequest = AssetLoadRequest();
			ModelLoadRequest.Path = PathToUtf8(PendingModelPath);
			ModelLoadRequest.Async = true;
			AssetDatabase::Get().RequestLoad(ModelLoadRequest);
		}

		const bool AssetFailed = !ModelLoadRequest.Target ||
			ModelLoadRequest.Target->IsLoadFailed() ||
			ModelLoadRequest.Target->IsCanceled();

		if (AssetFailed)
		{
			LOG_ERROR(LogDefault, "SceneViewport: asset import failed for \"{}\".", PathToUtf8(PendingModelPath));
			HasPendingModel = false;
			ModelLoadStarted = false;
			ModelLoadRequest = AssetLoadRequest();
		}
		else if (ModelLoadRequest.Target->IsReady())
		{
			auto* LoadedScene = dynamic_cast<AssimpScene*>(ModelLoadRequest.Target.get());
			if (LoadedScene)
			{
				LoadScene(*LoadedScene);
			}
			else
			{
				LOG_ERROR(LogDefault, "SceneViewport: imported asset \"{}\" is not an Assimp scene.", PathToUtf8(PendingModelPath));
			}

			HasPendingModel = false;
			ModelLoadStarted = false;
			ModelLoadRequest = AssetLoadRequest();
		}
	}

	if (RequestedWidth == 0u || RequestedHeight == 0u)
	{
		return;
	}

	if (!ColorTexture || TargetWidth != RequestedWidth || TargetHeight != RequestedHeight)
	{
		RetireCurrentTarget();
		if (!CreateRenderTarget(RequestedWidth, RequestedHeight))
		{
			return;
		}
	}

	UpdateMaterialTextures();

	auto VulkanCommand = static_cast<VulkanCommandBuffer*>(CommandBuffer);
	RecordScene(VulkanCommand->GetNative(), TargetWidth, TargetHeight);
}

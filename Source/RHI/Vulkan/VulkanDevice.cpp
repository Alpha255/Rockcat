#include "RHI/Vulkan/VulkanDevice.h"
#include "RHI/Vulkan/VulkanInstance.h"
#include "RHI/Vulkan/VulkanQueue.h"
#include "RHI/Vulkan/VulkanCommandPool.h"
#include "RHI/Vulkan/VulkanLayerExtensions.h"
#include "RHI/Vulkan/VulkanShader.h"
#include "RHI/Vulkan/VulkanPipeline.h"
#include "RHI/Vulkan/VulkanCommandListContext.h"
#include "RHI/Vulkan/VulkanDescriptor.h"
#include "RHI/Vulkan/VulkanDevelopSettings.h"
#include "RHI/Vulkan/VulkanSwapchain.h"
#include "RHI/Vulkan/VulkanMemoryAllocator.h"
#include "RHI/Vulkan/VulkanRenderPass.h"
#include "Rendering/RHI/RHIUploadManager.h"
#include "Misc/Paths.h"
//#include "Services/ShaderLibrary.h"
#include "Async/TaskExecutorManager.h"

#if USE_DYNAMIC_VK_LOADER
	VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE
#endif

VulkanDevice::VulkanDevice()
{
#if USE_DYNAMIC_VK_LOADER
	const PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = DynamicLoader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
	assert(vkGetInstanceProcAddr);
	VULKAN_HPP_DEFAULT_DISPATCHER.init(vkGetInstanceProcAddr);
#endif

	DevelopSettings = VulkanDevelopSettings::Load(Paths::ConfigPath() / "VkDevelopSettings.json");

	Instance = std::make_unique<VulkanInstance>(DevelopSettings->Extensions, DevelopSettings->DebugLayerLevel);

	auto GetQueueFamilyIndex = [](
		const vk::PhysicalDevice& PhysicalDevice, 
		uint32_t& GraphicsQueueIndex,
		uint32_t& ComputeQueueIndex,
		uint32_t& TransferQueueIndex,
		uint32_t& PresentQueueIndex) {
#define IS_VALID_PROPERTY_INDEX(Index) Property.queueCount > 0u && Index == std::numeric_limits<uint32_t>::max()
#define IS_VALID_QUEUE_INDEX(Index) Index != std::numeric_limits<uint32_t>::max()
#define IS_VALID_QUEUE_FLAGS(Flag) (Property.queueFlags & vk::QueueFlagBits::Flag) == vk::QueueFlagBits::Flag

			GraphicsQueueIndex = ComputeQueueIndex = TransferQueueIndex = std::numeric_limits<uint32_t>::max();

			auto Properties = PhysicalDevice.getQueueFamilyProperties();
			for (uint32_t Index = 0u; Index < Properties.size(); ++Index)
			{
				const auto& Property = Properties[Index];
				if (IS_VALID_PROPERTY_INDEX(GraphicsQueueIndex) && IS_VALID_QUEUE_FLAGS(eGraphics))
				{
					GraphicsQueueIndex = Index;
				}
				if (IS_VALID_PROPERTY_INDEX(ComputeQueueIndex) && IS_VALID_QUEUE_FLAGS(eCompute) && !(IS_VALID_QUEUE_FLAGS(eGraphics)))
				{
					ComputeQueueIndex = Index;
				}
				if (IS_VALID_PROPERTY_INDEX(TransferQueueIndex) && IS_VALID_QUEUE_FLAGS(eTransfer) && !(IS_VALID_QUEUE_FLAGS(eGraphics)) && !(IS_VALID_QUEUE_FLAGS(eCompute)))
				{
					TransferQueueIndex = Index;
				}
				if (IS_VALID_PROPERTY_INDEX(PresentQueueIndex))
				{
#if PLATFORM_WINDOWS
					if (PhysicalDevice.getWin32PresentationSupportKHR(Index))
					{
						PresentQueueIndex = Index;
					}
#else
	#error "Not implemented"
#endif
				}
			}

			return IS_VALID_QUEUE_INDEX(GraphicsQueueIndex) && IS_VALID_QUEUE_INDEX(ComputeQueueIndex) && IS_VALID_QUEUE_INDEX(TransferQueueIndex) && IS_VALID_QUEUE_INDEX(PresentQueueIndex);
#undef IS_VALID
#undef IS_INVALID
#undef IS_FLAGS_MATCH
	};

	std::vector<const vk::PhysicalDevice*> DiscreteGpus;
	std::vector<const vk::PhysicalDevice*> OtherGpus;
	uint32_t GraphicsQueueIndex = ~0u, ComputeQueueIndex = ~0u, TransferQueueIndex = ~0u, PresentQueueIndex = ~0u;

	auto PhysicalDevices = Instance->GetNative().enumeratePhysicalDevices();
	for (const auto& Candidate : PhysicalDevices)
	{
		if (GetQueueFamilyIndex(Candidate, GraphicsQueueIndex, ComputeQueueIndex, TransferQueueIndex, PresentQueueIndex))
		{
			if (Candidate.getProperties().deviceType == vk::PhysicalDeviceType::eDiscreteGpu)
			{
				DiscreteGpus.push_back(&Candidate);
			}
			else
			{
				OtherGpus.push_back(&Candidate);
			}
		}
	}

	if (DiscreteGpus.size() == 0u && OtherGpus.size() > 0u)
	{
		LOG_WARNING(LogVulkan, "Can't find discrete GPU");
	}

	this->PhysicalDevice = DiscreteGpus.size() > 0u ? *DiscreteGpus[0] : (OtherGpus.size() > 0u ? *OtherGpus[0] : vk::PhysicalDevice{});
	assert(this->PhysicalDevice);

	GetQueueFamilyIndex(this->PhysicalDevice, GraphicsQueueIndex, ComputeQueueIndex, TransferQueueIndex, PresentQueueIndex);

	auto WantedLayers = VulkanLayer::GetWantedDeviceLayers(DevelopSettings->Extensions);
	auto WantedExtensions = VulkanExtension::GetWantedDeviceExtensions(DevelopSettings->Extensions);

	std::vector<const char*> EnabledLayers;
	std::vector<const char*> EnabledExtensions;

	string LogValidDeviceLayers("Found available device layers:\n");
	auto LayerProperties = this->PhysicalDevice.enumerateDeviceLayerProperties();

	for (const auto& LayerProperty : LayerProperties)
	{
		LogValidDeviceLayers += string::printf("\t\t\t\t\"%s\"\n", LayerProperty.layerName.data());
	}
	LOG_DEBUG(LogVulkan, LogValidDeviceLayers.c_str());

	for (auto& Layer : WantedLayers)
	{
		auto LayerIt = std::find_if(LayerProperties.cbegin(), LayerProperties.cend(), [&Layer](const vk::LayerProperties& Property) {
			return strcmp(Layer->GetName(), Property.layerName.data()) == 0;
		});

		if (Layer->IsEnabled())
		{
			Layer->SetEnabledInConfig(LayerIt != LayerProperties.cend());
		}

		if (Layer->IsEnabled())
		{
			EnabledLayers.push_back(Layer->GetName());
		}
	}

	string LogValidDeviceExtensions("Found available device extensions:\n");
	auto ExtensionProperties = this->PhysicalDevice.enumerateDeviceExtensionProperties();

	for (const auto& ExtensionProperty : ExtensionProperties)
	{
		LogValidDeviceExtensions += string::printf("\t\t\t\t\"%s\"\n", ExtensionProperty.extensionName.data());
	}
	LOG_DEBUG(LogVulkan, LogValidDeviceExtensions.c_str());

	for (auto& Ext : WantedExtensions)
	{
		auto ExtensionIt = std::find_if(ExtensionProperties.cbegin(), ExtensionProperties.cend(), [&Ext](const vk::ExtensionProperties& Property) {
			return strcmp(Ext->GetName(), Property.extensionName.data()) == 0;
		});

		if (Ext->IsEnabled())
		{
			Ext->SetEnabledInConfig(ExtensionIt != ExtensionProperties.cend());
		}

		if (Ext->IsEnabled())
		{
			Ext->SetSpecVersion(ExtensionIt->specVersion);
			EnabledExtensions.push_back(Ext->GetName());
		}
	}

	LogEnabledLayerAndExtensions(WantedLayers, WantedExtensions, "device");

	std::set<uint32_t> QueueFamilyIndices{ GraphicsQueueIndex, PresentQueueIndex };
	
	if (ComputeQueueIndex != GraphicsQueueIndex)
	{
		QueueFamilyIndices.insert(ComputeQueueIndex);
		Capabilities.SupportsAsyncCompute = true;
	}

	if (TransferQueueIndex != GraphicsQueueIndex)
	{
		QueueFamilyIndices.insert(TransferQueueIndex);
		Capabilities.SupportsTransferQueue = true;
	}

	const float Priority = 1.0f;
	std::vector<vk::DeviceQueueCreateInfo> QueueCreateInfos;
	for (auto QueueFamilyIndex : QueueFamilyIndices)
	{
		QueueCreateInfos.emplace_back(vk::DeviceQueueCreateInfo())
			.setQueueFamilyIndex(QueueFamilyIndex)
			.setQueueCount(1u)
			.setPQueuePriorities(&Priority);
	}

	auto DeviceFeatures = this->PhysicalDevice.getFeatures();

	vk::DeviceCreateInfo CreateInfo;
	CreateInfo.setQueueCreateInfos(QueueCreateInfos)
		.setPEnabledLayerNames(EnabledLayers)
		.setPEnabledExtensionNames(EnabledExtensions)
		.setPEnabledFeatures(&DeviceFeatures);

	for (auto& Extension : WantedExtensions)
	{
		if (Extension->IsEnabled() && Extension->GetOnDeviceCreation())
		{
			Extension->GetOnDeviceCreation()(DevelopSettings->Extensions, CreateInfo);
		}
	}

	VERIFY_VK(this->PhysicalDevice.createDevice(&CreateInfo, nullptr, &LogicalDevice));

	auto PhysicalDeviceProperties = this->PhysicalDevice.getProperties();
	LOG_INFO(LogVulkan, "Created vulkan device on adapter: \"{}\", DeviceID = {}. DeviceType = {}. VulkanAPI @{}.{}.{}, Driver @{}.{}.{}",
		PhysicalDeviceProperties.deviceName.data(),
		PhysicalDeviceProperties.deviceID,
		vk::to_string(PhysicalDeviceProperties.deviceType).c_str(),
		VK_VERSION_MAJOR(PhysicalDeviceProperties.apiVersion),
		VK_VERSION_MINOR(PhysicalDeviceProperties.apiVersion),
		VK_VERSION_PATCH(PhysicalDeviceProperties.apiVersion),
		VK_VERSION_MAJOR(PhysicalDeviceProperties.driverVersion),
		VK_VERSION_MINOR(PhysicalDeviceProperties.driverVersion),
		VK_VERSION_PATCH(PhysicalDeviceProperties.driverVersion));

	PhysicalDeviceLimits = PhysicalDeviceProperties.limits;
	SetupCapabilities();

#if USE_DYNAMIC_VK_LOADER
	VULKAN_HPP_DEFAULT_DISPATCHER.init(LogicalDevice);
#endif

	auto CreateQueueAndImmdiateCmdListContext = [this](ERHIDeviceQueue Queue, uint32_t QueueFamilyIndex, bool Enabled) {
		auto GraphicsQueueIndex = ERHIDeviceQueue::Graphics;

		if (Enabled)
		{
			Queues[Queue].reset(new VulkanQueue(*this, Queue, QueueFamilyIndex));
			ImmediateCmdListContexts[Queue] = std::make_shared<VulkanCommandListContext>(*this, *Queues[Queue]);
		}
		else
		{
			ImmediateCmdListContexts[Queue] = ImmediateCmdListContexts[GraphicsQueueIndex];
		}
	};

	CreateQueueAndImmdiateCmdListContext(ERHIDeviceQueue::Graphics, GraphicsQueueIndex, true);
	CreateQueueAndImmdiateCmdListContext(ERHIDeviceQueue::Transfer, TransferQueueIndex, Capabilities.SupportsTransferQueue);
	CreateQueueAndImmdiateCmdListContext(ERHIDeviceQueue::Compute, ComputeQueueIndex, Capabilities.SupportsAsyncCompute);
	
	assert(PresentQueueIndex == GraphicsQueueIndex);

	for (uint8_t Index = 0u; Index < TFTaskExecutorManager::Get().GetNumWorkerThreads(); ++Index)
	{
		ThreadedCmdListContexts.emplace(std::make_shared<VulkanCommandListContext>(*this, *Queues[ERHIDeviceQueue::Graphics]));
	}

	PipelineCache = std::make_shared<VulkanPipelineCache>(*this);

	/// Without this the first resource that needs device memory (VulkanTexture::AllocateAndBindMemory /
	/// VulkanBuffer) dereferences a null LazySingleton and trips its assert.
	VulkanMemoryAllocator::Create(*this);

	/// Same story: the staging buffers of the first bulk upload would dereference a null singleton.
	/// RHIUploadManager is backend agnostic and only wants a RHIDevice&, so once a second backend
	/// shows up this should move into a shared device initialization step.
	RHIUploadManager::Create(*this);

	//ShaderLibrary::Get().RegisterActiveCompiler(GetType());
}

RHIShaderPtr VulkanDevice::CreateShader(const RHIShaderDesc& Desc) const
{
	return std::make_shared<VulkanShader>(*this, Desc);
}

RHITexturePtr VulkanDevice::CreateTexture(const RHITextureDesc& Desc) const
{
	return std::make_shared<VulkanTexture>(*this, Desc);
}

RHIInputLayoutPtr VulkanDevice::CreateInputLayout(const RHIInputLayoutDesc& Desc) const
{
	return std::make_shared<VulkanInputLayout>(Desc);
}

RHIFrameBufferPtr VulkanDevice::CreateFrameBuffer(const RHIFrameBufferDesc& Desc) const
{
	return std::make_shared<VulkanFrameBuffer>(*this, vk::RenderPass{}, Desc);
}

RHIGraphicsPipelinePtr VulkanDevice::CreateGraphicsPipeline(const RHIGraphicsPipelineDesc& Desc) const
{
	return std::make_shared<VulkanGraphicsPipeline>(*this, PipelineCache->GetNative(), Desc);
}

RHIPipelineStatePtr VulkanDevice::CreatePipelineState(const RHIGraphicsPipelineDesc& Desc) const
{
	return std::make_shared<VulkanPipelineState>(*this, Desc);
}

RHIBufferPtr VulkanDevice::CreateBuffer(const RHIBufferDesc& Desc) const
{
	return std::make_shared<VulkanBuffer>(*this, Desc);
}

RHISamplerPtr VulkanDevice::CreateSampler(const RHISamplerDesc& Desc) const
{
	return std::make_shared<VulkanSampler>(*this, Desc);
}

RHISwapchainPtr VulkanDevice::CreateSwapchain(const RHISwapchainDesc& Desc) const
{
	return std::make_shared<VulkanSwapchain>(*this, Desc);
}

RHICommandListContext* VulkanDevice::GetImmediateCommandListContext(ERHIDeviceQueue Queue)
{
	return ImmediateCmdListContexts[Queue].get();
}

RHICommandListContextPtr VulkanDevice::AcquireDeferredCommandListContext()
{
	std::lock_guard Locker(CmdListContextLock);
	
	if (ThreadedCmdListContexts.empty())
	{
		return std::make_shared<VulkanCommandListContext>(*this, *Queues[ERHIDeviceQueue::Graphics]);
	}

	auto CommandListContext = ThreadedCmdListContexts.front();
	ThreadedCmdListContexts.pop();
	return CommandListContext;
}

void VulkanDevice::ReleaseDeferredCommandListContext(RHICommandListContextPtr& CmdListContext)
{
	std::lock_guard Locker(CmdListContextLock);

	ThreadedCmdListContexts.emplace(Cast<VulkanCommandListContext>(std::move(CmdListContext)));
}

const vk::Instance& VulkanDevice::GetInstance() const
{
	return Instance->GetNative();
}

const VulkanQueue& VulkanDevice::GetQueue(ERHIDeviceQueue Queue) const
{
	assert(Queue < ERHIDeviceQueue::Num);
	return *Queues[Queue];
}

void VulkanDevice::SetupCapabilities()
{
	Capabilities.MaxTextureDimension1D = PhysicalDeviceLimits.maxImageDimension1D;
	Capabilities.MaxTextureDimension2D = PhysicalDeviceLimits.maxImageDimension2D;
	Capabilities.MaxTextureDimension3D = PhysicalDeviceLimits.maxImageDimension3D;
	Capabilities.MaxTextureArrayLayers = PhysicalDeviceLimits.maxImageArrayLayers;
	Capabilities.MaxInputBindings = PhysicalDeviceLimits.maxVertexInputBindings;
	Capabilities.MaxInputAttributes = PhysicalDeviceLimits.maxVertexInputAttributes;
	Capabilities.MaxComputeWorkGroupCountX = PhysicalDeviceLimits.maxComputeWorkGroupSize[0];
	Capabilities.MaxComputeWorkGroupCountY = PhysicalDeviceLimits.maxComputeWorkGroupSize[1];
	Capabilities.MaxComputeWorkGroupCountZ = PhysicalDeviceLimits.maxComputeWorkGroupSize[2];
	Capabilities.MaxViewports = PhysicalDeviceLimits.maxViewports;
	Capabilities.MaxFrameBufferWidth = PhysicalDeviceLimits.maxFramebufferWidth;
	Capabilities.MaxFrameBufferHeight = PhysicalDeviceLimits.maxFramebufferHeight;
	Capabilities.MaxFrameBufferLayers = PhysicalDeviceLimits.maxFramebufferLayers;
	Capabilities.MaxColorAttachments = PhysicalDeviceLimits.maxColorAttachments;
	Capabilities.MaxDrawIndexedIndexValue = PhysicalDeviceLimits.maxDrawIndexedIndexValue;
	Capabilities.MaxDrawIndirectNum = PhysicalDeviceLimits.maxDrawIndirectCount;
	Capabilities.MaxSamplersPerStage = PhysicalDeviceLimits.maxPerStageDescriptorSamplers;
	Capabilities.MaxResourcesPerStage = PhysicalDeviceLimits.maxPerStageResources;
	Capabilities.MaxDescriptorSets = PhysicalDeviceLimits.maxBoundDescriptorSets;
	Capabilities.MaxSamplerAnisotropy = PhysicalDeviceLimits.maxSamplerAnisotropy;
}

void VulkanDevice::WaitIdle() const
{
	assert(LogicalDevice);
	LogicalDevice.waitIdle();
}

VulkanDevice::~VulkanDevice()
{
	if (LogicalDevice)
	{
		LogicalDevice.waitIdle();
	}

	/// These two hold Vulkan resources of their own (staging buffers and their memory bindings).
	/// Destroy them while the device is still alive; otherwise their destructors run during static
	/// teardown and dereference a destroyed vk::Device.
	RHIUploadManager::Destroy();
	VulkanMemoryAllocator::Destroy();

	while (!ThreadedCmdListContexts.empty())
	{
		ThreadedCmdListContexts.pop();
	}
	for (auto& Context : ImmediateCmdListContexts)
	{
		Context.reset();
	}
	for (auto& Queue : Queues)
	{
		Queue.reset();
	}
	PipelineCache.reset();

	if (LogicalDevice)
	{
		LogicalDevice.destroy();
		LogicalDevice = nullptr;
	}
	Instance.reset();
}
